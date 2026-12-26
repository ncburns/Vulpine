// SPDX-License-Identifier: GPL-2.0-or-later
// A waypoint chain establishes connectivity. On open stretches, steer
// along a verified corridor and retire the intermediate steering points.
struct WalkPlan {
    edict_t *owner=nullptr;
    unsigned graph=0;
    float spawn=-1,check=-1,last=-1,side=0;
    int node=-1,goal=-1,via=-1,team=-1,stage=-1;
    Vector from{0,0,0},aim{0,0,0};
};
inline WalkPlan walks[32]{},posts[32]{};
inline bool sameTrip(const WalkPlan& w,const bot_t* b,int goal){
    return w.owner==b->pEdict && w.graph==vulpineGraphRevision && w.team==b->current_team &&
        w.stage==VulpineRelayStage() && w.goal==goal && w.spawn==b->last_spawn_time &&
        w.last<=b->f_think_time && w.last+1.f>=b->f_think_time;
}
inline void newTrip(WalkPlan& w,bot_t* b,int goal){
    w={};w.owner=b->pEdict;w.graph=vulpineGraphRevision;w.team=b->current_team;
    w.stage=VulpineRelayStage();w.goal=goal;w.spawn=b->last_spawn_time;
    // One lane choice per trip. No random input on individual ticks.
    unsigned x=unsigned(b-bots+1)*2654435761u+unsigned(goal+1)*3266489917u+
        unsigned(std::max(0.f,b->f_think_time)*37.f)+unsigned(w.graph);
    x=(x^(x>>16))*2246822519u;x^=x>>13;
    w.side=float(int(x%13u)-6)*5.f;
}
constexpr int exactTravel=W_FL_LADDER|W_FL_LIFT|W_FL_CROUCH|W_FL_WALK|W_FL_JUMP|
    W_FL_TFC_JUMP|W_FL_AIMING|W_FL_DELETED|W_FL_PATHCHECK|W_FL_TFC_DETPACK_CLEAR|
    W_FL_TFC_DETPACK_SEAL;
