// Modified for Vulpine on 2026-12-24.
// Modified for Vulpine on 2026-12-19.
// SPDX-License-Identifier: GPL-2.0-or-later
// Included in namespace vulpine::ai.
// A position is an instruction to walk, not a teleport. A shot only
// counts after a live, owned, settled pipe is found on the target.
constexpr float flagTolerance=3.f;
struct Placement {
    edict_t *player=nullptr,*item=nullptr;
    int serial=0,stage=-1,tries=0,seen=0,count=0,via=-1,cover=-1;
    float floorOffset=0,refill=0,spawn=0,last=0,wait=0,progress=0,best=1e6f,check=0,rest=0;
    // Scoped to the bot life and this particular stationary flag.
    struct FailedPost {Vector at{0,0,0};float until=0;};
    std::array<FailedPost,5> misses{};
    unsigned cursor=0;
    float legBest=1e6f;
    bool local=false,slope=false,picked=false,retreat=false,screen=false,corner=false;
    Vector hide{0,0,0},origin{0,0,0},pose{0,0,0},watch{0,0,0},previous{0,0,0};
    Vector unsafe{0,0,0};
    float unsafeUntil=0,scanCover=0;
};
inline Placement places[32]{};
inline bool terrain(const bot_t* b,Vector p,Vector& stand,Vector& n){
    TraceResult tr{};
    UTIL_TraceLine(p+Vector(0,0,42),p-Vector(0,0,70),ignore_monsters,b->pEdict,&tr);
    if(tr.fStartSolid || tr.fAllSolid || tr.flFraction>=1 || tr.vecPlaneNormal.z<.71f)return false;
    n=tr.vecPlaneNormal;
    float rise=16.f*(std::fabs(n.x)+std::fabs(n.y))/n.z;
    stand=tr.vecEndPos+Vector(0,0,36.125f+rise);
    if(VulpineHazard(tr.vecEndPos) || POINT_CONTENTS(tr.vecEndPos+Vector(0,0,4))!=CONTENTS_EMPTY)return false;
    if(floorAt(b,stand))return true;
    // The point trace can hit a lower tread than the standing hull.
    // Resolve that small discrepancy without accepting a drop or wall.
    TraceResult step{};
    g_engfuncs.pfnTraceHull(stand+Vector(0,0,18),stand-Vector(0,0,1),1,1,b->pEdict,&step);
    if(step.fStartSolid || step.fAllSolid || step.flFraction>=1 || step.vecPlaneNormal.z<.71f)return false;
    stand.z+=18.125f-19.f*step.flFraction;
    return true;
}
// A stair can support the 32-unit player hull on the next tread while
// the dropped item rests on the lower one. Measure the item with a point
// trace and use the standing hull only to validate the firing position.
inline bool treadAt(const bot_t* b,Vector p,Vector& foot,Vector& normal){
    TraceResult tr{};
    UTIL_TraceLine(p+Vector(0,0,32),p-Vector(0,0,72),ignore_monsters,b->pEdict,&tr);
    if(tr.fStartSolid || tr.fAllSolid || tr.flFraction>=1 || tr.vecPlaneNormal.z<.71f ||
       VulpineHazard(tr.vecEndPos) || POINT_CONTENTS(tr.vecEndPos+Vector(0,0,4))!=CONTENTS_EMPTY)return false;
    foot=tr.vecEndPos;normal=tr.vecPlaneNormal;
    return true;
}
inline bool walkway(const bot_t* b,Vector a,Vector dest){
    Vector d=dest-a;
    if(d.Length2D()>157 || std::fabs(d.z)>std::max(11.f,d.Length2D()*.79f))return false;
    TraceResult tr{};
    const Vector lift(0,0,4);
    g_engfuncs.pfnTraceHull(a+lift,dest+lift,1,1,b->pEdict,&tr);
    if(tr.fStartSolid || tr.fAllSolid || tr.flFraction<1)return false;
    int steps=1+int(d.Length2D()/15);
    for(int i=1;i<=steps;i++){
        Vector step=a+d*(float(i)/steps);
        if(VulpineHazard(step-Vector(0,0,36)) || !floorAt(b,step) || POINT_CONTENTS(step-Vector(0,0,30))!=CONTENTS_EMPTY)return false;
    }
    return true;
}
inline void walkTo(bot_t* b,Vector dest,bool precise=false){
    auto& v=b->pEdict->v;
    Vector delta=dest-standing(v);delta.z=0;
    float t=b->f_think_time;
    b->branch_waypoint=-1;b->f_duck_time=b->f_pause_time=0;
    b->f_dontEvadeTime=b->f_bunnyHopTime=t+.3f;
    b->f_current_wp_deadline=t+BOT_WP_DEADLINE;
    v.button&=~(IN_DUCK|IN_ATTACK|IN_ATTACK2|IN_JUMP|IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT);
    const bool demo=v.playerclass==TFC_CLASS_DEMOMAN;
    if(delta.Length2D()>(demo?14.f:1.f))BotSetFacing(b,v.origin+v.view_ofs+delta);
    float yaw=v.v_angle.y*.01745329252f;
    const float distance=delta.Length2D();
    float pace=std::clamp(distance*4.5f,precise?16.f:54.f,165.f);
    if(v.playerclass==TFC_CLASS_ENGINEER && b->f_max_speed>0)
        pace=distance>=46.f?b->f_max_speed:std::min(b->f_max_speed,std::max(precise?16.f:42.f,distance*5.2f));
    if(demo && distance<18)pace=distance<2.f?0.f:distance*3.f;
    Vector step=delta.Normalize()*pace;
    b->f_move_speed=step.x*std::cos(yaw)+step.y*std::sin(yaw);
    b->f_side_speed=step.x*std::sin(yaw)-step.y*std::cos(yaw);
}
inline bool approach(bot_t* b,int to){
    if(!indexOK(to) || !WaypointAvailable(to,1))return false;
    b->goto_wp=to;b->branch_waypoint=-1;
    b->f_side_route_time=b->f_think_time+1;
    b->f_duck_time=b->f_pause_time=0;
    b->pEdict->v.button&=~(IN_ATTACK|IN_DUCK);
    return BotNavigateWaypoints(b,false);
}
inline Placement& placement(bot_t* b,int stage,Vector point,edict_t* item){
    auto& p=places[b-bots];auto& r=traps[b-bots];float t=b->f_think_time;
    if(p.player!=b->pEdict || p.spawn!=b->last_spawn_time || p.item!=item ||
       (item && p.serial!=item->serialnumber) || p.stage!=stage || t<p.last ||
       (item && (point-p.origin).Length2D()>flagTolerance) || (point-p.origin).Length()>18 || t-p.last>6.f || r.intercept){
        p=Placement{};p.player=b->pEdict;p.spawn=b->last_spawn_time;p.item=item;
        p.serial=item?item->serialnumber:0;p.origin=point;p.stage=stage;p.previous=standing(b->pEdict->v);
        if(item){
            Vector ground,n;
            if(treadAt(b,point,ground,n)){
                p.slope=n.z<.998f;
                const float h=point.z-ground.z;
                if(h>=-4 && h<55)p.floorOffset=std::clamp(h,9.f,16.f)-h;
            }
            p.local=p.slope || (point-waypoints[stage+3].origin).Length2D()<75 || (p.previous-point).Length2D()<128;
        }
        bool same=r.player==p.player && r.spawn==p.spawn && t>=r.refreshed;
        float shot=same?r.nextShot:0,det=same?r.nextDet:0;
        r=Trap{};r.player=p.player;r.spawn=p.spawn;r.flag=item;r.stage=stage;
        r.drop=item!=nullptr;r.pad=!item;r.nextShot=shot;r.nextDet=det;
    }
    r.shot.flagAim=item!=nullptr;
    p.last=t;r.refreshed=t;r.base=point+Vector(0,0,p.floorOffset);
    return p;
}
inline void flagSuccess(Placement& p){
    p.tries=0;p.wait=p.rest=0;p.cursor=0;
    for(auto& missed:p.misses)missed.until=0;
}
inline bool missedPost(const Placement& p,Vector test,float now){
    for(const auto& missed:p.misses)
        if(missed.until>now && (test-missed.at).Length2D()<54.f)return true;
    return p.tries && (test-p.previous).Length2D()<32.f;
}
// A valid detour can increase Euclidean distance. Credit progress to
// the selected ingress too, without refreshing the timer on oscillation.
inline bool progressVia(const bot_t* b,Placement& p,Vector from){
    if(!p.item || p.retreat || !indexOK(p.via) || !indexOK(b->current_wp))return false;
    const int path=WaypointDistanceFromTo(b->current_wp,p.via,b->current_team);
    if(path<0)return false;
    float left=path+(waypoints[b->current_wp].origin-from).Length();
    if(left+12>=p.legBest)return false;
    p.legBest=left;return true;
}
inline void resetAim(Placement& p,Trap& r,const bot_t* b){
    r.volley=false;
    if(r.shot.slope && r.shotAt<0){
        // A range learned on one ramp bearing is unsafe on the next.
        r.shot.measured=false;r.shot.drift=0;r.shot.perDegree=11;
    }
    if(p.item && p.picked && !p.retreat)
        p.misses[p.cursor++%5]={p.pose,b->f_think_time+13.f};
    p.legBest=1e6f;
    ++p.tries;p.local=true;p.picked=false;p.wait=0;p.best=1e6f;
    p.previous=p.item && !p.retreat ? p.pose : standing(b->pEdict->v);
    p.seen=r.failed; // carry range and aim corrections into the next attempt
    if(p.tries%4==0 && !p.item){p.rest=b->f_think_time+3;p.retreat=true;}
}
// Use the dry approaches behind the pad. The centre of the pad is six
// units higher than the lanes and too close to shoot from. Face along
// the bridge at Intake so a long round runs toward dry land.
inline int pipeApproach(int cap){
    return cap==3?130:(cap==4?417:479);
}
inline Vector capPose(int cap,int attempt,float wanted=226.f){
    const Vector center=waypoints[cap].origin;
    const Vector axis=cap==3?Vector(0,1,0):(cap==4?Vector(-1,0,0):Vector(0,-1,0));
    const Vector side(-axis.y,axis.x,0);
    const int slot=attempt%4;
    // The dry landing at the head of the left staircase faces the 02 pad.
    if(cap==4 && attempt==0 && std::fabs(wanted-226.f)<.01f)
        return center+Vector(-204,34,-6);
    const float offset=cap==3?20.f:38.f;
    const float extra=slot<2?0.f:36.f;
    float range=std::clamp(wanted+extra,204.f,cap==4?268.f:350.f);
    // At Turbines keep the longer shots on the continuous strip of floor.
    float cross=slot%2?-offset:offset;
    if(cap==4 && range>204.f)cross=slot%2?-66.f:-30.f;
    return center+axis*range+side*cross-Vector(0,0,6);
}
// Check an actual walk back, including the six-unit lip. Keep the
// short movement test used by other roles unchanged.
inline bool firingWalk(const bot_t* b,Vector from,Vector to,float maxWalk=385.f){
    if(walkway(b,from,to))return true;
    auto d=to-from;
    if(d.Length2D()>maxWalk || std::fabs(d.z)>std::max(11.f,d.Length2D()*.73f))return false;
    TraceResult tr{};
    const int steps=1+int(d.Length2D()/13);
    Vector foot=from;
    for(int i=1;i<=steps;i++){
        Vector q=from+d*(float(i)/steps);
        // Let the standing hull climb one real stair at a time. A
        // straight chord cuts through a flight even when fully walkable.
        q.z=foot.z;
        Vector lift(0,0,18.1f);
        g_engfuncs.pfnTraceHull(foot+lift,q+lift,1,1,b->pEdict,&tr);
        if(tr.fStartSolid || tr.fAllSolid || tr.flFraction<1)return false;
        g_engfuncs.pfnTraceHull(q+lift,q-lift,1,1,b->pEdict,&tr);
        if(tr.fStartSolid || tr.fAllSolid || tr.flFraction>=1 || tr.vecPlaneNormal.z<.71f)return false;
        foot=q+lift*(1.f-2.f*tr.flFraction)+Vector(0,0,.1f);
        if(VulpineHazard(foot-Vector(0,0,36)) || POINT_CONTENTS(foot-Vector(0,0,28))!=CONTENTS_EMPTY)return false;
    }
    return std::fabs(foot.z-to.z)<10.f;
}
inline bool padPosition(bot_t* b,Placement& p,Trap& r,int cap){
    const int via=pipeApproach(cap);
    const Vector anchor=waypoints[via].origin;
    const float wanted=p.item && !r.shot.measured?openingDistance(b,p.slope):r.shot.setback();
    for(int i=0;i<8;i++){
        Vector s=capPose(cap,p.tries+i,i<4?wanted:(p.item?268.f:216.f));
        float dist=(s-r.base).Length2D();
        if(dist<(p.item?flagMinimum:minimumSetback)+10.f || dist>maximumSetback-10.f ||
           (p.tries && (s-p.previous).Length2D()<28) ||
           !floorAt(b,s) || !firingWalk(b,anchor,s) ||
           !clear(s-Vector(0,0,6),r.base+Vector(0,0,8)) ||
           !floorLane(b,s-Vector(0,0,36),r.base-Vector(0,0,6),false))continue;
        p.local=true;p.pose=s;p.via=via;
        return true;
    }
    return false;
}
// Look for a wall close to the guard that blocks the approach AND
// someone standing at the trap. Avoid a narrow shadow behind a post.
inline bool cornerWall(Vector stand,Vector from,bool nearby){
    Vector axis=stand-from;axis.z=0;
    if(axis.Length2D()<60)return false;
    const auto side=Vector(-axis.y,axis.x,0).Normalize()*19;
    Vector low=stand-Vector(0,0,10),high=stand+Vector(0,0,31);
    return screenedRay(low,from,nullptr,nearby?215.f:0.f) &&
           screenedRay(stand-Vector(0,0,31),from) &&
           screenedRay(low+side,from) && screenedRay(low-side,from) &&
           screenedRay(high+side,from) && screenedRay(high-side,from);
}
inline bool crouchHidden(Vector,Vector);
inline bool pipeCorner(Vector stand,Vector front,Vector mark){
    const Vector danger=mark+Vector(0,0,28);
    if(cornerWall(stand,danger,true) && cornerWall(stand,front,false))return true;
    // A low wall is also valid when it screens the entire crouched
    // bot from both the flag and the lane used to reach it.
    return crouchHidden(stand,danger) && crouchHidden(stand,front);
}
// Restrict the waiting post only. A Red flag guard can leave a spawn,
// traverse it, or use it to escape a detpack. On CTF the home flag can
// be known by its anchor before the bot sees the item entity.
inline bool spawnPost(const bot_t* b,const Placement& p,Vector at){
    return b->current_team==1 && (p.item || (!usesDamLayout() && vulpine::profiles::map.kind==vulpine::profiles::Capture))
        && VulpineSpawnRoom(at);
}
inline bool watchingFlag(const Placement& p){
    return p.item || (!usesDamLayout() && vulpine::profiles::map.kind==vulpine::profiles::Capture);
}
inline Vector watchMark(const Placement& p){return flagSignal(p.origin+Vector(0,0,p.floorOffset));}
enum PostView { NoView, LaneView, StandingView, CrouchView };
inline PostView postView(const bot_t* b,const Placement& p,Vector stand,Vector* toward=nullptr){
    if(!watchingFlag(p))return CrouchView;
    const Vector mark=watchMark(p);
    const float range=(stand-mark).Length2D();
    if(range<165 || range>watchRange)return NoView;
    auto sees=[&](Vector eye){return (eye-mark).Length()<=watchRange && clear(eye,mark);};
    if(sees(stand-Vector(0,0,6)))return CrouchView;
    if(!lowDefender(b) && sees(stand+Vector(0,0,28)) && floorAt(b,stand))return StandingView;
    // A low slit may show only the oncoming player's upper body, or
    // the last few strides of the approach before the flag disappears.
    Vector axis=p.watch-mark;axis.z=0;
    if(range>465 || axis.Length2D()<100)return NoView;
    axis=axis.Normalize();
    const Vector eye=stand-Vector(0,0,6);
    if((eye-mark).Length()>watchRange)return NoView;
    const Vector side(-axis.y,axis.x,0);
    for(Vector step:{Vector(0,0,0),axis*65,axis*108,axis*64+side*53,axis*64-side*53}){
        Vector lane=mark+step+Vector(0,0,19);
        if(!clear(eye,lane) || !clear(lane,mark))continue;
        if(step.Length2D()>0){
            Vector feet,n;
            if(!treadAt(b,lane-Vector(0,0,40),feet,n))continue;
            lane=feet+Vector(0,0,56);
            if(std::fabs(lane.z-mark.z)>58 || !clear(eye,lane) || !clear(lane,mark))continue;
        }
        if(toward)*toward=lane;
        return LaneView;
    }
    return NoView;
}
inline void holdPost(bot_t* b,Placement& p,Vector target){
    auto& v=b->pEdict->v;
    const float t=b->f_think_time;
    // Peek on a clock. The input can take a frame or more to raise the
    // player's eyes. Anticipation relies on a recent sighting, never the requested eye height.
    bool peek=false;
    if(watchingFlag(p)){
        target=watchMark(p);
        const PostView view=postView(b,p,standing(v),&target);
        if(view==NoView)p.cover=-1;
        peek=!lowDefender(b) && view==StandingView && std::fmod(std::max(0.f,t-p.check),2.4f)>=1.65f;
    }
    b->f_move_speed=b->f_side_speed=0;
    v.button&=~(IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT|IN_JUMP);
    if(peek){v.button&=~IN_DUCK;b->f_duck_time=0;}
    else {v.button|=IN_DUCK;b->f_duck_time=t+.20f;}
    BotSetFacing(b,target);
}
inline bool badRetreat(const bot_t* b,const Placement& p,Vector at){
    return p.unsafeUntil>b->f_think_time && (at-p.unsafe).Length()<115;
}
inline int standbyPost(const bot_t* b,Placement& p,int usual){
    if(indexOK(usual) && !spawnPost(b,p,waypoints[usual].origin) &&
       !badRetreat(b,p,waypoints[usual].origin) && postView(b,p,waypoints[usual].origin)){
        p.hide=waypoints[usual].origin;
        return usual;
    }
    // A sparse graph might offer no screened corner. Keep the trap
    // active from reachable ground outside instead of defaulting to base.
    int pick=-1;
    float best=1e8f;
    for(int i=0;i<num_waypoints;++i){
        if(!normal(i) || !vulpine::profiles::usable(i,b->current_team))continue;
        Vector at=waypoints[i].origin;
        float range=(at-p.origin).Length2D();
        if(range<165 || range>1050 || std::fabs(at.z-p.origin.z)>200)continue;
        int run=WaypointDistanceFromTo(b->current_wp,i,b->current_team);
        float cost=run+std::fabs(range-330)+(badRetreat(b,p,at)?3200.f:0.f);
        if(run<0 || run>1800 || cost>=best || spawnPost(b,p,at) ||
           !route(b->current_wp,i,b->current_team) || !walkway(b,at,at) || !postView(b,p,at))continue;
        pick=i;best=cost;p.hide=at;
    }
    if(pick<0 && watchingFlag(p) && vulpine::profiles::usable(b->current_wp,b->current_team)){
        const Vector here=standing(b->pEdict->v);
        if(!spawnPost(b,p,here) && !spawnPost(b,p,waypoints[b->current_wp].origin) &&
           postView(b,p,here) && walkway(b,here,here)){
            p.hide=here;return b->current_wp;
        }
    }
    if(pick<0)p.hide=Vector(0,0,0);
    return pick;
}
// Prefer real corners. Keep a sightline to the objective as a fallback
// if the room only offers partial concealment.
inline int shelter(const bot_t* b,Placement& p,int usual,int lane){
    Vector target=watchingFlag(p)?watchMark(p):p.origin+Vector(0,0,20);
    if(usesDamLayout() && !indexOK(lane))lane=entry(p.stage,p.origin);
    Vector front=indexOK(lane)?waypoints[lane].origin+Vector(0,0,24):
        p.origin+(usesDamLayout()?frontOfCap(p.stage):Vector(1,0,0))*385+Vector(0,0,55);
    auto& foe=b->enemy;
    if(foe.ptr && foe.f_lastSeen+.4f>b->f_think_time &&
       (foe.lastLocation-p.origin).Length2D()>135)front=foe.lastLocation+Vector(0,0,20);
    p.watch=front;
    Vector dir=front-p.origin;dir.z=0;dir=dir.Normalize();
    Vector side(-dir.y*56,dir.x*56,0);
    int pick=standbyPost(b,p,usual);
    const bool relocating=watchingFlag(p) && p.unsafeUntil>b->f_think_time;
    float high=relocating && pick>=0 && !badRetreat(b,p,p.hide)?-4000.f:-1e8f;
    p.corner=p.screen=false;
    int examined=0;
    for(int pass=0;pass<2;++pass){
      if(pass && p.corner)break;
      for(int i=0;i<num_waypoints;i++){
        if((i!=usual && !normal(i)) || !WaypointAvailable(i,b->current_team))continue;
        Vector a=waypoints[i].origin;
        float distance=(a-p.origin).Length2D();
        if(distance<165 || distance>(pass?990.f:735.f) || std::fabs(a.z-p.origin.z)>175)continue;
        int run=WaypointDistanceFromTo(b->current_wp,i,b->current_team);
        if(run<0 || run>1800 || !route(b->current_wp,i,b->current_team) || spawnPost(b,p,a))continue;
        Vector toward=target-a;toward.z=0;toward=toward.Normalize();
        Vector strafe(-toward.y,toward.x,0);
        // A navigation node is often in the middle of a corridor. Search
        // left/right for an actual protected shoulder beside that node.
        constexpr float shifts[]={0,-33,33,-65,65,-95,95};
        for(int k=0;k<(pass?16:7);++k){
            // The open Spillway ramp has no cover on its axis. Look
            // behind nearby corners if lateral checks find nothing.
            float step=pass?86.f:shifts[k];
            float theta=k*.392699082f;
            Vector offset=pass?Vector(std::cos(theta),std::sin(theta),0)*step:strafe*step;
            Vector dest=a+offset;
            const Vector eye=dest-Vector(0,0,6);
            if(watchingFlag(p) && (dest-target).Length2D()>watchRange)continue;
            if(!usesDamLayout() && ++examined>(relocating?220:98))return pick;
            if(relocating && badRetreat(b,p,dest))continue;
            if((dest-p.origin).Length2D()<202)continue;
            bool screened=crouchHidden(dest,front);
            if(!screened && (pass || p.screen))continue;
            const bool corner=screened && pipeCorner(dest,front,target);
            const auto view=postView(b,p,dest);
            if(!view || (!corner && (p.corner || (!watchingFlag(p) &&
               (!clear(eye,target) || !clear(eye,p.origin+Vector(0,0,34)))))))continue;
            int flanks=int(!clear(eye,front+side))+int(!clear(eye,front-side));
            float value=(corner?4400.f:screened?1800.f:0.f)+flanks*105.f-.37f*run-
                .33f*std::fabs(step)-.22f*std::fabs(310-distance)+(i==usual?35.f:0.f);
            if(view==StandingView)value-=175;
            if(view==LaneView)value-=1120;
            if(badRetreat(b,p,dest))value-=7300;
            if(value<=high || spawnPost(b,p,dest) || !walkway(b,a,dest))continue;
            p.hide=dest;pick=i;high=value;p.screen=screened;p.corner=corner;
        }
    }
    }
    return pick;
}
inline Vector wp(int i) {return waypoints[i].origin;}
#include "vulpine_shelter.h"
inline int inCover(bot_t* b,Placement& p,Trap& r,int post,int lane){
    auto& v=b->pEdict->v;
    const float t=b->f_think_time;
    if(!vulpine::profiles::usable(p.cover,b->current_team) || exposedPost(b,p)){
        p.cover=defendFromCover(b,p,post,lane);
        p.check=t;p.scanCover=t+.55f;
        if(!indexOK(p.cover)){p.retreat=false;return JOB_TERMINATED;}
    }
    Vector point=p.hide;
    auto d=point-standing(v);
    const bool inside=d.Length()<=9 && spawnPost(b,p,standing(v));
    if((d.Length()>8 || inside) && walkway(b,standing(v),point) && v.movetype!=MOVETYPE_FLY && !v.waterlevel){
        walkTo(b,point);return JOB_UNDERWAY;
    }
    if(inside || d.Length()>9.f || (standing(v)-p.origin).Length2D()<155){
        if(!approach(b,p.cover)){p.cover=-1;BotFindCurrentWaypoint(b);}
        return JOB_UNDERWAY;
    }
    b->f_move_speed=b->f_side_speed=0;b->f_bunnyHopTime=t+.3f;
    b->f_current_wp_deadline=t+BOT_WP_DEADLINE;
    v.button&=~(IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT|IN_JUMP);
    b->f_dontEvadeTime=t+.26f;
    holdPost(b,p,p.origin+Vector(0,0,20));
    return JOB_UNDERWAY;
}
// Without a level strip, a continuous stair flight can connect a landing
// to the flag. Confirm every step and reject holes, liquids and cliffs.
inline bool steppedLane(const bot_t* b,Vector top,Vector end){
    int steps=1+int((top-end).Length2D()/14);
    Vector last=top,surface,n;
    for(int i=1;i<=steps;i++){
        Vector q=top+(end-top)*(float(i)/steps);
        q.z=last.z;
        if(!treadAt(b,q,surface,n) || std::fabs(surface.z-last.z)>18.1f)return false;
        last=surface;
    }
    return std::fabs(last.z-end.z)<2;
}
// Pick an ingress independently of the heading, speed, or distance of
// the current guard. Reaching the same post may require different paths.
inline int postEntry(bot_t* b,Vector post){
    float nearest=386;int via=-1,team=b->current_team;
    for(int i=0;i<num_waypoints;i++){
        if(!normal(i) || !WaypointAvailable(i,team))continue;
        float d=(waypoints[i].origin-post).Length();
        if(d>=nearest || !route(b->current_wp,i,team) ||
           !firingWalk(b,waypoints[i].origin,post))continue;
        nearest=d;via=i;
    }
    return via;
}
// The steep shot bounces within a few units of the crouched player,
// offset to the barrel side. A ramp seam under the muzzle can throw
// the whole group away even if the target and stance are at one height.
inline float bounceCost(const bot_t* b,Vector from,Vector to){
    Vector d=to-from;d.z=0;
    if(d.Length2D()<1)return 1000;
    d=d.Normalize();
    Vector right(d.y,-d.x,0),foot,n;
    if(!treadAt(b,from,foot,n))return 1000;
    // A steep first contact can send even the steepest shot
    // back down the ramp, behind the shooter.
    if(n.z<.99f)return 1000;
    float worst=0;
    for(float lead:{-8.f,6.f,22.f}){
        Vector impact,plane;
        if(!treadAt(b,foot+right*8.f+d*lead,impact,plane))return 1000;
        float seam=std::fabs(DotProduct(impact-foot,n));
        if(seam>10 || DotProduct(n,plane)<.90f)return 1000;
        // The horizontal part of the normal points downhill. A pitch
        // change alone won't cure cross-slope deflection or a long roll.
        worst=std::max(worst,seam*18.f+520.f*std::fabs(DotProduct(right,plane))+
            490.f*std::max(0.f,DotProduct(d,plane))+320.f*(1.f-plane.z));
    }
    return worst;
}
inline bool flagPost(bot_t* b,Placement& p){
    auto& r=traps[b-bots];
    auto& shot=r.shot;shot.flagAim=true;
    Vector foot,n;
    if(!treadAt(b,p.origin,foot,n))return false;
    bool stair=false;
    if(n.z>.998f){
        for(Vector side:{Vector(32,0,0),Vector(-32,0,0),Vector(0,32,0),Vector(0,-32,0)}){
            Vector lower,plane;
            if(!treadAt(b,foot+side,lower,plane))continue;
            float diff=std::fabs(lower.z-foot.z);
            if(diff>=5 && diff<=20 && plane.z>.998f){stair=true;break;}
        }
    }
    // Survey from the same map axis each time, or run across the contour
    // on ramps. Never inherit the previous guard's direction or aim data.
    Vector zero=n.z<.998f?Vector(-n.y,n.x,0).Normalize():Vector(0,-1,0);
    const Vector side(-zero.y,zero.x,0);
    const float wanted=shot.measured?shot.setback():openingDistance(b,p.slope);
    // On Dustbowl's last flat, the former straight -Y firing axis led
    // directly onto the bridge. Work from the flat wings instead, keeping
    // the flag in view without putting a defender in the carrier lane.
    const bool lastDeck=!usesDamLayout() && b->current_team==1 && vulpine::profiles::active(b) &&
        !std::strcmp(STRING(gpGlobals->mapname),"dustbowl") &&
        indexOK(vulpine::profiles::map.defend(1)) &&
        (waypoints[vulpine::profiles::map.defend(1)].origin-Vector(544,768,36)).Length()<42 &&
        std::fabs(foot.x-544)<335 && foot.y>176 && foot.y<865 && std::fabs(foot.z)<75;
    const float radii[]={wanted,366,334,386,318,350,310,282,268,256};
    const auto target=r.base+Vector(0,0,6);
    float best=-1e7f,localBest=-1e7f;
    Vector local;bool localSlope=false;
    for(int ring=0;ring<int(sizeof(radii)/sizeof(radii[0]));++ring){
        const int samples=ring<5?16:ring==5?64:128;
        const float radius=radii[ring];
        for(int k=0;k<samples;k++){
            float a=(6.283185307f/samples)*k;
            Vector dir=zero*std::cos(a)+side*std::sin(a),post,normal;
            Vector test=foot+dir*radius+Vector(0,0,12);
            if(missedPost(p,test,b->f_think_time))continue;
            bool found=false;
            for(float dz:{0.f,76.f,-76.f,148.f,-148.f}){
                if(!stair && std::fabs(dz)>76)break;
                if(terrain(b,test+Vector(0,0,dz),post,normal)){found=true;break;}
            }
            if(!found)continue;
            Vector ground=post-Vector(0,0,36);
            float rise=std::fabs(ground.z-foot.z);
            bool slope=p.slope || stair || rise>32 || normal.z<.998f;
            // Shooting up a row of risers is a last resort. Favor a
            // level landing or an angle down the stairs even if slightly
            // farther from the preferred horizontal range.
            float score=-1.6f*rise+DotProduct(dir,zero)*6.f-
                .75f*std::fabs(radius-wanted)-3.f*std::max(0.f,foot.z-ground.z-16.f);
            if(p.slope){
                // The uphill side gives a downward shot. Prefer a
                // flat stance below the target, shooting into the rise.
                score-=6.f*std::max(0.f,ground.z-foot.z-6.f);
            }
            if(lastDeck){
                // Keep the default stance deterministic, try a different
                // bearing on misses even when range calibration changes.
                float wing=std::fabs(post.x-544);
                score+=std::min(wing,228.f)*.32f-std::max(0.f,388.f-post.y)*.86f;
                if(post.y<356 && wing>82)score-=165;
                if(p.tries && (post-p.previous).Length2D()<96)score-=110.f;
                if(p.tries==1)score-=.18f*(post-p.previous).Length2D();
                if(p.tries>1 && (post.x-544)*(p.previous.x-544)<0)score+=28;
            }
            if(p.tries && !lastDeck){
                Vector here=p.previous;
                float dist=(post-here).Length();
                score-=std::min(dist,850.f)*.048f;
                if(dist<=370 && firingWalk(b,here,post))score+=16;
            }
            if(rise>(stair?160.f:90.f) || score<=best ||
               !clear(post-Vector(0,0,6),target))continue;
            if(!floorLane(b,ground,foot,slope) && !(stair && steppedLane(b,ground,foot)))continue;
            float bounce=bounceCost(b,ground,foot);
            if(bounce>=1000)continue;
            score-=bounce;
            if(bounce>2)slope=true;
            Vector beyond;
            if(!treadAt(b,foot-dir*74,beyond,normal) || std::fabs(beyond.z-foot.z)>20)score-=122.f;
            if(score<=best)continue;
            int via=postEntry(b,post);
            if(via<0){
                // A sparse, disconnected graph can still leave a walkable
                // local shot. Use it only if no routed position works.
                float value=score;
                if(value>localBest && firingWalk(b,standing(b->pEdict->v),post)){
                    localBest=value;local=post;localSlope=slope;
                }
                continue;
            }
            best=score;p.pose=post;p.via=via;shot.slope=slope;
        }
        if(best>-1e7f && (best>=-54 || ring>=6))return true;
    }
    if(best>-1e7f)return true;
    if(localBest<=-1e7f)return false;
    p.pose=local;p.via=-1;shot.slope=localSlope;
    return true;
}
inline bool pickPosition(bot_t* b,Placement& p){
    if(p.item)return flagPost(b,p);
    Vector n,under;
    const auto from=standing(b->pEdict->v);
    if(!terrain(b,p.origin,under,n))return false;
    auto& shot=traps[b-bots].shot;
    shot.slope=p.slope;shot.flagAim=p.item!=nullptr;shot.surveyed=true;
    // On a sloping target, survey additional bearings using the
    // same floor contact and barrel-clearance checks as a dropped flag.
    if(p.slope && n.z<.99f){
        bool ok=flagPost(b,p);
        shot.flagAim=false;
        if(ok)return true;
    }
    const float wanted=shot.measured?shot.setback():(p.slope?350.f:313.f);
    // Prefer a level line across a slope over rolling straight downhill.
    Vector base=p.slope?Vector(-n.y,n.x,0):from-p.origin;base.z=0;
    if(base.Length2D()<.1f)base=Vector(0,-1,0);
    base=base.Normalize();
    Vector side(-base.y,base.x,0);
    float high=-1e8f;
    const Vector floor=under-Vector(0,0,36.125f+16.f*(std::fabs(n.x)+std::fabs(n.y))/n.z);
    const auto face=under-Vector(0,0,20);
    const float padRadii[]={wanted,302,336,368,256,226,208,194};
    for(float radius:padRadii){
      const int samples=16;
      for(int k=0;k<samples;k++){
        float theta=(6.283185307f/samples)*k;
        Vector dir=base*std::cos(theta)+side*std::sin(theta);
        Vector at;
        // Probe neighboring elevations for an approach to a raised cap.
        const Vector probe=p.origin+dir*radius;
        if((!terrain(b,probe,at,n) &&
            !terrain(b,probe+Vector(0,0,76),at,n) &&
            !terrain(b,probe-Vector(0,0,76),at,n)) ||
           (p.tries && (at-p.previous).Length2D()<32))continue;
        const bool pitched=p.slope || n.z<.998f || std::fabs(at.z-under.z)>32.f;
        if(std::fabs(at.z-under.z)>87.f ||
           !clear(at-Vector(0,0,6),face) ||
           (pitched && !clear(at-Vector(0,0,6),floor+Vector(0,0,12))) ||
           !floorLane(b,at-Vector(0,0,36),floor,pitched))continue;
        float bounce=bounceCost(b,at-Vector(0,0,36),floor);
        if(bounce>=1000)continue;
        bool direct=firingWalk(b,from,at);
        int via=-1;
        float best=1e6f;
        if(!direct){
            for(int i=0;i<num_waypoints;i++){
                if(!normal(i) || !WaypointAvailable(i,b->current_team))continue;
                float dist=(waypoints[i].origin-at).Length();
                if(dist>157 || dist>=best || !route(b->current_wp,i,b->current_team) ||
                   !firingWalk(b,waypoints[i].origin,at))continue;
                best=dist;via=i;
            }
            if(via<0)continue;
        }
        // Leave a margin of dry ground beyond the flag, especially at
        // open stairwells and along the edge of the Intake pool.
        Vector past,normal;
        bool room=terrain(b,floor-dir*74, past,normal) && std::fabs(past.z-under.z)<20;
        float score=(direct?190.f:0.f)-bounce+DotProduct(dir,base)*18.f+
                 (room?160.f:0.f)-std::fabs(radius-wanted)*1.2f-
                 std::fabs(at.z-under.z)*1.5f-(from-at).Length2D()*.14f-(direct?0:best*.4f);
        if(p.slope){
            score-=7.f*std::max(0.f,at.z-under.z-5.f);
            // On a drop the first bounce can carry well past the
            // trap even at maximum depression. Buy extra runout.
            if(at.z>under.z+18.f)score-=5.f*std::max(0.f,350.f-radius);
        }
        if(score>high){p.pose=at;p.via=via;high=score;shot.slope=pitched || bounce>2;}
      }
      if(high>235.f)break;
    }
    return high>-1e8f;
}
// While a live pipe is settling, do not issue another attack. If a pipe
// vanishes, drops below the pad, rolls clear, or never arrives, reposition.
inline int workTrap(bot_t* b,job_struct& j,Placement& p){
    auto& r=traps[b-bots];auto& v=b->pEdict->v;
    const int limit=pipeLimit;
    const float now=b->f_think_time;
    const int cap=p.stage+3;
    const bool onPad=!p.item || ((p.origin-waypoints[cap].origin).Length2D()<60 &&
        std::fabs(p.origin.z-waypoints[cap].origin.z)<48);
    const int lane=p.item?j.waypointTwo:-1;
    Vector target=r.base;
    Vector entryPoint=indexOK(lane)?waypoints[lane].origin:target+frontOfCap(p.stage)*280;
    b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
    b->f_bunnyHopTime=now+.33f;
    v.button&=~(IN_ATTACK|IN_ATTACK2|IN_JUMP);
    learnBounce(b,r);
    int mask=0,good=pipeLayout(b,target,frontOfCap(p.stage),limit,mask,!p.item);
    r.full=trapReady(good,limit,p.item!=nullptr);
    if(r.shotAt>=0 && !r.full){
        b->f_move_speed=b->f_side_speed=0;
        v.button|=IN_DUCK;b->f_duck_time=now+.18f;
        return JOB_UNDERWAY;
    }
    if(r.full)p.seen=r.failed;
    else if(r.failed!=p.seen || good<p.count)resetAim(p,r,b);
    if(good>p.count){flagSuccess(p);p.progress=now;}
    p.count=good;
    int total=CountPipebombs(b);
    bool dry=pipeEmpty(b);
    if(dry && !r.full && now>=p.refill && BufferedJobIndex(b,JOB_GET_AMMO)<0){
        p.refill=now+1.f;
        if(auto* get=InitialiseNewJob(b,JOB_GET_AMMO)){
            get->waypoint=-1;
            int best=INT_MAX;
            for(int i=0;i<num_waypoints;i++){
                if(!(waypoints[i].flags&W_FL_AMMO) || !WaypointAvailable(i,1) || i==6 || i==14)continue;
                int d=WaypointDistanceFromTo(b->current_wp,i,1);
                if(d>=0 && d<best && route(b->current_wp,i,1)){get->waypoint=i;best=d;}
            }
            if(get->waypoint>=0)SubmitNewJob(b,JOB_GET_AMMO,get);
        }
    }
    if(r.full || dry || now<p.rest || total>=pipeLimit){
        if(!good && !dry && total>=pipeLimit &&
           !pendingMask(r) && now>r.nextShot+.2f &&
           !(b->enemy.ptr && b->enemy.f_lastSeen+.48f>=now &&
             (b->enemy.lastLocation-target).Length()<310.f) && retireOld(b,r,true)){
            p.picked=p.retreat=false;p.count=0;p.wait=0;r.volley=false;
            return JOB_UNDERWAY;
        }
        // The guard can no longer refresh the dropped-flag sighting from
        // a blind corner. Keep only this confirmed, stationary trap alive.
        if(p.item && good>0 && liveDrop(j) && p.item==j.object &&
           p.serial==j.object->serialnumber)j.f_bufferedTime=now;
        // Withdraw over the Red leg, never directly across the moat.
        if(onPad && (standing(v)-waypoints[cap].origin).Length2D()<85){
            int via=approachPad(cap);Vector a=waypoints[via].origin;
            if((a-standing(v)).Length2D()>14 && walkway(b,standing(v),a)){
                walkTo(b,a);return JOB_UNDERWAY;
            }
            if((a-standing(v)).Length()<26)b->current_wp=via;
        }
        p.wait=0;p.picked=false;p.retreat=true;
        return inCover(b,p,r,j.waypoint,lane);
    }
    if(p.retreat){p.retreat=false;p.cover=-1;p.wait=0;p.picked=false;}
    // Always select a measured lane for a stationary flag or pad.
    if(!p.picked){
        p.picked=true;p.progress=now;p.best=1e6f;
        if(onPad && padPosition(b,p,r,cap))p.local=true;
        else if(pickPosition(b,p))p.local=true;
        else {
            p.picked=false;p.rest=now+.75f;
            return inCover(b,p,r,j.waypoint,lane);
        }
    }
    Vector from=standing(v);
    float d=(from-p.pose).Length2D();
    const float tolerance=p.item?8.f:onPad && cap==4?4.f:8.f;
    bool shortOfLane=p.item && (from-target).Length2D()<flagStandMin(p.pose,target,r.shot.measured) && d>1.5f;
    const float travel=(from-p.pose).Length();
    if(progressVia(b,p,from))p.progress=now;
    if(p.best>travel+8){p.best=travel;p.progress=now;}
    if(now-p.progress>(onPad && cap==4?5.5f:3.f) && (d>tolerance || shortOfLane || !floorAt(b,from))){
        resetAim(p,r,b);BotFindCurrentWaypoint(b);return JOB_UNDERWAY;
    }
    bool safe=firingWalk(b,from,p.pose);
    // Enter the Intake bridge via its own node, not diagonally over acid.
    if(onPad && cap==3 && b->current_wp!=pipeApproach(cap) &&
       b->current_wp!=approachPad(cap) && d>24 &&
       std::fabs(from.x-waypoints[cap].origin.x)>36)safe=false;
    if(!safe && now-p.progress>2.4f && d<=tolerance){
        resetAim(p,r,b);BotFindCurrentWaypoint(b);return JOB_UNDERWAY;
    }
    if(!safe || d>tolerance || shortOfLane || v.waterlevel || v.movetype==MOVETYPE_FLY || !(v.flags&FL_ONGROUND)){
        p.wait=0;
        if(safe && !v.waterlevel && v.movetype!=MOVETYPE_FLY)walkTo(b,p.pose,p.item!=nullptr || (onPad && cap==4));
        else if(!approach(b,p.via)){resetAim(p,r,b);BotFindCurrentWaypoint(b);}
        return JOB_UNDERWAY;
    }
    if(indexOK(p.via) && (from-waypoints[p.via].origin).Length()<47)b->current_wp=p.via;
    if((onPad && std::fabs(from.z-waypoints[cap].origin.z)>10) || std::fabs(from.z-p.pose.z)>9){
        resetAim(p,r,b);return JOB_UNDERWAY;
    }
    // A flag on the edge of a pad can itself be next to the
    // nominal stance. Re-evaluate before every shot, including retries.
    if((from-target).Length2D()<(p.item?flagMinimum:minimumSetback) || (from-target).Length2D()>maximumSetback){
        resetAim(p,r,b);return JOB_UNDERWAY;
    }
    r.shot.slope=r.shot.slope || p.slope || std::fabs(from.z-36-target.z)>37;
    if(!p.wait)p.wait=now+(onPad && !p.item && cap==4?
        (b->current_weapon.iId!=TF_WEAPON_PL || !b->current_weapon.iClip?4.7f:3.4f):
        (b->current_weapon.iClip==0?3.4f:2.0f));
    b->f_pause_time=0;
    b->f_move_speed=b->f_side_speed=0;
    if(now>=p.wait){resetAim(p,r,b);return JOB_UNDERWAY;}
    bool busy=lay(b,target,entryPoint,limit,p.item,!p.item || p.local,!p.item);
    if(r.shotAt>=0)p.wait=0;
    if(!busy && !r.full && now>r.nextShot+.35f)resetAim(p,r,b);
    return JOB_UNDERWAY;
}
inline int protectDrop(bot_t* b,job_struct& j){
    auto& p=placement(b,j.object->v.impulse-300,j.object->v.origin,j.object);
    j.origin=j.object->v.origin;
    return workTrap(b,j,p);
}
inline int protectPad(bot_t* b,job_struct& j){
    int cap=j.waypointTwo;
    if(cap<3 || cap>5)return JOB_TERMINATED;
    auto& p=placement(b,cap-3,waypoints[cap].origin-Vector(0,0,30),nullptr);
    return workTrap(b,j,p);
}
