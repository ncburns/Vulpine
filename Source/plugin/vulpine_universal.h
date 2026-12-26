// Modified for Vulpine on 2026-12-25.
// Modified for Vulpine on 2026-12-19.
// SPDX-License-Identifier: GPL-2.0-or-later
// Included in namespace vulpine::ai.
// No new edges, no inferred train buttons or scripted detpack targets.
#include "vulpine_defense.h"
#include "vulpine_tunnels.h"
inline void chooseBranch(bot_t* b,Move& m,int cap){
    const int start=b->current_wp,tm=m.team;
    float now=b->f_think_time;
    if(!indexOK(start)||tm<0||tm>1)return;
    int direct=WaypointDistanceFromTo(start,cap,tm);
    auto& via=m.laneVia;
    // Favor the first ladder above the grenade pickup on the stock
    // graph. Only the normal jump planner may prime or jump from there.
    if(tm==0 && b->bot_has_flag && !m.routePicked && direct>1900 &&
       now>=m.tryLane && b->pEdict->v.health>=42 &&
       ((bot_use_grenades && (((b->pEdict->v.playerclass==TFC_CLASS_SCOUT ||
         b->pEdict->v.playerclass==TFC_CLASS_MEDIC) && b->grenades[SecondaryGrenade]>0 && durable(b,HandConc)) ||
          (b->grenades[PrimaryGrenade]>0 && durable(b,HandFrag)))) ||
         (b->pEdict->v.playerclass==TFC_CLASS_SOLDIER && durable(b,Rocket) &&
          (b->pEdict->v.weapons&(1<<TF_WEAPON_RPG) || b->current_weapon.iId==TF_WEAPON_RPG))) &&
       num_waypoints==713 && cap==77 && launchMark(cap)==0 &&
       (wp(41)-Vector(806,1882,-28)).Length()<6){
        int best=direct+1080;
        for(int id:{41,60,265}){
            if(!vulpine::profiles::usable(id,0) || !route(start,id,0) || !route(id,cap,0) ||
               (wp(id)-Vector(806,1882,-28)).Length()>190 || jumpRoom(b,wp(id)) ||
               !jumpHeadroom(b,wp(id)) || boostBlocked(b,wp(id)))continue;
            int approach=WaypointDistanceFromTo(start,id,0),left=WaypointDistanceFromTo(id,cap,0);
            if(approach<100 || left<0 || left>=direct || approach+left>=best)continue;
            best=approach+left;via=id;m.routePicked=true;m.laneExit=-1;
        }
    }
    if(int pass=timedPassage(b,cap);indexOK(pass) && !(cap==77 && launchMark(cap)==0 && (via==41 || via==60 || via==265))){
        m.laneVia=m.laneExit=-1;m.routePicked=true;b->branch_waypoint=pass;return;
    }
    if(tm==0 && cap==3 && intakeGraph() && b->bot_has_flag && !m.routePicked &&
       (wp(0)-b->pEdict->v.origin).Length2D()<365 && route(start,103,0) && route(103,cap,0) &&
       route(start,55,0) && route(55,cap,0)){
        static unsigned epoch=0,run=0;
        if(epoch!=gateTime::level){epoch=gateTime::level;run=0;}
        // Commit to the far landing, never merely to the entrance.
        // A later lethal threat can override this default in reconsiderLane.
        // Three upper crossings per flat alternative. The selection is
        // per pickup, never per frame or per interrupted navigation job.
        via=(run++%4==2)?55:103;
        m.laneExit=-1;m.routePicked=true;
    }
    if(indexOK(m.laneExit) && (start==via || start==m.laneExit)){
        via=m.laneExit;m.laneExit=-1;
    }
    if(indexOK(via)){
        if(!vulpine::profiles::usable(via,tm) || (indexOK(m.laneExit) && !vulpine::profiles::usable(m.laneExit,tm))){
            via=m.laneExit=-1;m.routePicked=false;m.tryLane=now;
        }else if(pastFork(start,via,indexOK(m.laneExit)?m.laneExit:cap,tm) || direct<360)via=m.laneExit=-1;
    }
    if(!m.routePicked && direct>=545 && now>=m.tryLane){
        m.tryLane=now+.85f;
        via=graphLane(b,cap,previousRun[tm],m.routePicked,m.laneExit);
    }
    // Restore the commitment even when a stock job supplied another waypoint.
    b->branch_waypoint=via;
}
struct Life {
    unsigned key=0,graph=0;
    int cls=0;
    float sweep=0,nav=0;
    int from=-1,to=-1;
    bool path=false;
    int rally=-1;
    float nextPost=0;
    bool settled=false,ordered=false,wasRunner=false;
};
inline Life lives[32]{};
// Reset private state at map load, including same-name restarts. A script
// change on this map releases an active key before any new action.
inline void syncLevel(bot_t* b){
    observeRocket(b);
    int n=int(b-bots);
    auto& x=lives[n];
    if(x.graph==vulpineGraphRevision)return;
    if(VulpineRelayStage()>=0 && state[n].player==b->pEdict && state[n].held &&
       state[n].spawn==b->last_spawn_time)release(b,state[n]);
    x={};x.graph=vulpineGraphRevision;
    pipeTeamHold[n]=-1;recentBuilds[n]={};scopes[n]={};branches[n]={};
    steps[n]=StepAway{};serviceTrips[n]=Service{};
    state[n]=Move{};ambush[n]=Ambush{};sightings[n]=ExitWatch{};breachRequests[n]={};
    // The navigation graph also changes between objectives on the same
    // map. Keep the live identity until escapeDue can check the entity.
    auto& pack=packs[n];
    if(pack.level!=gateTime::level || (!pack.guard.player && !pack.setting.player))pack=Pack{};
    if(!heldGateShot(b,charges[n]))charges[n]=Charge{};
    evasions[n]=Evasion{};hops[n]=Hop{};
    watch[n]=Watch{};traps[n]=Trap{};places[n]=Placement{};cuts[n]=Cutoff{};
    condition[n]=Condition{};supply[n]=Supply{};waves[n]=Wave{};reviews[n]=Review{};
    builds[n]=Builder{};intake[n]=IntakeBay{};windows[n]=GateBuild{};pads[n]=PadWatch{};
}
// The previous cap can be a one-way spur or disabled by a script. Rejoin
// only a nearby, visible, usable edge on a path to the new objective.
inline bool rejoin(bot_t* b,int goal){
    const int tm=b->current_team;
    const auto here=b->pEdict->v.origin;
    int best=-1;float cost=196;
    for(int i=0;i<num_waypoints;++i){
        if(i==b->current_wp || !vulpine::profiles::usable(i,tm) ||
           (waypoints[i].flags&(W_FL_LADDER|W_FL_LIFT|W_FL_TFC_JUMP)))continue;
        auto delta=wp(i)-here;
        float d=delta.Length();
        if(d>=cost || std::fabs(delta.z)>52 || !route(i,goal,tm) ||
           !hullFree(b->pEdict,here+Vector(0,0,4),wp(i)+Vector(0,0,4)) ||
           !firingWalk(b,standing(b->pEdict->v),wp(i)))continue;
        cost=d;best=i;
    }
    if(best<0)return false;
    b->current_wp=best;b->branch_waypoint=-1;
    return true;
}
inline bool readyRoute(bot_t* b,Life& x,int goal){
    float now=b->f_think_time;
    if(x.from!=b->current_wp || x.to!=goal || x.nav<=now){
        x.from=b->current_wp;x.to=goal;x.nav=now+.45f;
        x.path=(vulpine::profiles::usable(x.from,b->current_team) || intakeTurn(x.from,b->current_team)) &&
               route(x.from,goal,b->current_team);
        if(!x.path && vulpine::profiles::handoffs() && rejoin(b,goal)){x.from=b->current_wp;x.path=true;}
    }
    return x.path;
}
inline bool canBoost(bot_t* b){
    auto& v=b->pEdict->v;auto now=b->f_think_time;
    constexpr int slow=W_FL_LADDER|W_FL_LIFT|W_FL_CROUCH|W_FL_WALK|W_FL_PATHCHECK;
    return !botdontshoot && !b->nadePrimed && !v.waterlevel && grounded(b) &&
       v.movetype!=MOVETYPE_FLY && !(v.flags&FL_DUCKING) && !(v.button&(IN_USE|IN_ATTACK|IN_DUCK)) &&
       now-b->last_spawn_time>.27f && b->f_pause_time<=now && indexOK(b->current_wp) &&
       !(waypoints[b->current_wp].flags&slow) && floorAt(b,standing(v)) &&
       BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)<0 && BufferedJobIndex(b,JOB_BIN_GRENADE)<0 &&
       BufferedJobIndex(b,JOB_PUSH_BUTTON)<0 && BufferedJobIndex(b,JOB_GET_UNSTUCK)<0 &&
       BufferedJobIndex(b,JOB_ROCKET_JUMP)<0 && BufferedJobIndex(b,JOB_CONCUSSION_JUMP)<0;
}
// Prefer authored jump landings. Fresh, healthy soldiers may also use a
// low launch along the actual route after clearing the spawn door.
inline bool shortcut(bot_t* b,Move& m){
    const int team=m.team,cls=b->pEdict->v.playerclass,start=b->current_wp;
    int goal=b->bot_has_flag?m.goal:b->goto_wp;
    if(!vulpine::profiles::usable(goal,team) || goal==start || !route(start,goal,team))return false;
    if(!b->bot_has_flag){
        const auto& turn=turns[b-bots];
        if(VulpineAutomatic() && turning(turn,b) && turn.crossing && turn.begin>=0)return false;
        const int to=vulpine::profiles::usable(b->branch_waypoint,team)?b->branch_waypoint:goal;
        if(routeLaunch(b,m,to))return true;
    }
    if(b->enemy.ptr)return false;
    bool soldier=cls==TFC_CLASS_SOLDIER;
    bool conc=cls==TFC_CLASS_MEDIC || cls==TFC_CLASS_SCOUT;
    if(!soldier && !conc && cls!=TFC_CLASS_DEMOMAN)return false;
    if(soldier && blueAssault(m) && (!indexOK(m.goal) ||
       (wp(m.goal)-b->pEdict->v.origin).Length2D()>finalRocketRange))return false;
    if(b->bot_has_flag && (!indexOK(m.goal) || (wp(m.goal)-b->pEdict->v.origin).Length2D()<1100))return false;
    bool fresh=soldier && !b->bot_has_flag && b->f_think_time-b->last_spawn_time<14;
    auto dir=b->pEdict->v.velocity;dir.z=0;
    if(dir.Length()<125)return false;
    dir=dir.Normalize();
    int total=WaypointDistanceFromTo(start,goal,team);
    if(total<670)return false;
    auto here=standing(b->pEdict->v);
    int target=-1;float best=-1,peak=0;bool low=false;
    // Generated routes have no authored jump markers. Evaluate only
    // dry, roomy landing sites that advance along the actual route.
    const bool autoRoute=VulpineAutomatic();
    if(autoRoute && (!dryStep(b,here) || (turning(turns[b-bots],b) &&
       turns[b-bots].crossing && turns[b-bots].begin>=0)))return false;
    int tries=0;
    for(int i=0;i<num_waypoints;++i){
        bool tagged=waypoints[i].flags&W_FL_TFC_JUMP;
        if((!tagged && !((fresh || autoRoute) && normal(i))) || !vulpine::profiles::usable(i,team))continue;
        auto d=wp(i)-here;float dist=d.Length2D();
        if(dist<330 || dist>815 || d.z< -80 || d.z>(tagged?260:42) ||
           DotProduct(d.Normalize(),dir)<(tagged?.66f:.94f))continue;
        int left=WaypointDistanceFromTo(i,goal,team);
        if(left<0 || left+dist*.72f>total || (!tagged &&
           WaypointDistanceFromTo(start,i,team)+left!=total))continue;
        float benefit=(tagged?260.f:0.f)+total-left-dist*.42f;
        if(benefit<=best || !route(i,goal,team))continue;
        if(++tries>6)break;
        if(!floorAt(b,wp(i)) || POINT_CONTENTS(wp(i)-Vector(0,0,29))!=CONTENTS_EMPTY)continue;
        if(autoRoute) {
            Vector side(-dir.y*32,dir.x*32,0);
            if(!dryStep(b,wp(i)) || !dryStep(b,wp(i)+side) || !dryStep(b,wp(i)-side) ||
               !dryStep(b,wp(i)+dir*36) || !dryStep(b,wp(i)-dir*30)) continue;
        }
        float arc=capArc(b,here,wp(i));
        if(arc<=0 || (!tagged && arc>158))continue;
        Vector bow;
        if(!tagged && !flightPath(b,here,wp(i),112.f,bow))continue;
        target=i;best=benefit;peak=arc;low=!tagged;
    }
    return target>=0 && take(b,m,start,target,soldier?Rocket:conc?HandConc:HandFrag,peak,true,low);
}
// A closed flag-room laser may require a button in another room.
// Retain the approach briefly between scans and release it as soon as
// the live hurt trigger is off. Never let this replace a carrier's run.
inline bool flagRoomControl(bot_t* b){
    if(!VulpineHasControls() || vulpine::profiles::map.kind!=vulpine::profiles::Capture || b->bot_has_flag ||
       !indexOK(b->current_wp) || pressed(b))return false;
    const int team=b->current_team,flag=vulpine::profiles::map.home[team];
    if(!indexOK(flag))return false;
    struct Plan{
        unsigned graph=0;
        int team=-1,flag=-1,via=-1,serial=0;
        float next=0,born=0;
        edict_t* button=nullptr;
        Vector at{0,0,0};
    };
    static Plan plan[32]{};
    auto& s=plan[b-bots];
    const float now=b->f_think_time;
    if(s.graph!=vulpineGraphRevision || s.team!=team || s.flag!=flag || s.born!=b->last_spawn_time || s.next>now+1){
        s={};s.graph=vulpineGraphRevision;s.team=team;s.flag=flag;s.born=b->last_spawn_time;
    }
    if(b->goto_wp!=flag && BufferedJobIndex(b,JOB_GET_FLAG)<0 &&
       !(s.button && b->goto_wp==s.via))return false;
    if(BufferedJobIndex(b,JOB_PICKUP_FLAG)>=0 || BufferedJobIndex(b,JOB_ATTACK_BREAKABLE)>=0)return false;
    if(vulpine::profiles::carried[team].valid() && vulpine::profiles::carried[team].e->v.owner)return false;
    if(now>=s.next){
        const int prior=s.via;
        s.button=VulpineControl(team,b->current_wp,flag,s.at,s.via);
        s.next=now+(s.button?.18f:.42f);
        if(!s.button){
            if(indexOK(prior) && b->goto_wp==prior)b->goto_wp=flag;
            return false;
        }
        s.serial=s.button->serialnumber;
    }
    if(!s.button || s.button->free || s.button->serialnumber!=s.serial ||
       !vulpine::profiles::usable(s.via,team))return false;
    auto& v=b->pEdict->v;
    b->branch_waypoint=-1;b->goto_wp=s.via;
    const Vector eye=v.origin+v.view_ofs;
    float distance=(eye-s.at).Length();
    if(distance<175){
        TraceResult tr{};
        UTIL_TraceLine(eye,s.at,dont_ignore_monsters,b->pEdict,&tr);
        if(tr.flFraction>=.99f || tr.pHit==s.button){
            BotSetFacing(b,s.at);
            const bool touch=(s.button->v.spawnflags&SFLAG_PROXIMITY_BUTTON) ||
                FClassnameIs(s.button,"trigger_multiple");
            if(!touch && s.button->v.takedamage>0)return false; // stock shoot job
            if(touch || distance>54)steer(b,s.at,b->f_max_speed);
            else{
                b->f_move_speed=b->f_side_speed=0;
                if(now>b->f_use_button_time+.75f && BotInFieldOfView(b,s.at-eye)<15){
                    v.button|=IN_USE;b->f_use_button_time=now;
                }
            }
            return true;
        }
    }
    return BotNavigateWaypoints(b,false);
}
// An advancing flag can appear at the previous cap without respawning
// either team. Assign one reachable attacker, even if a stock pickup job
// for the preceding flag is still on cooldown. Leave drops to normal play.
inline bool collectHandoff(bot_t* b){
    const int team=b->current_team;
    const auto& item=vulpine::profiles::waiting;
    if((!team && blueObjective(b)) || !vulpine::profiles::handoffs() || team!=vulpine::profiles::map.attacker || !item.dropped() ||
       b->bot_has_flag || b->nadePrimed || !indexOK(b->current_wp))return false;
    const int home=vulpine::profiles::map.home[team];
    if(!vulpine::profiles::usable(home,team))return false;
    const Vector target=item.e->v.origin;
    if((target-wp(home)).Length()>152)return false;
    bot_t* best=nullptr;float score=1e9f;
    for(auto& mate:bots){
        if(!mate.is_used || !mate.pEdict || mate.pEdict->free || mate.current_team!=team ||
           mate.pEdict->v.health<=0 || mate.pEdict->v.deadflag!=DEAD_NO ||
           mate.bot_has_flag || mate.nadePrimed || !indexOK(mate.current_wp) ||
           BufferedJobIndex(&mate,JOB_AVOID_AREA_DAMAGE)>=0 || BufferedJobIndex(&mate,JOB_GET_UNSTUCK)>=0 ||
           BufferedJobIndex(&mate,JOB_PUSH_BUTTON)>=0 || BufferedJobIndex(&mate,JOB_USE_TELEPORT)>=0)continue;
        int cls=mate.pEdict->v.playerclass;
        if(cls==TFC_CLASS_ENGINEER || cls==TFC_CLASS_SNIPER || cls==TFC_CLASS_CIVILIAN)continue;
        int d=WaypointDistanceFromTo(mate.current_wp,home,team);
        if(d<0)continue;
        float cost=d+.25f*(mate.pEdict->v.origin-target).Length();
        if(cost<score && route(mate.current_wp,home,team)){score=cost;best=&mate;}
    }
    if(best!=b)return false;
    auto& v=b->pEdict->v;
    b->f_pause_time=0;b->branch_waypoint=-1;b->goto_wp=home;
    // Walk to the actual trigger even when its waypoint is offset.
    const auto from=standing(v);
    Vector at=target;at.z=wp(home).z;
    if((at-from).Length()<156 && std::fabs(at.z-from.z)<40 && firingWalk(b,from,at)){
        steer(b,at,b->f_max_speed);return true;
    }
    return BotNavigateWaypoints(b,false);
}
// Move support off a captured point even while the flag is waiting to
// respawn. Once on the new route, let the class jobs handle local tactics.
inline bool advanceSupport(bot_t* b,Life& x,RelayOrder& o){
    const auto& lane=activeLane();
    const int last=lane.count-1;
    if(last<1 || pressed(b))return false;
    const auto here=b->pEdict->v.origin;
    const int closestStep=lane.closest(here);
    const bool sniper=x.cls==TFC_CLASS_SNIPER;
    if(sniper){
        if(BufferedJobIndex(b,JOB_SNIPE)>=0)return false;
        int site=relayPerch(b);
        if(indexOK(site)){
            if((wp(site)-here).Length()<155){o.arrived=true;return false;}
            x.rally=site;
        }
    }
    if(!sniper || !indexOK(o.sniper)){
        const int forward=std::max(1,last*(4+int(b-bots)%3)/10);
        if(closestStep>=forward && (lane.at(closestStep)-here).Length()<550){o.arrived=true;return false;}
        if(x.nextPost<=b->f_think_time){
            x.nextPost=b->f_think_time+.85f;x.rally=-1;
            for(int k=std::max(forward,closestStep);k<=last;k++){
                int id=lane.point[k];
                if(k!=last && (!normal(id) || (wp(id)-here).Length()<90))continue;
                if(route(b->current_wp,id,b->current_team)){x.rally=id;break;}
            }
        }
    }
    if(!indexOK(x.rally))return false;
    if((wp(x.rally)-here).Length()<90){o.arrived=true;return false;}
    b->f_pause_time=b->f_duck_time=0;b->branch_waypoint=-1;
    return go(b,x.rally);
}
// Some authored perches end on an ordinary node over a ladder with
// no outgoing link to the foot. Only descend a real matching brush
// with a clear shaft and a route onward. Leave the graph unchanged.
inline bool leaveIsolatedPost(bot_t* b,RelayOrder& o){
    if(VulpineAutomatic())return false;
    auto& climb=autoClimbs[b-bots];
    const auto& v=b->pEdict->v;
    const int from=b->current_wp,team=b->current_team;
    const float now=b->f_think_time;
    if(climb.fromPost && climb.dir && climbLife(climb,b))return true;
    if(!vulpine::profiles::usable(o.cap,team) || WaypointDistanceFromTo(from,o.cap,team)>=0 ||
       pressed(b) || (climbLife(climb,b) && climb.retry>now))return false;
    if(now>=o.exitSurvey){
        o.exitTop=o.exitBase=-1;o.exitSurvey=now+2;
        edict_t* e=nullptr;
        int best=1400;
        while((e=FIND_ENTITY_BY_CLASSNAME(e,"func_ladder")) && !FNullEnt(e)){
            if(e->free || (e->v.flags&FL_KILLME))continue;
            const auto lo=e->v.absmin,hi=e->v.absmax,mid=(lo+hi)*.5f;
            if(hi.z-lo.z<76 || (mid-v.origin).Length2D()>1450)continue;
            int foot=-1,top=-1,dist=best;
            for(int j=0;j<num_waypoints;++j){
                if((wp(j)-mid).Length2D()>42 || !vulpine::profiles::usable(j,team))continue;
                if(rung(j) && std::fabs(wp(j).z-lo.z)<65 && route(j,o.cap,team))foot=j;
                if(!normal(j) || std::fabs(wp(j).z-hi.z-36)>42)continue;
                int d=WaypointDistanceFromTo(from,j,team);
                if(d>=0 && d<dist && route(from,j,team)){dist=d;top=j;}
            }
            if(top<0 || foot<0)continue;
            Vector out=wp(foot)-wp(top);out.z=0;
            if(out.Length2D()<9 || out.Length2D()>72)continue;
            Vector face=mid+out.Normalize()*24;
            face.z=wp(foot).z;
            Vector lip(face.x,face.y,wp(top).z);
            if(!clear(wp(top),lip) || !clear(lip,face) || !floorAt(b,face))continue;
            best=dist;o.exitTop=top;o.exitBase=foot;
        }
    }
    if(!indexOK(o.exitTop) || !rung(o.exitBase))return false;
    const auto delta=standing(v)-wp(o.exitTop);
    if(delta.Length2D()>33 || std::fabs(delta.z)>38)return go(b,o.exitTop);
    if(!(v.flags&FL_ONGROUND) && v.movetype!=MOVETYPE_FLY)return false;
    climb={};climb.player=b->pEdict;climb.team=team;climb.graph=vulpineGraphRevision;
    climb.spawn=b->last_spawn_time;climb.last=climb.progress=now;
    climb.low=o.exitBase;climb.high=o.exitTop;climb.dir=-1;climb.fromPost=true;
    turns[b-bots]={};b->goto_wp=o.exitBase;
    return true;
}
// A handoff changes both teams' orders. The attacker's cap marker may be
// team-locked, so defenders need their own reachable posts near that cap.
inline bool regroup(bot_t* b,Life& x){
    const int tm=b->current_team;
    if(!indexOK(b->current_wp))return false;
    auto& order=orders[b-bots];
    // An advanced objective can still have live opening guns. A general
    // rally must not drag a working owner or committed builder off post.
    if(liveGun(b) || gateRun(b) || gateClaim(b))return false;
    const bool relay=vulpine::profiles::onward();
    if(relay){
        if(order.arrived || b->pEdict->v.health<30 || BufferedJobIndex(b,JOB_DROWN_RECOVER)>=0)return false;
        if(b->pEdict->v.playerclass==TFC_CLASS_ENGINEER && (liveGun(b) || buildingHere(b) ||
           BufferedJobIndex(b,JOB_BUILD_SENTRY)>=0 || BufferedJobIndex(b,JOB_GET_AMMO)>=0 ||
           BufferedJobIndex(b,JOB_BUILD_DISPENSER)>=0 || BufferedJobIndex(b,JOB_BUILD_TELEPORT)>=0))
            return false;
        if(leaveIsolatedPost(b,order))return true;
        if(tm==vulpine::profiles::map.attacker)return advanceSupport(b,x,order);
    }
    if(!vulpine::profiles::fallback(tm))return false;
    const int cap=vulpine::profiles::map.defend(tm),home=vulpine::profiles::map.home[1-tm];
    const auto& v=b->pEdict->v;
    const float distance=(v.origin-wp(cap)).Length();
    const float old=indexOK(home)?(v.origin-wp(home)).Length():1e9f;
    if(x.settled && distance<660 && distance<old+80)return false;
    if((distance<285 && distance<old) ||
       (indexOK(x.rally) && (v.origin-wp(x.rally)).Length()<72)){
        x.settled=true;x.rally=-1;
        if(relay)order.arrived=true;
        return false;
    }
    // Permit immediate combat and a real, contested drop on the way back.
    const auto& flag=vulpine::profiles::carried[1-tm];
    if(pressed(b) || (flag.dropped() && indexOK(home) &&
       (flag.e->v.origin-wp(home)).Length()>152 && (v.origin-flag.e->v.origin).Length()<380))return false;
    x.settled=false;
    if(x.nextPost<=b->f_think_time){
        x.nextPost=b->f_think_time+.65f;
        if(!vulpine::profiles::usable(x.rally,tm) || !route(b->current_wp,x.rally,tm)){
            x.rally=-1;
            float best=1e9f;
            int preferred=W_FL_TFC_PL_DEFEND;
            if(x.cls==TFC_CLASS_ENGINEER)preferred=W_FL_TFC_SENTRY;
            if(x.cls==TFC_CLASS_SNIPER)preferred=W_FL_SNIPER;
            if(x.cls==TFC_CLASS_DEMOMAN)preferred=W_FL_TFC_PIPETRAP;
            for(int i=0;i<num_waypoints;++i){
                int f=waypoints[i].flags;
                if(!vulpine::profiles::usable(i,tm) || !VulpinePost(i,tm) ||
                   (f&(W_FL_LADDER|W_FL_LIFT|W_FL_TFC_JUMP|W_FL_JUMP|W_FL_TFC_FLAG|
                       W_FL_TFC_TELEPORTER_ENTRANCE|W_FL_TFC_TELEPORTER_EXIT)))continue;
                const auto delta=wp(i)-wp(cap);
                const float range=delta.Length();
                if(range>560 || std::fabs(delta.z)>155 || (indexOK(home) && (wp(i)-wp(home)).Length()<range))continue;
                int d=WaypointDistanceFromTo(b->current_wp,i,tm);
                if(d<0)continue;
                float score=std::fabs(range-170)+std::fabs(delta.z)+.04f*d-((f&preferred)?125.f:0.f);
                for(const auto& other:lives)
                    if(other.key==x.key && other.rally==i)score+=175;
                if(score>=best || !route(b->current_wp,i,tm))continue;
                best=score;x.rally=i;
            }
        }
    }
    if(!vulpine::profiles::usable(x.rally,tm))return false;
    b->f_pause_time=0;b->f_duck_time=0;b->branch_waypoint=-1;
    return go(b,x.rally);
}
// Match a real shutter, train and both stops to the live route graph.
// The node numbers are intentionally not tied to a waypoint revision.
struct Shuttle {Vector start,end,off,exit;};
inline const Shuttle shuttle[2]={
    {{-3668,-1892,-1944},{-3668,1796,-1944},{-3668,1700,-1944},{-3250,2016,-1944}},
    {{2744,3036,-1816},{3668,-164,-1816},{3568,-164,-1816},{3248,-384,-1816}}};
