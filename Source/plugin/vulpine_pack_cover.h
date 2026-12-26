// SPDX-License-Identifier: GPL-2.0-or-later
// Included in namespace vulpine::ai.
// Measure cover against the planted entity, ignoring players. A bad start
// trace (e.g. a model origin in the floor) cannot establish protection.
enum class Screen { Open, Low, Full };
inline Screen packScreen(Vector source,Vector body,edict_t* pack=nullptr){
    auto axis=body-source;axis.z=0;
    if(axis.Length2D()<1)return Screen::Open;
    Vector side=Vector(-axis.y,axis.x,0).Normalize()*14.f;
    // body is always the standing origin, even while crouched.
    auto blocked=[&](float height,float offset=0.f){
        return screenedRay(source,body+Vector(0,0,height)+side*offset,pack);
    };
    if(!blocked(-6) || !blocked(-30))return Screen::Open;
    if(blocked(0) && blocked(31) && blocked(22,1) && blocked(22,-1))
        return Screen::Full;
    if(blocked(-18) && blocked(-1) && blocked(-5,1) && blocked(-5,-1))
        return Screen::Low;
    return Screen::Open;
}
// The SDK's nominal detpack size is 700 units. For a planned 50-second
// defense require extra distance AND substantial cover. A trace from the
// floor alone routinely mistakes a stair, ledge, or low railing for a wall.
constexpr float packSetback=832.f;
constexpr float retreatBudget=2450.f;
inline bool hardShelter(Vector src,Vector body,edict_t* charge){
    if((body-src).Length()<packSetback || VulpineHazard(body-Vector(0,0,36)))return false;
    if(packScreen(src,body,charge)!=Screen::Full)return false;
    // Check above the pack and beyond both shoulders. A shift to the side
    // from momentum should not immediately expose the Demoman again.
    const Vector high=src+Vector(0,0,38);
    if(packScreen(high,body,charge)!=Screen::Full)return false;
    const Vector side=Vector(src.y-body.y,body.x-src.x,0).Normalize()*27.f;
    return screenedRay(high,body+Vector(0,0,34)+side,charge) &&
           screenedRay(high,body+Vector(0,0,34)-side,charge);
}
inline Vector blastSpot(const Pack& q){
    if(!q.live)return q.point-Vector(0,0,24);
    Vector p=q.live->v.origin+Vector(0,0,8);
    for(int i=0;i<3 && POINT_CONTENTS(p)==CONTENTS_SOLID;++i)p.z+=8;
    return p;
}
inline void watchFuse(bot_t* b,Pack& q){
    q.level=gateTime::level;q.graph=vulpineGraphRevision;q.setting={};
    q.guard={b->pEdict,b->pEdict->serialnumber,b->current_team,b->last_spawn_time,
             q.placed,q.point,false};
    q.expires=q.until+8.f;
    // Prefer the earlier credible deadline. dmgtime may be unset.
    if(q.live && q.live->v.dmgtime>b->f_think_time && q.live->v.dmgtime<q.until)
        q.until=q.live->v.dmgtime;
}
inline bool fuseLive(const bot_t* b,const Pack& q){
    if(!q.guard.mine(b))return false;
    if(!q.live)return q.canal && b->f_think_time<q.until;
    auto* e=q.live;
    if(e->free || e->serialnumber!=q.liveSerial || (e->v.flags&FL_KILLME) ||
       (e->v.origin-q.point).Length()>115 || (e->v.owner && e->v.owner!=b->pEdict))return false;
    if(b->f_think_time<q.until)return true;
    // Check this exact entity through a late blast. Never wait for some
    // other nearby pack to disappear, or wait forever on a stale entity.
    if(b->f_think_time>q.expires)return false;
    edict_t* at=nullptr;
    while((at=FIND_ENTITY_BY_CLASSNAME(at,"detpack")) && !FNullEnt(at))
        if(at==e)return true;
    return false;
}
inline float escapeLead(const bot_t* b){
    float speed=std::clamp(b->f_max_speed,95.f,300.f);
    return std::clamp(retreatBudget/speed+8.f,18.f,30.f);
}
inline bool prepareEscape(bot_t* b,Move& m,Pack& q){
    float now=b->f_think_time;
    if(!fuseLive(b,q)){
        q.guard={};q.live=nullptr;q.armed=false;q.next=now+1.f;
        return false;
    }
    // Defend normally during the long fuse, then budget a route plus a
    // second attempt, including the time lost while slowed or concussed.
    if((!q.gate || q.retreated) && now<q.until-escapeLead(b))return false;
    if(m.held)release(b,m);
    q.armed=false;q.step=LeavePack;m.mode=Plant;m.limit=q.until+8.f;
    b->branch_waypoint=-1;
    return true;
}
// Reject a route that would send a retreating defender back across the pack.
inline bool retreatRoute(int start,int end,int team,Vector source,float initial){
    if(!indexOK(start) || !indexOK(end) || !WaypointAvailable(end,team))return false;
    Vector last=wp(start);
    const float inner=std::max(initial-275.f,initial*.6f);
    for(int k=0;k<96 && start!=end;k++){
        int next=WaypointRouteFromTo(start,end,team);
        if(next==start || !indexOK(next) || !WaypointAvailable(next,team))return false;
        Vector p=wp(next),edge=p-last;
        if(initial>230){
            float f=std::clamp(DotProduct(source-last,edge)/std::max(1.f,DotProduct(edge,edge)),0.f,1.f);
            if((last+edge*f-source).Length()<inner)return false;
        }
        last=p;start=next;
    }
    return start==end;
}
inline int refuge(int stand,Vector source,int team=1,const Vector* here=nullptr,
                  edict_t* pack=nullptr,int avoid=-1,bool defensive=false){
    if(!indexOK(stand) || team<0 || team>=MAX_TEAMS)return -1;
    float initial=here?(*here-source).Length():0;
    int chosen=-1;
    float best=1.e6f;
    for(int i=0;i<num_waypoints;i++){
        if(i==avoid || !normal(i) || !WaypointAvailable(i,team))continue;
        Vector dest=wp(i);
        float distance=(dest-source).Length();
        if(distance<(defensive?packSetback:(here?185.f:250.f)) ||
           (distance+125<initial && (!defensive || distance<1050)) ||
           (dest-(here?*here:source)).Length()>(defensive?retreatBudget:1520.f))continue;
        int path=WaypointDistanceFromTo(stand,i,team);
        if(path<0 || path>(defensive?retreatBudget:1600.f) || path>=best)continue;
        if(!retreatRoute(stand,i,team,source,initial))continue;
        if(defensive){
            float cost=path+std::max(0.f,1050.f-distance)*1.6f;
            if(cost>=best || !hardShelter(source,dest,pack))continue;
            chosen=i;best=cost;
            continue;
        }
        auto screen=packScreen(source,dest,pack);
        if(screen==Screen::Open)continue;
        float cost=path+(screen==Screen::Low?145.f:0.f)+std::max(0.f,340.f-distance);
        if(cost<best){chosen=i;best=cost;}
    }
    return chosen;
}
inline bool holdScreen(bot_t* b,Pack& q){
    auto& v=b->pEdict->v;
    auto p=standing(v),src=blastSpot(q);
    if(!(v.flags&FL_ONGROUND) || v.movetype==MOVETYPE_FLY || v.waterlevel>=2 ||
       (p-src).Length()<180)return false;
    auto screen=q.longFuse ? (hardShelter(src,p,q.live)?Screen::Full:Screen::Open)
                           : packScreen(src,p,q.live);
    if(screen==Screen::Open)return false;
    b->f_move_speed=b->f_side_speed=b->f_vertical_speed=0;
    v.button&=~(IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT|IN_JUMP|IN_USE|IN_DUCK);
    if(screen==Screen::Low)v.button|=IN_DUCK;
    duckInCover(b);
    q.progress=0;q.recheck=0;
    BotSetFacing(b,src);
    return true;
}
inline bool seekScreen(bot_t* b,Pack& q){
    if(holdScreen(b,q))return true;
    auto& v=b->pEdict->v;
    Vector p=standing(v),src=blastSpot(q);
    int team=b->current_team;
    float now=b->f_think_time;
    bool stuck=q.progress>0 && now>=q.progress && (p-q.previous).Length()<24;
    if(stuck || (indexOK(q.cover) && !WaypointAvailable(q.cover,team))){
        q.avoid=q.cover;q.recheck=0;
        BotFindCurrentWaypoint(b);
    }
    if(now>=q.recheck){
        if(!indexOK(b->current_wp))BotFindCurrentWaypoint(b);
        if(!q.progress || stuck || !indexOK(q.cover) ||
           (q.longFuse ? !hardShelter(src,wp(q.cover),q.live)
                       : packScreen(src,wp(q.cover),q.live)==Screen::Open) ||
           !retreatRoute(b->current_wp,q.cover,team,src,(p-src).Length())){
            q.cover=refuge(b->current_wp,src,team,&p,q.live,q.avoid,q.longFuse);
            // Measure progress from this route's start. Movement before
            // acquiring a new destination must not mask a blocked exit.
            if(indexOK(q.cover)){q.progress=now+.95f;q.previous=p;}
            b->branch_waypoint=-1;
            q.avoid=-1;
        }
        q.recheck=now+.35f;
    }
    if(now>=q.progress){q.progress=now+.95f;q.previous=p;}
    if(indexOK(q.cover)){
        Vector dest=wp(q.cover);
        if((p-dest).Length()<135 && firingWalk(b,p,dest)){
            b->goto_wp=q.cover;
            walkTo(b,dest,true);
            return true;
        }
        if(go(b,q.cover))return true;
        q.avoid=q.cover;q.cover=-1;q.recheck=now+.1f;
        BotFindCurrentWaypoint(b);
    }
    // No usable route yet. Try retreating or rounding a nearby corner
    // on supported floor while the route search recovers.
    Vector away=p-src;away.z=0;
    if(away.Length2D()<1)away=Vector(1,0,0);
    away=away.Normalize();
    Vector side(-away.y,away.x,0);
    float best=0;
    Vector chosen=p;
    for(float a:{0.f, .75f,-.75f,1.f,-1.f}){
        auto dir=(away*(1-std::fabs(a))+side*a).Normalize();
        float room=footing(b,dir,96);
        if(room<30)continue;
        auto dest=p+dir*room;
        float cost=room+DotProduct(dir,away)*30;
        if(q.longFuse ? hardShelter(src,dest,q.live)
                      : packScreen(src,dest,q.live)!=Screen::Open)cost+=160;
        if(cost>best){chosen=dest;best=cost;}
    }
    b->f_move_speed=b->f_side_speed=0;
    if(best>0)steer(b,chosen,b->f_max_speed);
    else v.button|=IN_DUCK;
    return true;
}