inline bool transit(int i,int tm){
    return indexOK(i) && !(waypoints[i].flags&exactTravel) && WaypointAvailable(i,tm);
}
inline bool dryCorridor(const bot_t* b,Vector here,Vector end){
    const Vector d=end-here;
    const float dist=d.Length2D();
    if(dist>490 || std::fabs(d.z)>std::max(12.f,dist*.46f))return false;
    TraceResult sweep{};
    const Vector lift(0,0,3);
    g_engfuncs.pfnTraceHull(here+lift,end+lift,1,1,b->pEdict,&sweep);
    if(sweep.fStartSolid || sweep.fAllSolid || sweep.flFraction<1)return false;
    // Check actual floor, including short gaps that the standing hull
    // alone can bridge. Do not cut across water, hurt brushes or ledges.
    const int steps=1+int(dist/16.f);
    const Vector edge=Vector(-d.y,d.x,0).Normalize()*14.f;
    auto supported=[&](Vector p){
        TraceResult floor{};
        UTIL_TraceLine(p-Vector(0,0,17),p-Vector(0,0,50),ignore_monsters,b->pEdict,&floor);
        return !floor.fStartSolid && !floor.fAllSolid && floor.flFraction<1 &&
            floor.vecPlaneNormal.z>=.72f && !VulpineHazard(floor.vecEndPos) &&
            POINT_CONTENTS(floor.vecEndPos+Vector(0,0,4))==CONTENTS_EMPTY;
    };
    for(int j=0;j<=steps;++j){
        const Vector p=here+d*(float(j)/steps);
        if(!supported(p) || !supported(p+edge) || !supported(p-edge))return false;
    }
    return true;
}
// The ordinary navigator hands off a waypoint up to 50 units early.
// A diagonal can end on good floor but put that turn on the wrong
// side of the corner. Check both approaches before retiring the bend.
inline bool safeHandoff(const bot_t* b,Vector from,Vector end,int i,int via){
    if(i==via)return true;
    const int out=WaypointRouteFromTo(i,via,b->current_team);
    if(!transit(out,b->current_team) || (VulpineAutomatic() && VulpineCross(i,out)))return false;
    const Vector next=waypoints[out].origin, leg=next-end;
    if(leg.Length2D()<1 || std::fabs(leg.z)>std::max(12.f,leg.Length2D()*.35f))return false;
    const Vector back=from-end;
    const Vector early=end+back*std::min(1.f,47.f/std::max(1.f,back.Length2D()));
    const Vector ahead=end+leg*std::min(1.f,438.f/leg.Length2D());
    return dryCorridor(b,early,ahead);
}
inline bool buildTrip(const bot_t* b){
    if(b->currentJob<0 || b->currentJob>=JOB_BUFFER_MAX)return false;
    const int job=b->jobType[b->currentJob];
    return job==JOB_BUILD_SENTRY || job==JOB_BUILD_DISPENSER || job==JOB_BUILD_TELEPORT;
}
inline bool closeBuild(const bot_t* b){
    if(!buildTrip(b))return false;
    const auto& j=b->job[b->currentJob];
    const auto here=standing(b->pEdict->v);
    return j.phase>0 || (indexOK(j.waypoint) && (waypoints[j.waypoint].origin-here).Length()<385.f) ||
        (indexOK(b->goto_wp) && (waypoints[b->goto_wp].origin-here).Length()<385.f) ||
        (b->jobType[b->currentJob]==JOB_BUILD_DISPENSER && indexOK(j.waypointTwo) &&
         (j.origin-here).Length()<385.f);
}
struct StandCheck {
    const edict_t* who=nullptr;float life=0,next=0;unsigned level=0,graph=0;
    int home=-1,at=-1,to=-1;
};
inline StandCheck standChecks[32]{};
// Authored paths can make the flag stand a transit point even when
// nobody requested a pickup. Look through path-check nodes only after
// checking the real hull, floor and hurt triggers. Never shortcut an
// action waypoint or an actual closed gate.
inline void passStand(bot_t* b){
    const int h=blueStand(),start=b->current_wp;
    if(b->current_team || !indexOK(h) || !indexOK(start) || !suppressReturn(b) ||
       !indexOK(b->goto_wp) || b->pEdict->v.waterlevel || b->pEdict->v.movetype==MOVETYPE_FLY ||
       !(b->pEdict->v.flags&FL_ONGROUND) || closeBuild(b))return;
    const auto from=standing(b->pEdict->v),center=waypoints[h].origin;
    if((from-center).Length()>515)return;
    if(b->branch_waypoint==h)b->branch_waypoint=-1;
    if(b->goto_wp==h && indexOK(bluePad()))b->goto_wp=bluePad();
    const int goal=b->lastgoto_wp==b->goto_wp && indexOK(b->branch_waypoint)?b->branch_waypoint:b->goto_wp;
    if(goal==h || goal==start)return;
    auto& check=standChecks[b-bots];
    if(check.who==b->pEdict && check.life==b->last_spawn_time && check.level==gateTime::level &&
       check.home==h && check.at==start && check.to==goal && check.graph==vulpineGraphRevision &&
       b->f_think_time<check.next && check.next-b->f_think_time<=.13f)return;
    check={b->pEdict,b->last_spawn_time,b->f_think_time+.12f,gateTime::level,vulpineGraphRevision,h,start,goal};
    int node=start,skip=-1;bool passed=false;
    for(int k=0;k<9;k++){
        if(!vulpine::profiles::usable(node,0) || (waypoints[node].flags&(exactTravel&~W_FL_PATHCHECK)))break;
        if(node==h)passed=true;
        else if(passed){
            const Vector dest=waypoints[node].origin;
            Vector line=dest-from;line.z=0;
            const float fraction=std::clamp(DotProduct(center-from,line)/std::max(1.f,DotProduct(line,line)),0.f,1.f);
            const float margin=(center-from-line*fraction).Length2D();
            if((dest-center).Length2D()>104 && margin>=std::min(87.f,(from-center).Length2D()-1) &&
               (dest-from).Length()<374 && safePickupLeg(b,from,dest))skip=node;
        }
        if(node==goal || (!passed && k>=4))break;
        int next=WaypointRouteFromTo(node,goal,0);
        if(!indexOK(next) || next==node || (VulpineAutomatic() && VulpineCross(node,next)))break;
        node=next;
    }
    if(skip<0)return;
    b->current_wp=skip;b->curr_wp_diff=-1;b->f_navProblemStartTime=0;
    b->f_current_wp_deadline=b->f_think_time+BOT_WP_DEADLINE;
    walks[b-bots].node=-1;
}
inline void flowRoute(bot_t* b){
    passStand(b);
    const int id=b->current_wp,goal=b->goto_wp,tm=b->current_team;
    if(tm<0 || tm>=MAX_TEAMS || !indexOK(goal) || id==goal || !transit(id,tm))return;
    auto& v=b->pEdict->v;auto& w=walks[b-bots];
    const float now=b->f_think_time;
    const int job=b->currentJob>=0 && b->currentJob<JOB_BUFFER_MAX?b->jobType[b->currentJob]:-1;
    const auto& t=turns[b-bots];
    if(v.waterlevel || v.movetype==MOVETYPE_FLY || (v.flags&FL_DUCKING) || closeBuild(b) ||
       job==JOB_CONCUSSION_JUMP || job==JOB_ROCKET_JUMP || job==JOB_GET_UNSTUCK ||
       (turning(t,b) && (t.crossing || t.airborne || t.until>now))){
        w.node=-1;return;
    }
    const int via=b->lastgoto_wp==goal && indexOK(b->branch_waypoint)?b->branch_waypoint:goal;
    if(id==via || !WaypointAvailable(via,tm))return;
    Vector here=standing(v);
    const Vector mark=waypoints[id].origin;
    if(!(v.flags&FL_ONGROUND)){
        // Project ordinary hops onto their landing plane. Leave taller
        // boosts and real vertical transitions to their own controllers.
        if(here.z-mark.z>62 || here.z-mark.z< -8)return;
        here.z=mark.z;
    }
    if(!sameTrip(w,b,goal))newTrip(w,b,goal);
    w.last=now;
    if(w.node==id && via==w.via && (here-w.from).Length2D()<80 && now<w.check &&
       (mark-here).Length2D()>88 && b->f_current_wp_deadline>now)return;
    w.node=id;w.via=via;w.aim=mark;w.from=here;w.check=now+.16f;
    if(!floorAt(b,here) || VulpineHazard(here-Vector(0,0,36)))return;
    int path[9]={id},count=1;
    const bool generated=VulpineAutomatic();
    for(int step=1;step<9;++step){
        const int prev=path[count-1];
        if(prev==via || (waypoints[prev].flags&W_FL_TFC_FLAG_GOAL))break;
        // Let a verified, dry shortcut bypass an empty stand. Retain the
        // original chain wherever the next corner or floor isn't clear.
        if((waypoints[prev].flags&W_FL_TFC_FLAG) &&
           (tm || !blueObjective(b) || prev!=blueStand() || !suppressReturn(b)))break;
        const int next=WaypointRouteFromTo(prev,via,tm);
        if(!transit(next,tm) || std::find(path,path+count,next)!=path+count ||
           (generated && VulpineCross(prev,next)))break;
        const Vector dest=waypoints[next].origin;
        const float range=(dest-here).Length2D();
        // Jobs may treat assignment of the final node as arrival.
        if(buildTrip(b) &&
           (next==via || (dest-waypoints[via].origin).Length()<245))break;
        if(range>460 || (next==via && range>175 && (mark-here).Length2D()>70 &&
                         DotProduct(here-mark,dest-mark)<0))break;
        path[count++]=next;
    }
    for(int k=count-1;k>0;--k){
        int i=path[k];
        const Vector dest=waypoints[i].origin;
        if(!dryCorridor(b,here,dest) || !safeHandoff(b,here,dest,i,via))continue;
        w.node=b->current_wp=i;w.aim=dest;
        b->curr_wp_diff=-1;b->f_navProblemStartTime=0;b->routeFailureTally=0;
        b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
        turns[b-bots]={};
        break;
    }
    const int i=w.node;
    if(i==via || buildTrip(b) || !w.side || b->enemy.ptr || b->f_navProblemStartTime>0 ||
       (waypoints[i].flags&(W_FL_TFC_FLAG|W_FL_TFC_FLAG_GOAL)))return;
    Vector leg=w.aim-here;leg.z=0;
    if(leg.Length()<112)return;
    const int out=WaypointRouteFromTo(i,via,tm);
    if(!transit(out,tm) || (generated && VulpineCross(i,out)))return;
    Vector next=waypoints[out].origin-w.aim;next.z=0;
    if(next.Length()<40 || DotProduct(leg.Normalize(),next.Normalize())<.82f)return;
    const Vector delta=Vector(-next.y,next.x,0).Normalize()*w.side;
    const Vector lane=w.aim+delta;
    if(walkway(b,w.aim,lane) && dryCorridor(b,here,lane) && safeHandoff(b,here,lane,i,via) &&
       dryCorridor(b,lane,waypoints[out].origin))w.aim=lane;
}
inline Vector walkingAim(const bot_t* b){
    const auto& w=walks[b-bots];
    return w.node==b->current_wp && w.last==b->f_think_time && sameTrip(w,b,b->goto_wp)
        ?w.aim:waypoints[b->current_wp].origin;
}
// Settle once per assignment, with the same sightline as the guard post.
inline void holdLane(bot_t* b,int id,int aim){
    const auto& v=b->pEdict->v;auto& w=posts[b-bots];
    if(!indexOK(aim) || !transit(id,b->current_team) || b->enemy.ptr || v.waterlevel ||
       !(v.flags&FL_ONGROUND) || v.movetype==MOVETYPE_FLY || (v.flags&FL_DUCKING))return;
    const Vector base=waypoints[id].origin,look=waypoints[aim].origin;
    if(!sameTrip(w,b,id)){
        newTrip(w,b,id);
        const Vector face=look-base;
        Vector pos=base+Vector(-face.y,face.x,0).Normalize()*w.side;
        if(w.side && walkway(b,base,pos) && walkway(b,standing(v),pos)){
            TraceResult tr{};
            UTIL_TraceLine(pos+v.view_ofs,look,ignore_monsters,b->pEdict,&tr);
            if(!tr.fStartSolid && !tr.fAllSolid && tr.flFraction>=1){
                w.aim=pos;w.check=b->f_think_time+.85f;
            }
        }
    }
    w.last=b->f_think_time;
    if(w.last>=w.check)return;
    Vector d=w.aim-standing(v);d.z=0;
    if(d.Length()<6 || !walkway(b,standing(v),w.aim)){w.check=-1;return;}
    directSpeed(b,d.Normalize()*std::clamp(d.Length()*4.5f,28.f,135.f));
}