inline int dockPoint(Vector pos){
    for(int i=0;i<num_waypoints;i++)
        if((wp(i)-pos).Length()<10 && vulpine::profiles::usable(i,0))return i;
    return -1;
}
inline edict_t* dockedCar(const Shuttle& d){
    edict_t* e=nullptr;
    while((e=FIND_ENTITY_BY_CLASSNAME(e,"func_train")) && !FNullEnt(e)){
        if(e->free || !e->v.classname || std::strcmp(STRING(e->v.classname),"func_train"))continue;
        Vector delta=center(e)-d.start,span=e->v.absmax-e->v.absmin;
        if(delta.Length2D()<24 && std::fabs(delta.z)<48 && span.x>=82 && span.x<=96 &&
           span.y>=82 && span.y<=96 && e->v.velocity.Length()<8)return e;
    }
    return nullptr;
}
inline void cabinHold(bot_t* b){
    auto& m=state[b-bots];
    if(m.mode!=Riding || m.player!=b->pEdict || !m.cart ||
       b->pEdict->v.groundentity!=m.cart)return;
    b->pEdict->v.button&=~(IN_JUMP|IN_DUCK|IN_USE|IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT);
    b->f_move_speed=b->f_side_speed=b->f_vertical_speed=0;
}
// The dry service route is separate from the Intake swim and the two
// bypass carts. One volunteer tries it at a time, at most once per life.
inline bool boreRoute(bot_t* b,Move& m){
    auto& v=b->pEdict->v;const float t=b->f_think_time;
    if(m.team || !blueObjective(b) || !spillwayPad()){
        if(m.mode==Tunnel)m.mode=Free;
        return false;
    }
    const Vector here=standing(v);
    const bool bottom=here.z>=-381 && here.z<=-310 && here.x>=-1540 &&
        here.x<=-1250 && here.y>=-1168 && here.y<=-941;
    // A fall can skip two ladder waypoints. Never aim back up at a missed
    // rung. Recover even when the stock navigator lost the current node.
    if(bottom && !v.waterlevel && (m.mode==Tunnel || (m.mode==Free && b->bot_has_flag)) &&
       (m.mode==Free || m.step<=1 || !indexOK(b->current_wp))){
        const int exit=dockPoint(Vector(-1344,-1040,-348));
        const int foot=dockPoint(Vector(-1440,-1088,-348));
        // On the last rung the hull can still touch the ladder. Test the
        // short step off it, before normal navigation can climb back up.
        TraceResult line{};
        if(indexOK(foot))UTIL_TraceLine(here,wp(foot),ignore_monsters,b->pEdict,&line);
        if(indexOK(foot) && indexOK(exit) && line.flFraction>=.995f &&
           !line.fStartSolid && (grounded(b) || v.movetype==MOVETYPE_FLY ||
                                  (here.z<=-328 && v.velocity.z<=0))){
            if(m.mode==Free){
                m.mode=Tunnel;m.chosen=true;m.lane=random_long(0,1)?1:-1;
            }
            m.step=2;m.limit=t+32;
            b->current_wp=(here-wp(exit)).Length2D()<95?exit:foot;
            b->lastgoto_wp=b->branch_waypoint=-1;
            b->curr_wp_diff=-1;b->f_navProblemStartTime=b->f_pause_time=0;
            b->f_current_wp_deadline=t+BOT_WP_DEADLINE;
            b->routeFailureTally=0;
            turns[b-bots]={};walks[b-bots]={};
        }
    }
    if(m.mode==Free){
        if(!indexOK(b->current_wp))return false;
        if(m.chosen || !mobileClass(v.playerclass) || b->enemy.ptr || b->nadePrimed ||
           v.health<80 || !grounded(b) || recoveryOwner(b) || boostTeam.demo==b ||
           assembling(b) || here.x< -1850 || here.x> -130 || here.y< -3050 || here.y> -870 ||
           std::fabs(here.z+60)>36)return false;
        for(auto& o:state)if(&o!=&m && o.mode==Tunnel && t>=o.last && t-o.last<.8f)return false;
        m.chosen=true;
        if(random_long(1,4)!=2)return false;
        m.mode=Tunnel;m.step=0;m.limit=t+27;m.lane=random_long(0,1)?1:-1;
    }
    if(m.mode!=Tunnel)return false;
    if(t>m.limit || v.waterlevel || (v.health<55 && m.step<1)){
        m.mode=Free;return false;
    }
    if(b->enemy.ptr && !b->bot_has_flag)return false;
    const Vector legs[]={{-1616,-1216,-60},{-1344,-1040,-348},{-1328,-496,-348},
        {0,-480,-348},{0,528,-348},{0,1968,-348},{944.f*m.lane,1488,-348}};
    while(m.step<7){
        auto dest=legs[m.step];
        if((here-dest).Length()<68 || (m.step==0 && here.z< -150)){
            ++m.step;
            // Refresh only on real progress, so a slower class can finish.
            m.limit=std::max(m.limit,t+14.f);continue;
        }
        const int id=dockPoint(dest);
        if(!indexOK(id)){m.mode=Free;return false;}
        if((!indexOK(b->current_wp) || !route(b->current_wp,id,0)) && m.step>=2){
            // Rejoin the current leg from a nearby dry node on this floor.
            int pick=-1;float best=380;
            for(int j=0;j<num_waypoints;++j){
                if(!transit(j,0) || std::fabs(wp(j).z-here.z)>27)continue;
                float dist=(wp(j)-here).Length();
                if(dist>280 || !route(j,id,0))continue;
                const float cost=dist+.05f*WaypointDistanceFromTo(j,id,0);
                if(cost<best && dryCorridor(b,here,wp(j))){pick=j;best=cost;}
            }
            if(pick<0)return false;
            b->current_wp=pick;b->f_current_wp_deadline=t+BOT_WP_DEADLINE;
        }
        if(!indexOK(b->current_wp) || !route(b->current_wp,id,0))return false;
        b->branch_waypoint=-1;b->f_pause_time=0;
        return go(b,id);
    }
    const float x=std::fabs(here.x);
    if(x<392 || std::fabs(here.y-1488)>166 || v.health<76){m.mode=Free;return false;}
    // Two separate chains overlap here. Transfer onto the ramp instead
    // of following the service chain south, then circling back to it.
    if(x>864 && here.z< -306){
        const int ramp=dockPoint(Vector(here.x<0?-944.f:944.f,1488,-348));
        if(indexOK(ramp) && (wp(ramp)-here).Length()<100 && route(ramp,5,0) &&
           walkway(b,here,wp(ramp)) && b->current_wp!=ramp &&
           (!indexOK(b->current_wp) || std::fabs(wp(b->current_wp).x)>860)){
            b->current_wp=ramp;b->curr_wp_diff=-1;b->branch_waypoint=-1;
            b->f_current_wp_deadline=t+BOT_WP_DEADLINE;
        }
    }
    if(x<720 && grounded(b) && !b->enemy.ptr && t>=m.retryCap){
        m.retryCap=t+.15f;
        Boost type=v.playerclass==TFC_CLASS_SOLDIER?Rocket:
            (v.playerclass==TFC_CLASS_SCOUT || v.playerclass==TFC_CLASS_MEDIC)?HandConc:HandFrag;
        float peak=capArc(b,here,wp(5),type);
        if(peak>0 && take(b,m,b->current_wp,5,type,peak,true)){
            m.stride=type!=Rocket;return true;
        }
    }
    return go(b,5);
}
inline bool dockRoute(bot_t* b,Move& m){
    if(m.team || !g_engfuncs.pfnFindEntityByString)return false;
    auto& v=b->pEdict->v;const float t=b->f_think_time;
    if(m.mode==Free){
        if(m.chosen || t<m.gateCheck || b->bot_has_flag || !indexOK(b->current_wp) ||
           !mobileClass(v.playerclass) || b->enemy.ptr || b->nadePrimed || !grounded(b) ||
           !blueObjective(b) || recoveryOwner(b) || boostTeam.demo==b || gateRun(b) ||
           BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0)return false;
        m.gateCheck=t+.36f;
        const int k=blueStand();
        if(k<0 || k>=2)return false;
        const auto& d=shuttle[k];
        if((v.origin-d.start).Length()>3850 || (!k && v.origin.y> -1510) ||
           (k && v.origin.y<2060) || !openGate(tracks[k]))return false;
        auto* car=dockedCar(d);
        if(!car || (center(car)-d.start).Length2D()>24 || car->v.velocity.Length()>8)return false;
        for(auto& o:state)if(&o!=&m && o.cart==car && takingRoute(o.mode) &&
            o.mode!=Leaving && t>=o.last && t-o.last<.8f)return false;
        int a=dockPoint(d.start),z=dockPoint(d.end),exit=dockPoint(d.exit);
        if(!route(b->current_wp,a,0) || !route(a,z,0) || !route(z,exit,0))return false;
        m.mode=Approach;m.chosen=true;m.from=a;m.land=z;m.laneExit=exit;
        m.cart=car;m.pickSerial=car->serialnumber;m.lane=k;m.limit=t+42;m.boarded=0;
        b->branch_waypoint=-1;
    }
    if(!takingRoute(m.mode))return false;
    const auto& d=shuttle[m.lane];
    if(t>m.limit || !m.cart || m.cart->free || !m.cart->v.classname || std::strcmp(STRING(m.cart->v.classname),"func_train") || m.pickSerial!=m.cart->serialnumber ||
       blueStand()!=m.lane || !WaypointAvailable(m.land,0))return finish(b,m);
    const Vector at=center(m.cart);
    const bool on=v.groundentity==m.cart;
    const bool docked=(at-d.start).Length2D()<26;
    b->f_current_wp_deadline=t+BOT_WP_DEADLINE;
    b->f_pause_time=0;b->f_bunnyHopTime=t+.4f;
    if(m.mode==Approach || m.mode==Boarding){
        if(!on && (!docked || !openGate(tracks[m.lane])))return finish(b,m);
        if(!on && (v.origin-d.start).Length2D()>92){
            if(b->enemy.ptr || b->nadePrimed)return false;
            if(!go(b,m.from))return finish(b,m);
            return true;
        }
        if(m.mode==Approach){m.mode=Boarding;m.lastProgress=t;}
        if(t>m.lastProgress+4.f)return finish(b,m);
        if(on && ((v.origin-at).Length2D()<16 || !docked || m.cart->v.velocity.Length()>8)){
            m.mode=Riding;m.boarded=t;
        }else{
            v.button&=~(IN_JUMP|IN_DUCK);
            steer(b,d.start,std::clamp((at-v.origin).Length2D()*3.6f,40.f,154.f));return true;
        }
    }
    if(m.mode==Riding){
        if((at-d.end).Length2D()<19){
            m.mode=Leaving;m.lastProgress=t;m.step=0;b->current_wp=m.land;
        }else{
            if((!on && (at-v.origin).Length2D()>72) || t>m.boarded+16 ||
               (docked && t>m.boarded+3.2f))return finish(b,m);
            b->f_move_speed=b->f_side_speed=0;
            cabinHold(b);return true;
        }
    }
    if(m.mode==Leaving){
        if(t>m.lastProgress+8)return finish(b,m);
        if(!m.step){
            if((v.origin-d.off).Length2D()>27){
                steer(b,d.off,std::min(215.f,b->f_max_speed));return true;
            }
            int turn=dockPoint(d.off);if(indexOK(turn))b->current_wp=turn;
            m.step=1;
        }
        if((v.origin-d.exit).Length2D()<45)return finish(b,m,m.laneExit);
        if(!go(b,m.laneExit))return finish(b,m);
        return true;
    }
    return false;
}
inline bool universal(bot_t* b){
    auto& v=b->pEdict->v;float now=b->f_think_time;
    const int n=int(b-bots);
    Move& m=state[n];Life& x=lives[n];
    bool ok=vulpine::profiles::active(b);
    if(ok)observeTunnels(now);
    if(ok && vulpine::profiles::relay())refreshOrders(b);
    const bool localSpy=!ok && v.playerclass==TFC_CLASS_SPY &&
        b->current_team>=0 && b->current_team<MAX_TEAMS;
    if((!ok && !localSpy) || x.key!=(ok?vulpine::profiles::map.serial:0) || x.graph!=vulpineGraphRevision ||
       x.cls!=v.playerclass || m.player!=b->pEdict ||
       m.spawn!=b->last_spawn_time || m.team!=b->current_team || now<m.last || now>m.last+1){
        if(m.player==b->pEdict && m.held)release(b,m);
        if(!ok && !x.key && !localSpy)return chaseCorner(b);
        x={};x.graph=vulpineGraphRevision;x.key=ok?vulpine::profiles::map.serial:0;x.cls=v.playerclass;
        m=Move{};m.player=b->pEdict;m.spawn=b->last_spawn_time;m.team=b->current_team;
        ambush[n]=Ambush{};sightings[n]=ExitWatch{};watch[n]=Watch{};traps[n]=Trap{};
        if(!packs[n].guard.player)packs[n]=Pack{};
        builds[n]=Builder{};windows[n]=GateBuild{};supply[n]=Supply{};reviews[n]=Review{};hops[n]=Hop{};
        waves[n]=Wave{};condition[n]=Condition{};if(!heldGateShot(b,charges[n]))charges[n]=Charge{};
        evasions[n]=Evasion{};
    }
    // Local cover and a verified gun are enough for a Spy, even when
    // this map has no recognized objectives or the graph isn't ready.
    if(localSpy){
        m.last=now;sampleFrag(b);
        if(m.mode==Free && !planAmbush(b,m,ambush[n]))return false;
        return spyRun(b,m,ambush[n]);
    }
    if(!ok)return chaseCorner(b);
    // The pause and failed-route counters at the end of a run belong to
    // the old objective. Reset once on a handoff, never on each tick.
    if(vulpine::profiles::handoffs() && ((!x.ordered && vulpine::profiles::map.advanced) || (!x.wasRunner && b->bot_has_flag))){
        b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
        b->curr_wp_diff=-1;b->routeFailureTally=0;b->f_navProblemStartTime=0;
        b->f_pause_time=0;b->branch_waypoint=-1;b->lastgoto_wp=-1;
        x.ordered=true;
    }
    x.wasRunner=b->bot_has_flag;
    sampleFrag(b);
    m.last=now;m.assisting=false;
    if(m.mode==SpyPickupJump)return spyRunway(b,m);
    if(m.mode==RunUp || m.mode==Air){
        if(!vulpine::profiles::usable(m.land,m.team) || !vulpine::profiles::usable(m.from,m.team) ||
           (m.carrying && !b->bot_has_flag) || (m.held && !bot_use_grenades))return finish(b,m);
        return jumpRun(b,m);
    }
    if(m.mode==SpyApproach || m.mode==SpyThrow || m.mode==SpyEscape)return spyRun(b,m,ambush[n]);
    if(takingRoute(m.mode))return dockRoute(b,m);
    checkGateAssignment(b,m);
    if(m.mode==Plant && packs[n].gate){
        watch[n].live=false;x.rally=-1;
    }
    if(m.mode==Plant)return packRun(b,m);
    if(m.mode==Free && (assemblyLine(b)||clearWorkshop(b)||chaseCorner(b)||openingFight(b)))return true;
    if(requested(b) && !b->bot_has_flag)return false;
    if(!b->bot_has_flag){m.routePicked=false;m.laneVia=m.laneExit=-1;m.tryLane=0;}
    m.goal=vulpine::profiles::map.destination(m.team);
    if(!b->bot_has_flag && spyFinish(b))return spyRunway(b,m);
    // Give the descent a chance to repair its waypoint before asking
    // whether there is a path to the distant cap from the old waypoint.
    if(b->bot_has_flag && !b->nadePrimed && !b->sentryThrow.gun &&
       BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)<0 &&
       (m.mode==Tunnel || (m.mode==Free && v.origin.z< -300 && v.origin.x< -1250 &&
         v.origin.x> -1540 && v.origin.y< -940 && v.origin.y> -1168)) &&
       boreRoute(b,m))return true;
    if(b->bot_has_flag){
        if(!indexOK(m.goal) || !readyRoute(b,x,m.goal))return false;
        b->f_pause_time=0;
    }
    if(b->sentryThrow.gun)return b->bot_has_flag && runFlag(b,m);
    if(b->nadePrimed || BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0 ||
       BufferedJobIndex(b,JOB_GET_UNSTUCK)>=0 || BufferedJobIndex(b,JOB_PUSH_BUTTON)>=0 ||
       BufferedJobIndex(b,JOB_BIN_GRENADE)>=0 || BufferedJobIndex(b,JOB_USE_TELEPORT)>=0)return false;
    // Reserve the runway before ordinary objective, train and tunnel choices.
    if(!m.team && m.mode==Free && (vulpine::profiles::map.kind==vulpine::profiles::Assault || vulpine::profiles::relay()) && vulpine::profiles::map.attacker==0 &&
       teamPlay(b,vulpine::profiles::map.home[0],m.goal)){m.assisting=true;return true;}
    if(!m.team && !b->bot_has_flag && m.mode==Free && boostTeam.demo!=b &&
       !assembling(b) && !recoveryOwner(b) && !specialist(b) && capGun(b,m.goal)){
        if(v.playerclass==TFC_CLASS_SPY && planAmbush(b,m,ambush[n]))return spyRun(b,m,ambush[n]);
        if(relieveCap(b,m.goal))return true;
        // Leave the view and weapon controllers free to engage an exposed gun.
        const auto* report=capGun(b,m.goal);
        if(report && challengeGun(b,report->gun,report->point) &&
           clear(v.origin+v.view_ofs,report->point))return false;
    }
    // A lethal crossfire gets a combat and flank decision before routine
    // volunteer, regroup or objective orders can consume this frame.
    if(m.mode==Free && !b->bot_has_flag && !specialist(b) && !b->current_team &&
       v.playerclass!=TFC_CLASS_SPY && !assembling(b) && !recoveryOwner(b) &&
       boostTeam.demo!=b && lethalLane(b))return false;
    if(boreRoute(b,m))return true;
    if(dockRoute(b,m))return true;
    if(v.playerclass==TFC_CLASS_SPY && !b->bot_has_flag && !recoveryOwner(b) &&
       planAmbush(b,m,ambush[n]))return spyRun(b,m,ambush[n]);
    if(!b->bot_has_flag && boostTeam.demo!=b && m.team==vulpine::profiles::map.attacker && !specialist(b) &&
       !assembling(b) && !b->enemy.ptr && !recoveryOwner(b)){
        int pass=timedPassage(b,m.goal);
        if(indexOK(pass) && go(b,pass))return true;
    }
    if(objectivePlay(b))return true;
    if(!b->bot_has_flag){
        // A reported gun can be the reason the rest of the team cannot
        // advance. Check the Spy's approach before a routine regroup.
        if(v.playerclass==TFC_CLASS_SPY && planAmbush(b,m,ambush[n]))return spyRun(b,m,ambush[n]);
        if(flagRoomControl(b) || collectHandoff(b))return true;
        if(regroup(b,x))return true;
        if(v.playerclass==TFC_CLASS_DEMOMAN && m.team==1-vulpine::profiles::map.attacker &&
           (vulpine::profiles::map.kind==vulpine::profiles::Assault || vulpine::profiles::map.kind==vulpine::profiles::Shared)){
            planPack(b,m);
            if(m.mode==Plant)return packRun(b,m);
        }
        if(guardOther(b))return true;
    }
    // Do not consume a boost scan on an airborne tick. In a sustained
    // hopping chain the very next command can be the only launch frame.
    const auto& hop=hops[n];
    const bool touchdown=hop.player==b->pEdict && hop.spawn==b->last_spawn_time &&
        hop.inFlight && hop.sawAir && now>=hop.last && now-hop.last<.2f;
    if(grounded(b) && (now>=x.sweep || touchdown || b->bot_has_flag) &&
       (b->bot_has_flag?now>=m.retryCap:now>=m.cooldown) &&
       !botdontshoot && !buildingHere(b) && !tending(b)){
        x.sweep=now+.115f;
        if(canBoost(b)){
            bool taken=false;
            if(b->bot_has_flag)m.retryCap=now+.04f;
            if(b->bot_has_flag && floorAt(b,wp(m.goal)) && POINT_CONTENTS(wp(m.goal)-Vector(0,0,29))==CONTENTS_EMPTY)
                taken=directCap(b,m);
            if(!taken && !m.team && !b->bot_has_flag && blueAssault(m) &&
               !specialist(b) && boostTeam.demo!=b && !recoveryOwner(b) &&
               !assembling(b) && indexOK(m.goal) && !b->enemy.ptr && !b->sentryThrow.gun &&
               !b->tossNade && !b->nadePrimed && !requested(b)){
                // A teammate can enter the fight directly on the pad too.
                // Keep every Blue explosive jump aimed at the live goal.
                const auto start=standing(v),end=wp(m.goal);
                Vector direction=end-start;direction.z=0;
                const float distance=direction.Length2D();
                const bool rocket=v.playerclass==TFC_CLASS_SOLDIER;
                const bool conc=v.playerclass==TFC_CLASS_MEDIC || v.playerclass==TFC_CLASS_SCOUT;
                const auto type=rocket?Rocket:conc?HandConc:HandFrag;
                if(distance>=(rocket?280:450) && distance<=(rocket?finalRocketRange:870.f) &&
                   DotProduct(v.velocity,direction.Normalize())>runningSpeed(b)*.58f &&
                   (rocket || (bot_use_grenades && b->grenades[conc?SecondaryGrenade:PrimaryGrenade]>0 &&
                     (!capGun(b,m.goal) || behindCover(b,start)))) &&
                   durable(b,type) && !boostBlocked(b,start) && dryStep(b,end)){
                    float peak=capArc(b,start,end,type);
                    if(peak>0 && take(b,m,b->current_wp,m.goal,type,peak,true)){
                        m.stride=!rocket;taken=true;
                    }
                }
            }
            if(!taken && m.team)taken=shortcut(b,m);
            if(taken)return jumpRun(b,m);
        }
    }
    if(b->bot_has_flag)return runFlag(b,m);
    return fieldRepair(b) || destroyExit(b);
}
