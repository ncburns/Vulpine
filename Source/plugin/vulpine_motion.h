// Modified for Vulpine on 2026-12-25.
// Modified for Vulpine on 2026-12-24.
// Modified for Vulpine on 2026-12-19.
// SPDX-License-Identifier: GPL-2.0-or-later
// Local decisions and ordinary client inputs.
#ifndef VULPINE_MOTION_H
#define VULPINE_MOTION_H
#include "tf_defs.h"
#include "vulpine_nav.h"
#include "vulpine_rockets.h"
extern int bot_use_grenades;
extern bool botdontshoot;
namespace vulpine::ai {
enum Mode { Free, Tunnel, Approach, Boarding, Riding, Walking, Leaving, Resupply, Plant, RunUp, Air, SpyApproach, SpyThrow, SpyEscape, SpyPickupJump };
enum Boost { Rocket, HandConc, HandFrag, Combo };
struct Move {
    edict_t* player=nullptr;
    edict_t* cart=nullptr;
    edict_t* pickup=nullptr;
    int pickSerial=0;
    Vector pickPoint{0,0,0};
    float spawn=0, last=0, limit=0, gateCheck=0, nextUse=0, boarded=0, lastProgress=0;
    float prime=0, jump=0, cooldown=0, best=1e6f, readyAt=0, rolledUntil=0;
    int team=-1, stage=-1, step=0, lane=0, useCount=0, from=-1, land=-1, held=0;
    bool assisting=false;
    bool routePicked=false;
    int laneVia=-1,laneExit=-1;
    float checkLane=0,tryLane=0,reviewLane=0;
    bool chosen=false, shot=false, crossed=false, leftGround=false;
    bool direct=false,rollout=false,sought=false,stride=false;
    float peak=315,wait=0,retryCap=0;
    int rockets=0;bool secondPress=false,carrying=false;
    Vector start{0,0,0};
    Vector shortOf{0,0,0}; // an occupied landing can move the aim back along the same lane
    Vector bow{0,0,0}; // lateral displacement at the middle of the flight
    int goal=-1; // explicit profile destination, or -1 for the dam layout
    Mode mode=Free;
    Boost boost=Rocket;
};
inline Move state[32]{};

// Optional console telemetry. Measure the first touchdown even if the
// carrier loses the objective or the coordinated task has already ended.
struct FlightSample {
    edict_t* player=nullptr;
    float born=0, start=0, peak=0;
    int cap=-1, type=0, serial=0;
    bool flying=false;
};
inline FlightSample flights[32]{};
// A missed landing is evidence about this takeoff, class and target.
// Keep it across deaths, expire it on a new map or a clock reset.
struct ShortLanding {
    unsigned graph=0;
    Vector start{0,0,0};
    int cap=-1;
    float when=-1;
};
inline ShortLanding shortLandings[16]{};
inline Vector flightStart[32]{};
inline bool recentShortLanding(int cls,int cap,Vector start,float now){
    if(cls<=0 || cls>=16)return false;
    const auto& a=shortLandings[cls];
    return a.cap==cap && a.graph==vulpineGraphRevision && now>=a.when &&
        now-a.when<80 && (a.start-start).Length()<115;
}
inline bool flightLog(){
    return g_engfuncs.pfnServerPrint && g_engfuncs.pfnCVarGetFloat && CVAR_GET_FLOAT("vulpine_jump_log")>=1;
}
inline void flightEvent(bot_t* b,const char* event,int cap,int type=4,float peak=0){
    if(!flightLog() || !b || !b->pEdict || !indexOK(cap))return;
    const auto& v=b->pEdict->v;
    Vector d=wp(cap)-v.origin;
    char line[240];
    snprintf(line,sizeof(line),"[flight] %.3f %s slot=%d class=%d kind=%d target=%d xy=%.1f dz=%.1f speed=%.1f vz=%.1f maxVz=%.1f flag=%d\n",
        gpGlobals->time,event,int(b-bots),v.playerclass,type,cap,d.Length2D(),d.z,v.velocity.Length2D(),v.velocity.z,peak,int(b->bot_has_flag));
    g_engfuncs.pfnServerPrint(line);
}
inline void trackFlight(bot_t* b,int cap,int type){
    if(!b || !b->pEdict || !gpGlobals || (type!=4 && !flightLog()))return;
    flightStart[b-bots]=b->pEdict->v.origin;
    flights[b-bots]={b->pEdict,b->last_spawn_time,gpGlobals->time,0,cap,type,b->pEdict->serialnumber,false};
    flightEvent(b,"jump",cap,type);
}
namespace launchMemory {inline void outcome(bot_t*,const char*,float);}
inline void readFlight(bot_t* b){
    auto& s=flights[b-bots];
    if(!s.player)return;
    float t=gpGlobals->time-s.start;
    if(s.player!=b->pEdict || s.serial!=s.player->serialnumber || t<0 || s.born!=b->last_spawn_time){s={};return;}
    const auto& v=s.player->v;
    const char* result=nullptr;
    s.peak=std::max(s.peak,v.velocity.z);
    if(v.deadflag!=DEAD_NO || v.health<=0)result="death";
    else if(t>6)result="timeout";
    else if(!(v.flags&FL_ONGROUND))s.flying=true;
    else if(s.flying){
        result="touchdown";
        if(s.type==4 && indexOK(s.cap) && b->bot_has_flag && s.peak>400 &&
           v.playerclass>0 && v.playerclass<16 && !v.waterlevel){
            const auto start=flightStart[b-bots];
            const Vector d=wp(s.cap)-start, remaining=wp(s.cap)-v.origin;
            Vector axis(d.x,d.y,0);
            if(axis.Length2D()>375 && DotProduct(remaining,axis.Normalize())>185){
                shortLandings[v.playerclass]={vulpineGraphRevision,start,s.cap,gpGlobals->time};
                flightEvent(b,"short",s.cap,4,s.peak);
            }
            // Keep moving along the approach while lining up a second
            // takeoff. A short landing isn't an order to jump immediately.
            auto& m=state[b-bots];
            if(m.player==s.player && remaining.Length2D()>110)
                m.cooldown=std::max(m.cooldown,gpGlobals->time+.48f);
        }
    }
    else if(t>.35f)result="grounded";
    if(result){if(s.type==4)launchMemory::outcome(b,result,s.peak);flightEvent(b,result,s.cap,s.type,s.peak);s={};}
}
inline int capFor(const Move& m){return m.goal>=0 ? m.goal : (m.stage>=0 && m.stage<3 ? m.stage+3 : -1);}
inline bool attacking(const bot_t* b){return b->bot_has_flag && (!b->current_team || vulpine::profiles::runner(b));}
inline bool onRun(const bot_t* b,const Move& m){return b->bot_has_flag && (m.goal>=0 || !m.team) && indexOK(capFor(m));}
inline bool grounded(const bot_t* b){return (b->pEdict->v.flags&FL_ONGROUND)!=0;}
inline bool takingRoute(Mode m) {return m>=Approach && m<=Leaving;}
inline Vector center(edict_t* e){return (e->v.absmin+e->v.absmax)*.5f;}
inline void steer(bot_t* b,Vector p,float speed,bool face=true) {
    auto& v=b->pEdict->v;
    if(face) BotSetFacing(b,p+Vector(0,0,18));
    Vector wish=p-v.origin;wish.z=0;
    float rad=v.v_angle.y*.01745329252f;
    if(wish.Length()>0.01f) wish=wish.Normalize()*speed;
    b->f_move_speed=wish.x*std::cos(rad)+wish.y*std::sin(rad);
    b->f_side_speed=wish.x*std::sin(rad)-wish.y*std::cos(rad);
}
// RunPlayerMove interprets forward and side relative to the final
// camera angle. Keep the world-space velocity request through a yaw turn.
inline void reproject(bot_t* b,float basis){
    float diff=(b->pEdict->v.v_angle.y-basis)*.01745329252f;
    float forward=b->f_move_speed,side=b->f_side_speed;
    b->f_move_speed=forward*std::cos(diff)-side*std::sin(diff);
    b->f_side_speed=forward*std::sin(diff)+side*std::cos(diff);
}
inline bool hullFree(edict_t* e,const Vector& a,const Vector& b) {
    TraceResult tr{};
    g_engfuncs.pfnTraceHull(a,b,1,1,e,&tr);
    return tr.flFraction>=1 && !tr.fAllSolid && !tr.fStartSolid;
}
// Sidestep a visible approaching rocket. Check the whole escape strip
// and recheck the next step on every command, including at perch edges.
struct Evasion {
    edict_t* player=nullptr;
    float spawn=0,last=0,next=0,start=0,end=0;
    Vector goal{0,0,0};
};
inline Evasion evasions[32]{};
inline float footing(bot_t* b,Vector dir,float distance) {
    Vector prev=b->pEdict->v.origin+Vector(0,0,2);
    const int n=std::max(1,int(std::ceil(distance/16)));
    float step=distance/n;
    for(int i=0;i<n;++i) {
        Vector next=prev+dir*step;
        TraceResult a{},down{};
        g_engfuncs.pfnTraceHull(prev,next,0,1,b->pEdict,&a);
        if(a.flFraction<1 || a.fStartSolid || a.fAllSolid) return i*step;
        g_engfuncs.pfnTraceHull(next,next-Vector(0,0,19),1,1,b->pEdict,&down);
        if(down.flFraction>=1 || down.fStartSolid || down.fAllSolid || down.vecPlaneNormal.z<.75f ||
           POINT_CONTENTS(next-Vector(0,0,36))!=CONTENTS_EMPTY) return i*step;
        prev=next;
    }
    return distance;
}
inline bool dodge(bot_t* b) {
    auto& v=b->pEdict->v;
    if(v.playerclass!=TFC_CLASS_SNIPER || !tactics(b))return false;
    auto& r=evasions[b-bots];
    float t=b->f_think_time;
    if(r.player!=b->pEdict || r.spawn!=b->last_spawn_time || t<r.last || t>r.last+.45f)
        r=Evasion{};
    r.last=t;r.player=b->pEdict;r.spawn=b->last_spawn_time;
    if(b->bot_has_flag || b->nadePrimed || !grounded(b) || v.health<=0 ||
       v.movetype==MOVETYPE_FLY || v.waterlevel>0 || (v.flags&FL_DUCKING)){
        r.end=0;return false;
    }
    if(t>=r.end && t>=r.next) {
        r.next=t+.06f;
        float best=1.85f;
        Vector escape(0,0,0);
        edict_t* e=nullptr;
        while((e=FIND_ENTITY_BY_CLASSNAME(e,"tf_rpg_rocket")) && !FNullEnt(e)){
            if(e->free || e->v.flags&FL_KILLME || e->v.effects&EF_NODRAW ||
               (e->v.owner && (e->v.owner==b->pEdict || e->v.owner->v.team==v.team)))continue;
            const auto pos=e->v.origin, vel=e->v.velocity;
            const float s2=DotProduct(vel,vel);
            if(s2<40000 || vel.Length2D()<100)continue;
            float eta=DotProduct(v.origin-pos,vel)/s2;
            if(eta<.14f || eta>=best)continue;
            auto closest=pos+vel*eta;
            if((v.origin-closest).Length()>93 || !linedUp(b,pos,.62f) ||
               !clear(v.origin+v.view_ofs,pos) ||
               !clear(pos,pos+vel*std::max(0.f,eta-80.f/std::sqrt(s2)))) continue;
            Vector right=Vector(vel.y,-vel.x,0).Normalize();
            float miss=DotProduct(v.origin-closest,right);
            float a=footing(b,right,144),c=footing(b,right*(-1),144);
            if(std::max(a,c)<48) continue;
            escape=(c<48 || (a>=48 && a+miss>=c-miss))?right*(a-10):right*(10-c);
            best=eta;
        }
        if(escape.Length2D()<1)return false;
        r.start=t+.09f;r.end=t+std::min(1.25f,best+.12f);
        r.goal=v.origin+escape;
    }
    if(t<r.start || t>=r.end)return false;
    Vector d=r.goal-v.origin;d.z=0;
    if(d.Length()<8 || footing(b,d.Normalize(),std::min(d.Length(),24.f))<std::min(d.Length(),24.f)-.1f) {
        b->f_move_speed=b->f_side_speed=0;
        return true;
    }
    b->f_pause_time=b->f_duck_time=0;
    b->f_bunnyHopTime=t+.4f;
    v.button&=~(IN_JUMP|IN_DUCK|IN_FORWARD|IN_BACK);
    steer(b,r.goal,std::min(d.Length()*5.f,b->f_max_speed),false);
    return true;
}
// Identify one clear point on the current opponent. This never selects
// an unseen enemy. The same test is repeated after the view has turned.
inline bool cannonTarget(bot_t* b, Vector& aim){
    auto* e=b->enemy.ptr;auto& v=b->pEdict->v;
    if(!heavyClass(b) || b->bot_has_flag || botdontshoot || b->nadePrimed || b->tossNade ||
       b->f_blinded_time>b->f_think_time || !e || e->free || e->v.health<=0 ||
       e->v.deadflag!=DEAD_NO || e->v.flags&FL_KILLME || e->v.effects&EF_NODRAW ||
       v.waterlevel>=3 || v.movetype==MOVETYPE_FLY || v.button&IN_USE ||
       b->enemy.f_lastSeen+.27f<b->f_think_time || b->enemy.f_lastSeen>b->f_think_time ||
       b->current_team<0 || b->current_team>=MAX_TEAMS)return false;
    int tm=e->v.team-1;
    if(e->v.playerclass<=0 || tm<0 || tm>=MAX_TEAMS || tm==b->current_team ||
       (team_allies[b->current_team]&(1<<tm)))return false;
    if((v.origin-e->v.origin).Length()>cannonReach(b,b->f_injured_time+.68f>b->f_think_time))return false;
    for(float height:{.47f,1.f,0.f}){
        aim=e->v.origin+e->v.view_ofs*height;
        if(linedUp(b,aim,.45f) && cannonRay(b,aim))return true;
    }
    return false;
}
inline bool cannonPriority(bot_t* b){
    Vector aim;
    return heavyClass(b) && b->current_weapon.iId==TF_WEAPON_AC && heavyShells(b)>0 &&
        cannonTarget(b,aim) && (cannonHeld(b) || linedUp(b,aim,.96f));
}
inline bool trackHeavy(bot_t* b){
    Vector aim;
    if(!cannonTarget(b,aim))return false;
    if(!b->disturbedViewAmount)BotSetFacing(b,aim);
    return true;
}
// A push or regroup order owns the route, but leaves both hands free.
inline bool advanceCannon(bot_t* b){
    if(!heavyClass(b) || b->bot_has_flag || b->sentryThrow.gun)return false;
    auto& v=b->pEdict->v;
    const auto& m=state[b-bots];
    return m.mode==Free && !m.assisting && !v.waterlevel && grounded(b) &&
        !(v.button&(IN_USE|IN_JUMP)) && v.movetype!=MOVETYPE_FLY && trackHeavy(b);
}
inline bool closeHeavyFire(bot_t* b){
    auto* enemy=b->enemy.ptr;
    // Keep carrier shots, building jobs, and alternate weapons independent.
    if(!heavyClass(b) || b->bot_has_flag)return false;
    auto& v=b->pEdict->v;
    const bool equipped=b->current_weapon.iId==TF_WEAPON_AC;
    if(!enemy || enemy->free){
        if(equipped && b->hw.firingAt)v.button&=~IN_ATTACK;
        return false;
    }
    if(enemy->v.playerclass<=0)return false;
    if(equipped)v.button&=~IN_ATTACK;
    Vector aim;
    if(!cannonTarget(b,aim))return false;
    const Vector eye=v.origin+v.view_ofs;
    const float dist=(aim-eye).Length();
    const bool held=cannonHeld(b);
    if(!linedUp(b,aim,dist<96?(held?.76f:.89f):(held?.932f:.981f)))return true;
    // The muzzle can still point at a passing teammate while tracking.
    Vector forward;
    UTIL_MakeVectorsPrivate(v.v_angle,forward,nullptr,nullptr);
    if(!cannonRay(b,eye+forward*dist))return true;
    if(!equipped && heavyGun(b)!=TF_WEAPON_AC && b->f_shoot_time>b->f_think_time)return true;
    heavyAttack(b,true,dist<=60.f);
    if(equipped && (v.button&IN_ATTACK)){
        b->hw.firingAt=enemy;b->hw.firingSerial=enemy->serialnumber;b->hw.lastFire=b->f_think_time;
        b->f_bunnyHopTime=b->f_think_time+.25f;
        if(!indexOK(b->current_wp) || !(waypoints[b->current_wp].flags&(W_FL_JUMP|W_FL_LADDER|W_FL_TFC_JUMP)))
            v.button&=~IN_JUMP;
    }
    return true;
}
inline bool heavyAdvance(bot_t* b){
    if(!closeInstead(b))return false;
    auto& v=b->pEdict->v;
    v.button&=~(IN_ATTACK|IN_ATTACK2);
    if(!grounded(b) || v.movetype==MOVETYPE_FLY || v.waterlevel || v.health<45 ||
       b->enemy.f_lastSeen+.28f<b->f_think_time ||
       BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0)return false;
    Vector d=b->enemy.ptr->v.origin-v.origin;
    if(d.Length()>1000 || std::fabs(d.z)>90 || b->enemy.ptr->v.playerclass<=0 ||
       !clear(v.origin+v.view_ofs,b->enemy.ptr->v.origin))return false;
    d.z=0;d=d.Normalize();
    if(indexOK(b->current_wp)){
        Vector ahead=wp(b->current_wp)-v.origin;ahead.z=0;
        if(ahead.Length()>60 && DotProduct(ahead.Normalize(),d)<.45f)return false;
    }
    if(footing(b,d,85)<80)return false;
    steer(b,v.origin+d*85,b->f_max_speed);
    return true;
}
#include "vulpine_scan.h"
// Sweep the forward sector from the shooting waypoint, with a small
// height change. Actual acquisition still requires the view cone and LOS.
inline bool sweepLane(bot_t* b){
    auto& v=b->pEdict->v;
    if(!tactics(b) || b->bot_has_flag || v.playerclass!=TFC_CLASS_SNIPER || !grounded(b) ||
       b->enemy.ptr || b->nadePrimed || v.movetype==MOVETYPE_FLY || v.waterlevel ||
       b->current_weapon.iId!=TF_WEAPON_SNIPERRIFLE)return false;
    int j=BufferedJobIndex(b,JOB_SNIPE);
    const bool post=scopePost(b);
    bool held=j>=0 && j==b->currentJob && b->job[j].phase==3 && indexOK(b->job[j].waypoint) &&
        (wp(b->job[j].waypoint)-v.origin).Length()<54;
    if(!held && !post)return false;
    Vector target;
    if(!usesDamLayout() && vulpine::profiles::onward()){
        auto& o=orders[b-bots];
        if(held && b->job[j].waypoint==o.sniper && indexOK(o.view)){
            const Vector eye=v.origin+v.view_ofs;
            const Vector mark=laneAim(o.view),line=mark-eye;
            Vector side(-line.y,line.x,0);
            target=mark+side*(.10f*std::sin(b->f_think_time*1.35f+float(b-bots)));
            if(!clear(eye,target))target=mark;
            if(clear(eye,target)){
                BotSetFacing(b,target);b->f_view_change_time=b->f_think_time+.18f;
                return true;
            }
            if(b->f_think_time>=o.survey){o.sniper=o.view=-1;o.survey=0;}
        }
        return false;
    }
    if(!(VulpineAutomatic() && held) && (redLane(b,target) || gunLane(b,target))){
        BotSetFacing(b,target);b->f_view_change_time=b->f_think_time+.18f;return true;
    }
    Vector dir;
    if(post && !usesDamLayout() && !(VulpineAutomatic() && held) && indexOK(vulpine::profiles::map.destination(0)))dir=wp(vulpine::profiles::map.destination(0))-v.origin;
    else if(post && usesDamLayout() && stageIndex()>=0)dir=wp(stageIndex()+3)-v.origin;
    else{
        if(!held)return false;
        Vector home=wp(b->job[j].waypoint);
        int aim=WaypointFindNearestAiming(home);
        if(!indexOK(aim))return false;
        dir=wp(aim)-home;
    }
    if(dir.Length2D()<1)return false;
    float t=b->f_think_time+float(b-bots)*.71f;
    float yaw=std::atan2(dir.y,dir.x)+(VulpineAutomatic()?.31f:b->current_team==1?.14f:1.08f)*std::sin(t*1.22f);
    float slope=std::clamp(dir.z/dir.Length2D(),-.38f,.26f)+.105f*std::sin(t*2.44f)-.04f;
    BotSetFacing(b,v.origin+v.view_ofs+Vector(std::cos(yaw),std::sin(yaw),slope)*900);
    b->f_view_change_time=b->f_think_time+.2f;
    return true;
}
inline void strafe(bot_t* b) {
    const auto& v=b->pEdict->v;
    if(v.playerclass!=TFC_CLASS_SNIPER || !tactics(b) || !grounded(b) || b->bot_has_flag ||
       b->nadePrimed || v.movetype==MOVETYPE_FLY || v.waterlevel>0 ||
       b->current_weapon.iId!=TF_WEAPON_SNIPERRIFLE) return;
    int j=BufferedJobIndex(b,JOB_SNIPE);
    if(j<0 || b->job[j].phase!=3 || !indexOK(b->job[j].waypoint)) return;
    const Vector home=wp(b->job[j].waypoint);
    if((home-v.origin).Length()>56 || (b->enemy.ptr && b->enemy.f_seenDistance<675)) return;
    Vector f;
    UTIL_MakeVectorsPrivate(v.v_angle,f,nullptr,nullptr);
    auto eye=v.origin+v.view_ofs;
    if(b->current_team!=0 && !b->enemy.ptr && !clear(eye,eye+f*690)) return;
    auto right=Vector(f.y,-f.x,0).Normalize();
    const float x=DotProduct(v.origin-home,right);
    const float dx=29.f*std::sin(b->f_think_time*1.20f+float(b-bots))-x;
    const Vector a=v.origin+Vector(0,0,2), goal=a+right*(dx>0?18.f:-18.f);
    if(!hullFree(b->pEdict,a,goal)) return;
    TraceResult tr{};
    g_engfuncs.pfnTraceHull(goal,goal-Vector(0,0,19),1,1,b->pEdict,&tr);
    if(tr.flFraction>=1 || tr.fStartSolid || tr.fAllSolid || tr.vecPlaneNormal.z<.75f) return;
    b->f_move_speed=0;
    b->f_side_speed=std::clamp(dx*4.f,-38.f,38.f);
    b->pEdict->v.button&=~(IN_JUMP|IN_FORWARD);
}
// No changes to server velocity, gravity or movement limits. Send a rising
// edge on a grounded frame, release in the air and steer with player input.
struct Hop {
    edict_t* player=nullptr;
    float spawn=0,last=-1,next=0,launch=0;
    float strafe=0,filteredAt=0,chainUntil=0,yaw=0;
    float turn=0,peak=0,fastMark=0,nextTuck=0,tuckEnd=0;
    int side=1,fastHops=0,sameSide=0;
    float sweep=0,sideTarget=0;
    bool wide=false;
    Vector anchor{0,0,0},course{0,0,0};
    Vector lane{0,0,0},across{0,0,0};
    bool inFlight=false,sawAir=false,tucked=false;
};
inline Hop hops[32]{};
// The stock jump penalty uses the player speed limit. Use the server
// value when it gives us an individual speed, otherwise use the class.
inline float hopPace(const bot_t* b){
    const auto& v=b->pEdict->v;
    if(v.maxspeed>0 && v.maxspeed<b->f_max_speed)return v.maxspeed;
    float pace=b->f_max_speed;
    switch(v.playerclass){
        case TFC_CLASS_SCOUT:return std::min(pace,float(PC_SCOUT_MAXSPEED));
        case TFC_CLASS_DEMOMAN:return std::min(pace,float(PC_DEMOMAN_MAXSPEED));
        case TFC_CLASS_MEDIC:return std::min(pace,float(PC_MEDIC_MAXSPEED));
        case TFC_CLASS_SOLDIER:return std::min(pace,float(PC_SOLDIER_MAXSPEED));
        case TFC_CLASS_HWGUY:return std::min(pace,float(PC_HVYWEAP_MAXSPEED));
        case TFC_CLASS_CIVILIAN:return std::min(pace,float(PC_CIVILIAN_MAXSPEED));
        default:return std::min(pace,300.f);
    }
}
inline bool landingClear(bot_t* b,Vector dir,float dist){
    Vector from=b->pEdict->v.origin;
    Vector across(-dir.y,dir.x,0);
    Vector last=from+Vector(0,0,3);
    float prev=0;
    // Sample support across the running lane and sweep the player's hull
    // over the arc. A slight rise should not look like a wall. A missing
    // floor, low ceiling, steep runout or submerged landing still vetoes it.
    for(float t:{.25f,.5f,.75f,1.f}){
        Vector q=from+dir*(dist*t);
        float center=0;
        // The standing hull already includes 16 units on each side.
        // Probe a little extra around that swept hull, not a second full
        // player width. Follow a grade from the preceding height sample.
        const float margin=usesDamLayout()?18.f:10.f;
        for(float side:{0.f,margin,-margin}){
            Vector at=q+across*side;
            TraceResult tr{};
            const float reference=usesDamLayout()?0.f:prev;
            g_engfuncs.pfnTraceHull(at+Vector(0,0,reference+30),at+Vector(0,0,reference-24),1,1,b->pEdict,&tr);
            if(tr.fStartSolid||tr.fAllSolid||tr.flFraction>=1 || tr.vecPlaneNormal.z<.78f)return false;
            const float height=reference+30.f-54.f*tr.flFraction;
            if(height>44 || height< -44)return false;
            if(!side){
                center=height;
                if(std::fabs(center-prev)>18.5f)return false;
            }else if(std::fabs(height-center)>12.f)return false;
            if(POINT_CONTENTS(at+Vector(0,0,height-30))!=CONTENTS_EMPTY ||
               VulpineHazard(at+Vector(0,0,height-36)))return false;
        }
        Vector step=q+Vector(0,0,3+180*t*(1-t)+t*center);
        if(!hullFree(b->pEdict,last,step))return false;
        prev=center;last=step;
    }
    return true;
}
// Look beyond short waypoint segments, including the one a fast bot just
// passed. Keep an aim point through the whole jump. Do not let an old
// waypoint pull an airborne player backward as navigation changes nodes.
inline bool runningLine(bot_t* b,Vector dir,float reach,Vector& out){
    int at=b->current_wp;auto pos=b->pEdict->v.origin;
    int dest=b->goto_wp;
    if(indexOK(dest) && indexOK(b->branch_waypoint) &&
       b->branch_waypoint!=at && WaypointAvailable(b->branch_waypoint,b->current_team))
        dest=b->branch_waypoint;
    constexpr int slow=W_FL_LADDER|W_FL_JUMP|W_FL_CROUCH|W_FL_PATHCHECK|W_FL_WALK|
                       W_FL_LIFT|W_FL_TFC_JUMP;
    out=pos+dir*reach;
    for(int k=0;k<10;k++){
        const Vector course=at==b->current_wp?walkingAim(b):wp(at);
        Vector to=course-pos;float ahead=DotProduct(to,dir);
        float cross=std::fabs(to.x*dir.y-to.y*dir.x);
        if(waypoints[at].flags&slow || std::fabs(to.z)>std::max(45.f,ahead*(usesDamLayout()?.27f:.34f)) ||
           cross>std::max(73.f,ahead*(usesDamLayout()?.52f:.64f)))return false;
        if(ahead>reach*.86f || !indexOK(dest)){
            if(ahead>60)out=course;
            else if(ahead>=-90 && !indexOK(dest)){
                // Between route targets, copying the last strafe into the
                // next launch makes a straight run drift sideways. Only
                // recenter onto a nearby heading with a clear landing.
                // Ignore the temporary mouse angle left by a strafe.
                const float yaw=b->pEdict->v.ideal_yaw*.01745329252f;
                const Vector heading(std::cos(yaw),std::sin(yaw),0);
                const float drift=(heading-dir).Length()*reach;
                if(drift>1.f && drift<.28f*reach){
                    const Vector correction=(dir+(heading-dir)*std::min(1.f,40.f/drift)).Normalize();
                    if(landingClear(b,correction,reach))out=pos+correction*reach;
                }
            }
            return ahead>=-90;
        }
        if(at==dest)return false;
        int next=WaypointRouteFromTo(at,dest,b->current_team);
        if(!indexOK(next)||next==at||!WaypointAvailable(next,b->current_team) ||
           (VulpineAutomatic() && VulpineCross(at,next)))return false;
        at=next;
    }
    return false;
}
// Keep the same reference axis for the whole arc. Recalculating it from
// the strafing velocity every frame made the bot countersteer its own turn.
inline void hopControls(bot_t* b,const Hop& h){
    auto& v=b->pEdict->v;
    // GoldSrc reads both the movement axes and button bits. Positive
    // side movement means right, while positive yaw turns left.
    b->f_move_speed=0.f;
    b->f_side_speed=-h.strafe;
    v.button&=~(IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT|IN_LEFT|IN_RIGHT);
    if(h.strafe!=0.f)v.button|=h.strafe>0?IN_MOVELEFT:IN_MOVERIGHT;
    v.angles.y=v.v_angle.y=h.yaw;
}
// Steer against the route center, independent of the direction the
// camera happens to face. Ease through each reversal and carry the
// sweep over a landing. Only the strafe key and matching yaw are used.
inline void sweepLane(bot_t* b,Hop& h,float dt,float speed,float pace){
    constexpr float sweepRate=110.f,halfAngle=20.f;
    const auto& pos=b->pEdict->v.origin;
    const Vector cross(-h.course.y,h.course.x,0);
    const float side=DotProduct(pos-h.anchor,cross);
    const float center=std::atan2(h.course.y,h.course.x)*57.2957795f-
        std::clamp(std::atan2(side,.52f*speed)*57.2957795f,-15.f,15.f);
    const float angle=std::remainder(h.yaw-center,360.f);
    const float arc=halfAngle*std::min(1.f,335.f/speed);
    const float rate=std::min(sweepRate,arc*7.f);
    if(angle*h.side>=arc-rate*dt*.33f)h.side=-h.side;
    const float ease=std::clamp((arc-std::fabs(angle))/(arc*.22f),.4f,1.f);
    const float room=std::clamp((1.68f*pace-speed)/(.10f*pace),0.f,1.f);
    const float step=h.side*rate*dt*ease*std::max(.68f,room);
    h.yaw=std::remainder(h.yaw+step,360.f);
    h.strafe=h.side*pace*room;
}
inline void startHop(bot_t* b,Hop& h,Vector dir,float speed,float pace,
                     float now,float duration,bool chained){
    auto& v=b->pEdict->v;
    h.across=Vector(-dir.y,dir.x,0);
    const Vector aim=h.lane-v.origin;
    const float ahead=std::max(duration,DotProduct(aim,dir)/speed);
    h.turn=std::clamp(DotProduct(aim,h.across)/ahead,-.35f*pace,.35f*pace);
    if(!chained)h.yaw=v.v_angle.y;
    const float view=h.yaw*.01745329252f;
    const float error=std::remainder(std::atan2(aim.y,aim.x)-view,6.28318531f)*speed;
    const int prior=chained?h.side:0;
    // Reuse a straight line through closely spaced markers. Start a new
    // centerline when the next bend takes us outside that corridor.
    Vector route=aim;route.z=0;
    const bool reuse=chained && h.wide && DotProduct(route,h.course)>0 &&
        std::fabs((h.lane.x-h.anchor.x)*h.course.y-(h.lane.y-h.anchor.y)*h.course.x)<24;
    if(!reuse){h.anchor=v.origin;h.course=route.Normalize();}
    const Vector cross(-h.course.y,h.course.x,0);
    const auto room=[&](float offset){
        Vector line=h.course*(speed*duration)+cross*offset;
        return landingClear(b,line.Normalize(),line.Length2D());
    };
    h.wide=indexOK(b->goto_wp) && DotProduct(dir,h.course)>.84f &&
           std::fabs(error)<speed*.49f && room(0) && room(60) && room(-60);
    if(!prior)h.side=error>=0?1:-1;
    if(h.wide){
        sweepLane(b,h,chained?std::clamp(now-h.filteredAt,0.f,.1f):0.f,speed,pace);
    }else{
        // A narrow or unverified lane gets the small, single-sided arc.
        const float arc=6.f;
        if(prior && (error*prior<-.42f*arc || (h.sameSide>=2 && error*prior<=.42f*arc)))
            h.side=-prior;
        h.sameSide=prior==h.side?std::min(3,h.sameSide+1):1;
        const float bend=std::clamp(error*h.side-arc,0.f,.30f*pace);
        h.sweep=std::min(1.25f,(arc+.7f*bend)/(speed*duration));
        h.sideTarget=7.f+std::max(0.f,bend-5.f);
        if(!prior || h.side!=prior || std::fabs(h.strafe)>h.sideTarget)h.strafe=float(h.side);
        if(speed>=1.68f*pace)h.strafe=0;
    }
    h.filteredAt=h.launch=now;
    h.chainUntil=0;
    // Compare horizontal speeds across actual landings, including a
    // possible loss at contact. Back off longer after an unhelpful tuck.
    if(chained && h.tucked && std::max(h.peak,speed)<h.fastMark-1.f)h.nextTuck=now+6.f*duration;
    const bool cruising=chained && std::min(h.peak,speed)>=.94f*pace &&
                        std::fabs(h.turn)<.10f*pace;
    h.fastHops=cruising?std::min(h.fastHops+1,2):0;
    h.fastMark=cruising?std::max(speed,h.peak):speed;
    h.peak=speed;
    h.inFlight=true;
    h.sawAir=h.tucked=false;
    v.button|=IN_JUMP;
    hopControls(b,h);
}

inline bool hop(bot_t* b,bool allowed,float gravity,float accel,bool stock=false){
    auto& v=b->pEdict->v;
    auto& h=hops[b-bots];
    float now=b->f_think_time;
    if(h.player!=b->pEdict || h.spawn!=b->last_spawn_time || now<h.last || now>h.last+.36f)h=Hop{};
    h.last=now;h.spawn=b->last_spawn_time;h.player=b->pEdict;
    const float pace=hopPace(b);
    const bool fighting=b->enemy.ptr && !b->bot_has_flag && b->enemy.f_lastSeen+.27f>=now &&
                        (b->enemy.f_seenDistance<700 || v.playerclass==TFC_CLASS_SNIPER);
    if(fighting || requested(b) || (gateRun(b) && (wp(b->job[b->currentJob].waypoint)-v.origin).Length()<615)){
        h.inFlight=false;h.chainUntil=0;return false;
    }
    if((!stock && !tactics(b)) || !allowed || v.health<=0 || !indexOK(b->current_wp) || b->nadePrimed ||
       gravity<400 || gravity>1200 || accel<=0 || pace<100 ||
       v.waterlevel || v.movetype==MOVETYPE_FLY ||
       ((v.flags&FL_DUCKING) && !(h.inFlight && h.tucked && !grounded(b))) ||
       v.button&(IN_JUMP|IN_DUCK|IN_USE|IN_ATTACK|IN_ATTACK2) ||
       b->f_bunnyHopTime>now || b->f_duck_time>=now || b->f_pause_time>now ||
       now<b->last_spawn_time+.45f || buildingHere(b) ||
       waypoints[b->current_wp].flags&(W_FL_CROUCH|W_FL_LADDER|W_FL_WALK|W_FL_TFC_JUMP|W_FL_JUMP|W_FL_LIFT|W_FL_PATHCHECK) ||
       (attacking(b) && indexOK(b->goto_wp) &&
          (waypoints[b->goto_wp].flags&W_FL_TFC_FLAG_GOAL) &&
          (wp(b->goto_wp)-v.origin).Length2D()<165)) {
        h.inFlight=false;h.chainUntil=0;return false;
    }
    Vector vel=v.velocity;vel.z=0;
    float speed=vel.Length();
    const float duration=2.f*std::sqrt(90.f/gravity);
    auto& motion=state[b-bots];
    // An immediate jump after an overspeed landing would invoke the
    // stock speed cut. Coast until the first legal takeoff frame.
    if(grounded(b) && speed>1.7f*pace &&
       (h.inFlight || h.chainUntil>now || (motion.player==b->pEdict && motion.rolledUntil>now))){
        if(!h.inFlight && h.chainUntil<=now)h.yaw=v.v_angle.y;
        h.inFlight=false;h.chainUntil=now+.14f;h.strafe=0;
        hopControls(b,h);return true;
    }
    if(indexOK(motion.land) && motion.rolledUntil>now && motion.rolledUntil<=now+.16f && motion.player==b->pEdict &&
       motion.spawn==b->last_spawn_time && motion.team==b->current_team && grounded(b) &&
       speed>.62f*pace && !(v.oldbuttons&IN_JUMP)){
        motion.rolledUntil=0;
        const Vector d=vel.Normalize();
        float reach=std::clamp(speed*2.f*std::sqrt(90.f/gravity),110.f,435.f);
        Vector line=wp(motion.land)-motion.start;line.z=0;
        if(onRun(b,motion)){
            line=wp(capFor(motion))-v.origin;line.z=0;
            if(line.Length()<reach-40.f)return false;
        }
        if(DotProduct(d,line.Normalize())>.67f &&
           landingClear(b,d,reach)){
            h.lane=v.origin+d*reach;
            startHop(b,h,d,speed,pace,now,duration,false);
            return true;
        }
    }
    if(!grounded(b)){
        if(!h.inFlight || now-h.launch>1.02f || speed<100)return false;
        h.sawAir=true;
        const Vector dir=vel.Normalize();
        Vector to=h.lane-v.origin;to.z=0;
        if(DotProduct(dir,to)<-65){
            h.strafe=0;hopControls(b,h);return true;
        }
        const float phase=std::clamp((now-h.launch)/duration,0.f,1.f);
        h.peak=std::max(h.peak,speed);
        // A short early tuck is an option only after two fast, straight
        // hops and a measurable loss. No routine squat or ground duck.
        const float lost=h.fastMark-speed;
        // Intentional steering near the speed ceiling is not a landing loss.
        if(!h.tucked && h.fastHops>=2 && now>=h.nextTuck && (!h.wide || speed<1.56f*pace) &&
           phase>=.085f && phase<=.21f && v.velocity.z>90 &&
           h.fastMark>=pace && speed>=std::max(.94f*pace,.90f*h.fastMark) &&
           lost>=std::max(4.f,.015f*h.fastMark) && std::fabs(DotProduct(vel,h.across))<.16f*speed){
            h.tucked=true;h.fastHops=0;
            h.tuckEnd=now+.085f;
            h.nextTuck=now+3.1f*duration;
        }
        if(h.tucked && now<h.tuckEnd){
            if(phase<.32f && v.velocity.z>65.f && lost>1.f)v.button|=IN_DUCK;
            else h.tuckEnd=now;
        }

        // Gentle steering on the same side as the held key. Scale down
        // near the stock ceiling. No direct changes to player velocity.
        const float dt=std::clamp(now-h.filteredAt,0.f,.1f);
        h.filteredAt=now;
        if(h.wide){
            sweepLane(b,h,dt,speed,pace);
            hopControls(b,h);
            return true;
        }
        const float room=std::clamp((1.68f*pace-speed)/(.05f*pace),0.f,1.f);
        const float rate=3.4f*pace*dt;
        const float target=h.side*h.sideTarget*room;
        h.strafe+=std::clamp(target-h.strafe,-rate,rate);
        if(!room)h.strafe=0;
        const float step=h.side*h.sweep*room*dt*57.2957795f;
        h.yaw=std::remainder(h.yaw+step,360.f);
        hopControls(b,h);
        return true;
    }
    // A landing can coincide with a pending release. Clear jump for
    // that command and recheck the lane on the next server frame.
    const bool justLanded=(h.inFlight && h.sawAir) || now<h.chainUntil;
    if(h.inFlight && !h.sawAir && now-h.launch<.15f){hopControls(b,h);return true;}
    h.inFlight=false;
    if(justLanded && (v.oldbuttons&IN_JUMP)){
        h.chainUntil=now+.14f;hopControls(b,h);return true;
    }
    h.chainUntil=0;
    if((!justLanded && now<h.next) || (v.oldbuttons&IN_JUMP) ||
       (justLanded?b->f_move_speed<0:b->f_move_speed<.62f*pace) ||
       speed<(justLanded?.55f:.66f)*pace)return false;
    h.next=now+(usesDamLayout()?.045f:.022f);
    float yaw=v.v_angle.y*.01745329252f;
    const Vector dir=vel.Normalize();
    if(DotProduct(dir,Vector(std::cos(yaw),std::sin(yaw),0))<(justLanded?.79f:.91f) ||
       std::fabs(std::remainder(v.v_angle.y-v.ideal_yaw,360.f))>(justLanded?40:26))return false;
    const float distance=std::clamp(speed*(2.f*std::sqrt(90.f/gravity)),108.f,435.f);
    if(attacking(b) && indexOK(b->goto_wp) &&
       (waypoints[b->goto_wp].flags&W_FL_TFC_FLAG_GOAL) &&
       (wp(b->goto_wp)-v.origin).Length2D()<distance-38)return false;
    // The end of a wide sweep can be oblique to a straight route.
    // Check the route against both the course and current heading,
    // then sweep the actual launch direction for physical clearance.
    Vector heading=dir;
    if(justLanded && h.wide && DotProduct(dir,h.course)>.84f)
        heading=(dir+h.course).Normalize();
    if(!runningLine(b,heading,distance,h.lane))return false;
    if(!usesDamLayout()){
        // Keep the steering look-ahead proportional to the flight instead
        // of aiming all the way at a distant next node.
        Vector d=h.lane-v.origin;d.z=0;
        if(d.Length()>distance)h.lane=v.origin+d.Normalize()*distance;
    }
    if(!landingClear(b,dir,distance))return false;
    startHop(b,h,dir,speed,pace,now,duration,justLanded);
    return true;
}
inline void release(bot_t* b,Move& m) {
    if(m.held==1 && m.mode==SpyThrow)throwReleased(b,true);
    if(m.held==3 || m.held==4)FakeClientCommand(b->pEdict,"detstop",nullptr,nullptr);
    if(m.held==2) FakeClientCommand(b->pEdict,"-gren2","101",nullptr);
    if(m.held==1) FakeClientCommand(b->pEdict,"-gren1","102",nullptr);
    m.held=0;
}
inline bool finish(bot_t* b,Move& m,int arrived=-1) {
    release(b,m);
    m.mode=Free;m.cart=nullptr;
    b->branch_waypoint=-1;
    b->f_move_speed=b->f_side_speed=0;
    b->f_current_wp_deadline=b->f_think_time+BOT_WP_DEADLINE;
    if(indexOK(arrived) && (b->pEdict->v.origin-wp(arrived)).Length()<64) b->current_wp=arrived;
    else BotFindCurrentWaypoint(b);
    return false;
}
inline bool go(bot_t* b,int i) {
    if(usesDamLayout() || b->goto_wp!=i)b->branch_waypoint=-1;
    b->goto_wp=i;
    b->f_side_route_time=b->f_think_time+1;
    return indexOK(b->current_wp) && WaypointAvailable(i,b->current_team) && BotNavigateWaypoints(b,false);
}
inline bool mobileClass(int c) {
    return c==TFC_CLASS_SOLDIER || c==TFC_CLASS_MEDIC || c==TFC_CLASS_SCOUT ||
           c==TFC_CLASS_DEMOMAN || c==TFC_CLASS_PYRO || c==TFC_CLASS_SPY;
}
inline bool service(bot_t* b,Move& m) {
    const int legs[]={785,819,m.lane?841:828};
    if(m.step>2 || b->f_think_time>=m.limit) return finish(b,m);
    if((b->enemy.ptr && !b->bot_has_flag) || b->nadePrimed) return false; // keep the route assignment through combat
    int next=legs[m.step];
    if((wp(next)-b->pEdict->v.origin).Length()<54) {
        b->current_wp=next;
        if(++m.step==3) return finish(b,m,next);
        next=legs[m.step];
    }
    if(!go(b,next)) return finish(b,m);
    return true;
}
// Intermediate points are on the actual track or the clear side of crates.
// End points are within walking distance of the ordinary waypoint graph.
struct Track {
    const char* door;
    const char* cart;
    float openZ;
    int start,end,station,terminal,last;
    Vector lever;
    Vector p[19];
};
inline const Track tracks[2]={
    {"area1_extraroute","intake_cart",-1800,68,76,4,11,16,{-3720,-1145,-1910},
    {{-2520,-1344,-1944},{-2992,-1380,-1944},{-3472,-1380,-1944},{-3668,-1380,-1944},
     {-3668,-1172,-1970},{-3490,-800,-1964},{-3490,-514,-1900},{-3668,-220,-1906},
     {-3668,-108,-1906},{-3490,186,-1900},{-3490,472,-1964},{-3668,844,-1970},
     {-3668,1064,-1944},{-3472,1064,-1944},{-3040,1064,-1944},{-2960,742,-1944},{-2576,768,-1944}}},
    {"area2_extraroute","hall_cart",-1690,308,280,1,11,16,{2771,3088,-1772},
    {{2490,3036,-1816},{2744,3036,-1842},{3572,3036,-1842},{3668,2940,-1842},
     {3668,2724,-1842},{3490,2352,-1836},{3490,2066,-1772},{3668,1772,-1778},
     {3668,788,-1778},{3490,494,-1772},{3490,208,-1836},{3668,-164,-1842},
     {3668,-384,-1816},{3440,-384,-1816},{3100,-384,-1816},{2792,-380,-1816},{2688,-128,-1816}}}
};
inline edict_t* findNamed(const char* cls,const char* name) {
    edict_t* e=nullptr;
    while((e=FIND_ENTITY_BY_CLASSNAME(e,cls)) && !FNullEnt(e))
        if(!e->free && e->v.targetname && !std::strcmp(STRING(e->v.targetname),name)) return e;
    return nullptr;
}
inline bool openGate(const Track& r) {
    auto* e=findNamed("func_door",r.door);
    return e && e->v.absmin.z>r.openZ;
}
#include "vulpine_push.h"
inline bool validCart(edict_t* e,const Track& r) {
    return e && !e->free && e->v.targetname && !std::strcmp(STRING(e->v.targetname),r.cart)
        && !std::strcmp(STRING(e->v.classname),"func_train");
}
inline int nearestTrack(const Track& r,Vector pos) {
    float d=1e6f;int pick=r.station;
    for(int i=r.station;i<r.terminal;++i) {
        Vector leg=r.p[i+1]-r.p[i], diff=pos-r.p[i];
        float u=std::clamp(DotProduct(diff,leg)/DotProduct(leg,leg),0.f,1.f);
        float err=(diff-leg*u).Length();
        if(err<d){d=err;pick=i+1;}
    }
    return pick;
}
inline bool ride(bot_t* b,Move& m) {
    const auto& r=tracks[m.stage];
    auto& v=b->pEdict->v;
    const float t=b->f_think_time;
    if(t>=m.limit || m.step>r.last) return finish(b,m,r.end);
    if(m.mode==Approach) {
        if((b->enemy.ptr && !b->bot_has_flag) || b->nadePrimed) return false;
        if((v.origin-wp(r.start)).Length()>44) {
            if(!go(b,r.start)) return finish(b,m);
            return true;
        }
        if(!openGate(r)) return finish(b,m);
        m.mode=Boarding;m.step=0;m.lastProgress=t;
    }
    b->f_pause_time=0;
    b->f_duck_time=0;
    b->f_move_speed=b->f_side_speed=0;
    b->f_current_wp_deadline=t+BOT_WP_DEADLINE;
    v.button&=~(IN_JUMP|IN_DUCK|IN_USE);
    const bool cart=validCart(m.cart,r);
    bool on=cart && v.groundentity==m.cart;
    const Vector c=cart?center(m.cart):Vector(0,0,0);
    if(m.mode==Riding) {
        if((c-r.p[r.terminal]).Length2D()<32) {
            m.mode=Leaving; m.step=r.terminal+1;m.lastProgress=t;
        } else if(!cart || (!on && (v.origin-c).Length2D()>65) || t>m.boarded+16) {
            m.mode=Walking;m.step=nearestTrack(r,v.origin);m.lastProgress=t;
        } else {
            if((c-r.p[r.station]).Length2D()>36) m.crossed=true;
            if(!m.crossed && t>m.boarded+2.6f) {
                m.mode=Walking;m.step=r.station+1;m.lastProgress=t;
            } else {
                if((c-v.origin).Length2D()>12) steer(b,c,65,false);
                BotSetFacing(b,r.p[nearestTrack(r,c)]+Vector(0,0,60));
                return true;
            }
        }
    }
    Vector goal=r.p[m.step];
    goal.z=v.origin.z;
    float d=(v.origin-goal).Length2D();
    if(m.mode==Boarding && m.step==r.station) {
        if(d<m.best-5) {m.best=d;m.lastProgress=t;}
        if(!cart || (c-r.p[r.station]).Length2D()>20 || (m.boarded>0 && t>m.boarded+2.0f) ||
           t>m.lastProgress+3.6f) {
            if(on && cart && (c-r.p[r.station]).Length2D()>20) {
                m.mode=Riding;m.crossed=true;m.boarded=t;return true;
            }
            m.mode=Walking;
        } else if(on && d<15) {
            if(!m.boarded) m.boarded=t;
            BotSetFacing(b,r.lever);
            Vector f;
            UTIL_MakeVectorsPrivate(v.v_angle,f,nullptr,nullptr);
            const Vector aim=r.lever-(v.origin+v.view_ofs);
            if(t>=m.nextUse && m.useCount<2 && t>=m.boarded+.14f &&
               DotProduct(aim.Normalize(),f)>.96f) {
                v.button|=IN_USE;m.useCount++;m.nextUse=t+.85f;
            }
            if(m.cart->v.velocity.Length()>10 || (c-r.p[r.station]).Length2D()>7) m.mode=Riding;
            return true;
        } else if(d<13 && !on && t-m.lastProgress>1.7f) m.mode=Walking;
        else {steer(b,goal,std::clamp(d*4,36.f,180.f));return true;}
    }
    if(d<32) {
        if(++m.step>r.last) return finish(b,m,r.end);
        m.lastProgress=t;m.best=1e6f;
        return true;
    }
    if(d<m.best-8){m.best=d;m.lastProgress=t;}
    if(t>m.lastProgress+3.5f) return finish(b,m);
    steer(b,goal,std::min(315.f,b->f_max_speed));
    return true;
}
inline void branch(bot_t* b,Move& m) {
    auto& v=b->pEdict->v;
    const float t=b->f_think_time;
    if(m.team!=0 || m.chosen || spyFinish(b) || !mobileClass(v.playerclass) || !grounded(b) ||
       b->enemy.ptr || b->nadePrimed || t<m.gateCheck || !indexOK(b->current_wp)) return;
    m.gateCheck=t+.33f;
    const Vector p=v.origin;
    if(m.stage==2) {
        if((p-wp(475)).Length()>325 || p.y>-1900 || !route(b->current_wp,785,0)) return;
        m.chosen=true;
        if(random_long(0,2)!=0) return;
        m.mode=Tunnel; m.step=0;m.limit=t+49; m.lane=random_long(0,1);
        return;
    }
    if(m.stage==0) {
        if(p.x>-250 || p.x<-2510 || p.y<-1810 || p.y>-1020 || std::fabs(p.z+1944)>82) return;
    } else if(p.x<320 || p.x>1780 || p.y<2180 || std::fabs(p.z+1816)>88) return;
    const auto& r=tracks[m.stage];
    if(!openGate(r) || !route(b->current_wp,r.start,0)) return;
    m.chosen=true;
    for(auto& other:state) if(&m!=&other && other.stage==m.stage && takingRoute(other.mode) &&
        t>=other.last && t-other.last<.4f && other.mode!=Leaving) return;
    if(random_long(0,99)>=(b->bot_has_flag?42:78)) return;
    m.cart=findNamed("func_train",r.cart);
    m.mode=Approach; m.limit=t+45;m.step=0;
}
// Only take shortcuts connecting known lanes. The curved clearance test is
// deliberately a veto, not a claim that the server will grant an exact impulse.
inline bool arcClear(bot_t* b,Vector a,Vector z,float peak,Vector bow=Vector(0,0,0)) {
    const float h=z.z-a.z;
    if(h>=peak) return false;
    a.z+=3;z.z+=3;
    const float scale=2*peak-h+2*std::sqrt(peak*(peak-h));
    Vector prev=a;
    const int steps=(z-a).Length2D()>1350?40:24;
    for(int i=1;i<=steps;i++){
        float u=float(i)/steps;
        Vector next=a+(z-a)*u+(Vector(0,0,scale)+bow*4)*(u*(1-u));
        if(rotorSpan(b,prev,next) || !hullFree(b->pEdict,prev,next)) return false;
        prev=next;
    }
    return true;
}
#include "vulpine_bend.h"
inline bool durable(const bot_t* b,Boost type) {
    auto& v=b->pEdict->v;
    if(type==HandConc) return b->bot_has_flag?v.health>0:v.health>=36;
    if(type==Combo)return b->bot_has_flag && (b->current_team==0 ||
        (vulpine::profiles::active(b) && vulpine::profiles::map.kind==vulpine::profiles::Assault && vulpine::profiles::map.attacker==b->current_team)) &&
        v.playerclass==TFC_CLASS_SOLDIER && v.health>=96 && v.armorvalue>=175;
    if(attacking(b)){
        // Require both reserves and a combined margin. A runner with
        // full health can spend a little more of the armour margin.
        if(type==HandFrag)return v.health>=78 && v.armorvalue>=60 && v.health+v.armorvalue>=150;
        if(type==Rocket)return v.health>=70 && v.armorvalue>=58 && v.health+v.armorvalue>=140;
    }
    if(type==HandFrag) return v.health>=80 && v.armorvalue>=90;
    return v.health>=(b->current_team?84:72) && v.armorvalue>=(b->current_team?115:85);
}
inline bool cleanLaunch(bot_t* b,Vector q,float radius) {
    for(int i=1;i<=gpGlobals->maxClients;++i){
        auto* e=INDEXENT(i);
        if(!e || e==b->pEdict || e->free || e->v.health<=0 || e->v.deadflag!=DEAD_NO) continue;
        const int team=e->v.team-1,ours=b->current_team;
        const bool allied=team>=0 && team<MAX_TEAMS && ours>=0 && ours<MAX_TEAMS &&
                          (team_allies[ours]&(1<<team));
        if((e->v.team==b->pEdict->v.team || team==ours || allied) &&
           (q-e->v.origin).Length()<radius)return false;
    }
    return true;
}
constexpr float finalRocketRange=810.f;
inline bool blueAssault(const Move& m){
    return (m.team==0 && usesDamLayout()) || (vulpine::profiles::available() &&
        vulpine::profiles::map.kind==vulpine::profiles::Assault && vulpine::profiles::map.attacker==m.team);
}
// A Heavy can use a frag for speed down a clear lane. Measure both
// floors with a standing hull, since waypoint heights can differ by a step.
inline bool heavyLane(bot_t* b,Vector start,Vector end){
    Vector d=end-start,vel=b->pEdict->v.velocity;
    d.z=vel.z=0;
    if(d.Length2D()<145 || d.Length2D()>406 || vel.Length2D()<runningSpeed(b)*.78f ||
       DotProduct(vel.Normalize(),d.Normalize())<.985f || !dryStep(b,start) || !dryStep(b,end))return false;
    auto floorZ=[&](Vector p){
        TraceResult tr{};
        g_engfuncs.pfnTraceHull(p+Vector(0,0,4),p-Vector(0,0,16),1,1,b->pEdict,&tr);
        return p.z+4-20*tr.flFraction;
    };
    const float rise=floorZ(end)-floorZ(start);
    return rise<=.125f && rise>=-78 && hullFree(b->pEdict,start+Vector(0,0,5),end+Vector(0,0,5));
}
// A flag runner can air-strafe around a corner if both legs are
// visible, the starting tangent is wide enough and the *curved* hull
// (with inside clearance) passed cornerPath. Never blind-jump a wall.
inline bool scoringRunway(bot_t* b,Vector start,Vector land,Vector bow){
    if(!b->bot_has_flag)return clearRunway(b,start,land);
    if(bow.Length2D()<1 && clearRunway(b,start,land))return true;
    Vector tangent=land-start+bow*4;tangent.z=0;
    const Vector step(0,0,12),eye(0,0,28),mid=(start+land)*.5f+bow+eye;
    if(!sweepJump(b,start+step,start+step+tangent.Normalize()*96.f))return false;
    if(bow.Length2D()<1)return clear(start+eye,land+eye);
    return clear(start+eye,mid) && clear(mid,land+eye);
}
inline bool take(bot_t* b,Move& m,int from,int land,Boost boost,float peak=315,bool here=false,bool low=false,const Vector* strip=nullptr) {
    auto& v=b->pEdict->v;
    if(!b->current_team && (!indexOK(land) || land!=capFor(m) ||
        !(waypoints[land].flags&W_FL_TFC_FLAG_GOAL)))return false;
    if((boost==Rocket || boost==Combo) && !rocketAllowed(b,land))return false;
    if(!durable(b,boost) || !WaypointAvailable(land,m.team) || !WaypointAvailable(from,m.team)) return false;
    const bool nade=boost!=Rocket;
    // No rollout frags. A carrier without a loaded rocket can still
    // make a timed frag jump to the scoring pad.
    if((!m.team || blueAssault(m)) && v.playerclass==TFC_CLASS_SOLDIER && nade){
        const bool loaded=b->current_weapon.iId==TF_WEAPON_RPG && b->current_weapon.iClip>0;
        if(!onRun(b,m) || land!=capFor(m) || boost!=(loaded?Combo:HandFrag))return false;
    }
    if(nade && (!bot_use_grenades || b->grenades[boost==HandConc?SecondaryGrenade:PrimaryGrenade]<1)) return false;
    if((boost==Rocket || boost==Combo) && b->current_weapon.iId!=TF_WEAPON_RPG && !(v.weapons&(1<<TF_WEAPON_RPG))) return false;
    const Vector start=here?standing(v):strip?*strip:wp(from);
    if(strip && (!indexOK(from) || !dryStep(b,start)))return false;
    if(boostBlocked(b,standing(v)) || boostBlocked(b,start) || !jumpHeadroom(b,start))return false;
    if(heavyClass(b)){
        if(boost!=HandFrag || !heavyLane(b,start,wp(land)) ||
           (!here && (start-v.origin).Length2D()>100 && !hullFree(b->pEdict,
            standing(v)+Vector(0,0,4),start+Vector(0,0,4))))return false;
        peak=82;
    }
    if(blueAssault(m) && v.playerclass==TFC_CLASS_SOLDIER){
        const int cap=capFor(m);
        bool pit=usesDamLayout() && m.stage==2 && v.origin.z< -290 &&
            ((from==828 && land==856) || (from==841 && land==859));
        if(!pit && (!indexOK(cap) || (wp(cap)-start).Length2D()>finalRocketRange ||
            (b->bot_has_flag && land!=cap)))return false;
    }
    if(boost==Combo)peak=std::max(peak,290.f);
    Vector bow(0,0,0);
    if((boost==Rocket && b->current_weapon.iId==TF_WEAPON_RPG && b->current_weapon.iClip<1) ||
       ((here || !b->bot_has_flag || !nade) &&
           !cleanLaunch(b,start,b->bot_has_flag ? (boost==HandConc?64.f:nade?112.f:90.f) : (nade?165.f:110.f))) ||
           !flightPath(b,start,wp(land),peak,bow) ||
           (!b->current_team && (!scoringRunway(b,start,wp(land),bow) ||
               (!b->bot_has_flag && bow.Length2D()>0))) || !landingOpen(b,start,wp(land),peak))return false;
    m.shortOf=Vector(0,0,0);
    m.bow=bow;
    m.start=start;m.peak=peak;m.direct=here;m.rollout=low;m.stride=false;
    m.carrying=onRun(b,m) && land==capFor(m);
    m.secondPress=false;m.rockets=0;
    m.mode=RunUp; m.from=from;m.land=land;m.boost=boost;
    m.readyAt=0;m.rolledUntil=0;m.shot=false;m.leftGround=false;m.jump=0;m.prime=b->f_think_time;
    m.limit=m.prime+(nade?6.7f:3.8f);
    m.cooldown=m.prime+(forwardRole(b)?(nade?5.3f:3.1f):(nade?7.5f:4.4f));
    if(nade) {
        m.held=boost==HandConc?2:1;
        FakeClientCommand(b->pEdict,m.held==2?"+gren2":"+gren1",m.held==2?"101":"102",nullptr);
    }
    return true;
}
inline bool nearNode(const Vector& p,int wpId,float radius) {
    return (p-wp(wpId)).Length2D()<radius && std::fabs(p.z-wp(wpId).z)<62;
}
// Pick a clearing arc for the actual height difference. Lower options
// matter under the Turbines overhangs. Retest from the live launch point
// before committing to the jump, since a moving carrier may be off node.
inline float capArc(bot_t* b,Vector start,Vector end,Boost type=Rocket,Vector* selected=nullptr){
    const Vector d=end-start;
    const float run=d.Length2D();
    if(run<125 || run>902 || d.z>315 || d.z< -165)return -1;
    if(selected)*selected=Vector(0,0,0);
    if(heavyClass(b))return type==HandFrag && heavyLane(b,start,end) && arcClear(b,start,end,82.f)?82.f:-1.f;
    constexpr float peaks[]={155.f,112.f,198.f,245.f,290.f,337.f,396.f,86.f,134.f,174.f,220.f};
    for(float peak:peaks){
        if(peak<d.z+22.f || (type==Combo && peak<290.f))continue;
        float sec=std::sqrt(peak/400.f)+std::sqrt((peak-d.z)/400.f);
        if(run<=sec*505.f && arcClear(b,start,end,peak))return peak;
    }
    for(float peak:peaks){
        if(peak<d.z+22.f || (type==Combo && peak<290.f))continue;
        Vector bow;
        if(cornerPath(b,start,end,peak,bow)){
            if(selected)*selected=bow;
            return peak;
        }
    }
    return -1;
}
inline bool routeLaunch(bot_t*,Move&,int);
// A carrier evaluates the actual spot underfoot, even with an enemy in
// view. Estimate a feasible hull arc to the live cap and reject walls,
// overhangs, unreasonably fast trajectories or a crowded blast zone.
inline bool behindCover(const bot_t*,Vector);
inline bool directCap(bot_t* b, Move& m) {
    const auto& v=b->pEdict->v;
    if(!onRun(b,m) ||
       v.playerclass==TFC_CLASS_CIVILIAN)return false;
    int cap=capFor(m);
    const bool soldier=v.playerclass==TFC_CLASS_SOLDIER;
    const bool scout=v.playerclass==TFC_CLASS_SCOUT;
    const bool conc=(scout || v.playerclass==TFC_CLASS_MEDIC) && b->grenades[SecondaryGrenade]>0;
    // A Spy with the flag uses the primary handheld and is free to
    // leave the sentry ambush job. No caltrops as a Scout fallback.
    const bool combo=soldier && (!m.team || blueAssault(m)) &&
        b->current_weapon.iId==TF_WEAPON_RPG && b->current_weapon.iClip>0;
    const Boost hand=combo?Combo:conc?HandConc:HandFrag;
    const bool timed=bot_use_grenades && durable(b,hand) &&
        (conc || (!scout && b->grenades[PrimaryGrenade]>0));
    const bool rocket=soldier && durable(b,Rocket) &&
        (b->current_weapon.iId==TF_WEAPON_RPG?b->current_weapon.iClip>0:(v.weapons&(1<<TF_WEAPON_RPG))!=0);
    if(!timed && !rocket)return false;
    auto attempt=[&](int id,Boost type,bool here,const Vector* strip=nullptr){
        const Vector start=here?standing(v):strip?*strip:wp(id);
        // Prime in cover or beyond the gun's reach. A running jump can
        // cross into view at takeoff, unlike waiting there for a fuse.
        if(type!=Rocket && capGun(b,cap) && !behindCover(b,standing(v)))return false;
        const Vector delta=wp(cap)-start;
        if(delta.Length2D()<(delta.z>40?130:170))return false;
        float peak=capArc(b,start,wp(cap),type);
        if(peak<0 || !take(b,m,id,cap,type,peak,here,false,strip))return false;
        b->goto_wp=cap;b->branch_waypoint=-1;b->flag_toss_target_index=0;
        return true;
    };
    // A full-strength Soldier can combine on a long or uphill gap where
    // a single rocket often falls short. Keep quick, low launches cheap.
    const auto gap=wp(cap)-standing(v);
    if(combo && timed && rocket && gap.z>=-8 && gap.Length2D()>=(gap.z>=96?675.f:745.f) &&
       gap.Length2D()<=finalRocketRange && b->f_think_time-b->last_spawn_time>2 &&
       attempt(cap,Combo,true))return true;
    if(rocket && attempt(cap,Rocket,true))return true;
    if(!timed)return false;
    if(!combo && attempt(cap,hand,true))return true;
    // Only plan a distant combo with room for a timed run-up.
    if(combo){
        const int home=m.goal<0?m.stage:vulpine::profiles::map.home[m.team];
        float distance=(v.origin-wp(cap)).Length2D();
        if((m.goal<0 && m.stage==2 && v.origin.z< -290.f) || !rocket || distance<finalRocketRange || distance>finalRocketRange+runningSpeed(b)*3.48f || !indexOK(home) ||
           (v.origin-wp(home)).Length2D()<475.f || b->f_think_time-b->last_spawn_time<2.f)return false;
    }
    const float speed=std::clamp(v.maxspeed>100?std::min(v.maxspeed,b->f_max_speed):b->f_max_speed,160.f,415.f);
    float distance=(v.origin-wp(cap)).Length2D();
    if((rocket && !combo) || distance<320 || !indexOK(b->current_wp))return false;
    int at=b->current_wp;
    // Preserve a real split ahead of us, ignore stale branch markers
    // already left behind. Prime on either approach to the launch strip.
    int via=b->branch_waypoint;
    if(!m.routePicked || !indexOK(via) || !WaypointAvailable(via,m.team) ||
       WaypointDistanceFromTo(via,cap,m.team)>=WaypointDistanceFromTo(at,cap,m.team))via=-1;
    float run=(v.origin-wp(at)).Length();
    for(int n=0;n<20 && run<speed*3.48f && at!=cap;n++){
        if(at==via)via=-1;
        int next=WaypointRouteFromTo(at,via>=0?via:cap,m.team);
        if(!indexOK(next)||next==at||!WaypointAvailable(next,m.team)||VulpineCross(at,next)||
           (waypoints[next].flags&(W_FL_LADDER|W_FL_CROUCH|W_FL_LIFT|W_FL_PATHCHECK|W_FL_JUMP)))break;
        const Vector leg=wp(next)-wp(at);
        const float span=leg.Length();
        run+=span;
        if((via<0 || next==via) && run<=speed*3.48f && run>=speed*.82f &&
           floorAt(b,wp(next)) && attempt(next,hand,false))return true;
        // A useful takeoff can lie between two authored nodes. Stay on
        // the selected leg and use its far end for navigation until the
        // last strides. The actual launch position is rechecked at the fuse.
        if(via<0 && span>=90 && span<390 && std::fabs(leg.z)<32 &&
           !(waypoints[at].flags&(W_FL_LADDER|W_FL_LIFT|W_FL_CROUCH|W_FL_WALK|W_FL_PATHCHECK)) &&
           !(waypoints[next].flags&W_FL_WALK)){
            const float back=std::min(84.f,span*.5f);
            const Vector strip=wp(next)-leg*(back/span);
            Vector ahead=wp(cap)-strip;ahead.z=0;
            if(run-back>=speed*.82f && run-back<=speed*3.4f && ahead.Length2D()<=902 &&
               ahead.Length2D()>=245 && DotProduct(leg.Normalize(),ahead.Normalize())>.47f &&
               dryStep(b,strip) && dryStep(b,strip-leg.Normalize()*25) &&
               dryStep(b,strip+leg.Normalize()*25) &&
               sweepJump(b,wp(at)+Vector(0,0,5),wp(next)+Vector(0,0,5)) &&
               attempt(next,hand,false,&strip))return true;
        }
        at=next;
    }
    // On a long carry, spend only a spare handheld on an intermediate
    // straight or curved leg. Keep the last grenade for the scoring run.
    if(!soldier && distance>920 && b->f_think_time>=m.cooldown &&
       b->grenades[conc?SecondaryGrenade:PrimaryGrenade]>=2){
        int leg=m.routePicked && vulpine::profiles::usable(b->branch_waypoint,m.team)?b->branch_waypoint:cap;
        if(routeLaunch(b,m,leg))return true;
        m.cooldown=b->f_think_time+.15f;
    }
    return false;
}
// Search the actual route for a run-up and a landing, even if nobody
// authored a jump tag. Handhelds are primed while moving toward the
// launch point. A long fuse should never require waiting at the start.
inline bool routeLaunch(bot_t* b,Move& m,int goal){
    const auto& v=b->pEdict->v;
    const int start=b->current_wp,team=m.team,cls=v.playerclass;
    const bool rocket=cls==TFC_CLASS_SOLDIER;
    const bool conc=cls==TFC_CLASS_SCOUT || cls==TFC_CLASS_MEDIC;
    const bool offense=forwardRole(b) || onRun(b,m);
    const bool extra=offense && (cls==TFC_CLASS_SPY || cls==TFC_CLASS_PYRO || heavyClass(b)) &&
        b->grenades[PrimaryGrenade]>=2;
    if((!rocket && !conc && cls!=TFC_CLASS_DEMOMAN && !extra) ||
       (b->bot_has_flag && (rocket || !onRun(b,m) || b->grenades[conc?SecondaryGrenade:PrimaryGrenade]<2)) ||
       !vulpine::profiles::usable(start,team) || !vulpine::profiles::usable(goal,team) || start==goal ||
       !grounded(b) || v.waterlevel || v.movetype==MOVETYPE_FLY ||
       (v.flags&FL_DUCKING) || b->nadePrimed || botdontshoot ||
       (b->enemy.ptr && b->enemy.f_lastSeen+.35f>=b->f_think_time && b->enemy.f_seenDistance<520))return false;
    const Boost type=rocket?Rocket:conc?HandConc:HandFrag;
    if(!durable(b,type) || b->sentryThrow.gun || b->tossNade || (heavyClass(b) && (b->enemy.ptr || cannonHeld(b))) ||
       (!rocket && (!bot_use_grenades ||
       b->grenades[conc?SecondaryGrenade:PrimaryGrenade]<1)))return false;
    const Vector pos=standing(v);
    if(rocket && blueAssault(m) && (!indexOK(capFor(m)) ||
       (wp(capFor(m))-pos).Length2D()>finalRocketRange))return false;
    Vector velocity=v.velocity;velocity.z=0;
    const float speed=runningSpeed(b);
    if(speed<100 || velocity.Length()<.43f*speed || !dryStep(b,pos))return false;
    constexpr int stop=W_FL_LADDER|W_FL_LIFT|W_FL_CROUCH|W_FL_WALK|W_FL_PATHCHECK|
                       W_FL_JUMP|W_FL_TFC_DETPACK_CLEAR|W_FL_TFC_DETPACK_SEAL;
    if(waypoints[start].flags&stop)return false;
    // A marked crossing or a scripted door keeps control of its own leg.
    int nodes[28]={start},count=1;
    float run[28]={(pos-wp(start)).Length2D()};
    while(count<28 && nodes[count-1]!=goal && run[count-1]<(rocket?1060.f:3.3f*speed+1050)){
        const int prev=nodes[count-1],next=WaypointRouteFromTo(prev,goal,team);
        if(next==prev || !vulpine::profiles::usable(next,team) || (waypoints[next].flags&stop) ||
           VulpineCross(prev,next) || (waypoints[next].flags&W_FL_TFC_FLAG))break;
        nodes[count]=next;
        run[count]=run[count-1]+(wp(next)-wp(prev)).Length();
        ++count;
    }
    int tries=0;
    for(int i=rocket?0:count-2;i>=0;--i){
        const bool stride=offense && !rocket && !i;
        if(!rocket && !stride && (run[i]<(offense?.86f:1.85f)*speed ||
           run[i]>(offense?3.44f:3.22f)*speed || !normal(nodes[i])))continue;
        const Vector src=rocket || stride?pos:wp(nodes[i]);
        if(!dryStep(b,src))continue;
        for(int j=count-1;j>i;--j){
            const int land=nodes[j];
            const bool tagged=waypoints[land].flags&W_FL_TFC_JUMP;
            if(!normal(land) && !tagged && !(land==goal && (waypoints[land].flags&W_FL_TFC_FLAG_GOAL)))continue;
            const Vector dest=wp(land),delta=dest-src;
            const float dist=delta.Length2D();
            if(dist<(offense?(rocket?180.f:stride?(heavyClass(b)?315.f:386.f):218.f):(rocket?235.f:310.f)) ||
               dist>(offense?864.f:785.f) || delta.z< -85 || delta.z>218)continue;
            const Vector dir=Vector(delta.x,delta.y,0).Normalize();
            if((rocket || stride) && DotProduct(dir,velocity.Normalize())<(stride?.88f:.81f))continue;
            if(!rocket && !stride && DotProduct(dir,(src-(i?wp(nodes[i-1]):pos)).Normalize())<(offense?.5f:.68f))continue;
            if(heavyClass(b) && !heavyLane(b,src,dest))continue;
            if(++tries>(offense?14:8))return false;
            const Vector side(-dir.y*25,dir.x*25,0);
            if(!dryStep(b,dest) || !dryStep(b,dest+side) || !dryStep(b,dest-side) ||
               !dryStep(b,dest+dir*34) || !dryStep(b,dest-dir*26))continue;
            float peak=capArc(b,src,dest,type);
            if(peak<0 || (rocket && !tagged && delta.z<50 && peak>(offense?290:198)))continue;
            if(rocket && delta.z<42 && dist<510 && arcClear(b,src,dest,112))peak=112;
            if(take(b,m,nodes[i],land,type,peak,rocket || stride,rocket && peak<=158)){
                m.stride=stride;return true;
            }
        }
    }
    return false;
}
struct Leg {int stage,from,to;float peak;};
constexpr Leg exits[]={{0,134,142,90},{0,136,157,110},
    {1,377,391,100},{1,379,400,245},
    {2,642,573,85},{2,644,522,110},{2,682,694,85},{2,684,690,90}};
constexpr Leg attacks[]={{0,76,60,315},{0,86,87,315},{0,109,113,315},{0,113,862,315},
    {1,241,268,315},{1,268,272,315},{1,245,246,315},
    {2,501,504,315},{2,504,509,315},{2,513,479,315},
    // Additional measured arcs on the ground routes, on both sides of Intake and Turbines.
    {0,66,57,265},{0,70,58,265},{0,72,75,265},{0,79,82,265},{0,61,142,265},
    {0,96,86,265},{0,103,88,265},{0,105,108,220},{0,110,113,265},{0,114,119,265},
    {1,237,251,265},{1,250,254,265},{1,255,258,265},{1,14,259,265},{1,261,265,265},
    {1,302,305,265},{1,304,307,265},{1,293,309,265},{1,294,316,265},{1,295,270,265},
    {1,280,244,220},{1,244,287,265},
    {2,480,483,265},{2,482,485,265},{2,475,499,160},{2,500,476,265},
    {2,476,505,265},{2,505,513,265},{2,507,478,265},{2,510,514,265}};

inline void planJump(bot_t* b,Move& m) {
    const auto& v=b->pEdict->v;
    const Vector p=v.origin;
    const auto cls=v.playerclass;
    const bool soldier=cls==TFC_CLASS_SOLDIER;
    const bool conc=cls==TFC_CLASS_SCOUT || cls==TFC_CLASS_MEDIC;
    const bool priority=!m.team && b->bot_has_flag;
    float now=b->f_think_time;
    if((!priority && !soldier && !conc && cls!=TFC_CLASS_DEMOMAN) || botdontshoot || v.waterlevel ||
       !grounded(b) || b->nadePrimed || v.movetype==MOVETYPE_FLY ||
       now-b->last_spawn_time<.24f || BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0 ||
       BufferedJobIndex(b,JOB_BIN_GRENADE)>=0) return;
    if(priority && now>=m.retryCap){
        if(directCap(b,m))return;
        m.retryCap=now+.04f;
    }
    if(now<m.cooldown)return;
    m.cooldown=now+.046f;
    if(!indexOK(b->current_wp))return;
    if(m.team==1) {
        if(!soldier || now-b->last_spawn_time>21)return;
        for(auto lane:exits)if(m.stage==lane.stage && nearNode(p,lane.from,188) &&
            (wp(lane.to)-p).Length2D()>215 &&
            take(b,m,lane.from,lane.to,Rocket,lane.peak,true,true))return;
        if(m.stage==0 && nearNode(p,849,82))take(b,m,849,853,Rocket,245);
        if(m.stage==2 && nearNode(p,525,90))take(b,m,525,856,Rocket);
        if(m.stage==2 && nearNode(p,697,90))take(b,m,697,859,Rocket);
        return;
    }
    if(m.stage==2 && p.z<-290 && soldier) {
        if(nearNode(p,828,100))take(b,m,828,856,Rocket);
        else if(nearNode(p,841,100))take(b,m,841,859,Rocket);
        return;
    }
    // Wait for the direct cap arc when a carrier is on the final approach.
    // Don't spend the final rocket on an intermediate hop or carry
    // its airborne state across the only good launch point.
    if(priority && ((wp(m.stage+3)-p).Length2D()<1880 ||
        (soldier && b->current_weapon.iId==TF_WEAPON_RPG && b->current_weapon.iClip<2)))return;
    if(b->enemy.ptr && b->enemy.f_seenDistance<260 && !b->bot_has_flag)return;
    if(!soldier && !b->bot_has_flag && bot_use_grenades &&
       b->grenades[conc?SecondaryGrenade:PrimaryGrenade]>0 && (m.stage!=2 || p.z>-235)) {
        float top=v.maxspeed>155 ? std::min(v.maxspeed,b->f_max_speed):b->f_max_speed;
        float expected=std::clamp(top,210.f,410.f)*3.47f;
        int here=WaypointDistanceFromTo(b->current_wp,m.stage+3,0);
        for(auto leg:attacks) {
            if(leg.stage!=m.stage || (wp(leg.from)-p).Length()>1660 || !route(b->current_wp,leg.from,0))continue;
            int path=WaypointDistanceFromTo(b->current_wp,leg.from,0);
            int after=WaypointDistanceFromTo(leg.from,m.stage+3,0);
            if(path<std::max(310.f,expected*.46f) || path>expected+55 || here<=after ||
               path+after>here+190 || WaypointDistanceFromTo(leg.to,m.stage+3,0)>=after)continue;
            Boost choice=conc?HandConc:HandFrag;
            if(take(b,m,leg.from,leg.to,choice,leg.peak))return;
        }
    }
    if(!soldier || (wp(m.stage+3)-p).Length2D()>finalRocketRange)return;
    for(auto leg:attacks)
        if(m.stage==leg.stage && nearNode(p,leg.from,136) &&
            WaypointDistanceFromTo(leg.to,m.stage+3,0)<WaypointDistanceFromTo(b->current_wp,m.stage+3,0) &&
            take(b,m,leg.from,leg.to,Rocket,leg.peak,true))return;
    if(m.stage==1 && nearNode(p,280,85))take(b,m,280,285,Rocket);
    if(m.stage==2 && nearNode(p,478,110))take(b,m,478,479,Rocket);
}
inline void angleRocket(bot_t* b,const Move& m,const Vector& target) {
    auto& v=b->pEdict->v;
    Vector dir=target-v.origin;dir.z=0;dir=dir.Normalize();
    BotSetFacing(b,v.origin+v.view_ofs-dir*85);
    v.idealpitch=m.rollout?(m.peak<150?-52.f:-68.f):
        -std::clamp(57.f+.055f*m.peak,62.f,81.f);
    BotChangeYaw(b->pEdict,99999);
    BotChangePitch(b->pEdict,99999);
    // Continue toward the landing while looking back and down.
    steer(b,target,b->f_max_speed,false);
}
// Predict the descending crossing of the pad using live velocity.
// Air steering is expressed solely as forward/side inputs. The game
// retains the impulse, gravity, air acceleration and speed cap.
inline bool airSteer(bot_t* b, Vector target,bool pad,bool pipes=false){
    auto& v=b->pEdict->v;
    float g=g_engfuncs.pfnCVarGetFloat?CVAR_GET_FLOAT("sv_gravity"):800.f;
    if(g<100 || g>2000)g=800;
    if(v.gravity>0)g*=v.gravity;
    float z=v.origin.z-target.z+((v.flags&FL_DUCKING)?18.f:0.f);
    float time=std::clamp((v.velocity.z+std::sqrt(std::max(0.f,v.velocity.z*v.velocity.z+2*g*z)))/g,.10f,1.95f);
    Vector d=target-v.origin;d.z=0;
    Vector vel=v.velocity;vel.z=0;
    if(pad && vel.Length2D()>(pipes?420.f:320.f) && time>.12f){
        // Braking a high impulse takes a measurable fraction of flight.
        Vector delta=d*(1.f/time)-vel;
        float miss=delta.Length2D();
        // When drift dominates, steer across the current heading first.
        // Reversing the entire vector would waste a sound approach.
        Vector heading=vel.Normalize();
        float excess=-DotProduct(delta,heading);
        float lateral=std::fabs(delta.x*heading.y-delta.y*heading.x);
        if(miss>12 && excess>0 && (pipes || excess>=lateral || vel.Length2D()>530.f || v.velocity.z<=0)){
            v.button&=~(IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT);
            // A crouched player has less braking authority. Keep the
            // standing hull that was checked by the flight planner.
            if(pipes && v.velocity.z>0)v.button|=IN_DUCK;
            else v.button&=~IN_DUCK;
            BotSetFacing(b,target);
            steer(b,v.origin+delta,std::min(b->f_max_speed,miss*6),false);
            return true;
        }
    }
    // A rising flag carrier also needs to preserve the impulse. A hard
    // lateral correction in the cap's frame can point back against the
    // actual flight path even when the forward component is positive.
    const bool rising=v.velocity.z>0 && DotProduct(d,vel)>150.f*vel.Length2D();
    if((!pad || rising) && vel.Length2D()>60.f){
        // Fly through ordinary route markers. Fade the turn at the marker
        // and steer across the live velocity, never against the impulse.
        const Vector heading=vel.Normalize(),side(-heading.y,heading.x,0);
        const float ahead=DotProduct(d,heading);
        const float blend=std::clamp(ahead/96.f,0.f,1.f);
        const float off=DotProduct(d,side);
        const float correction=blend*std::clamp(off/time,-150.f,150.f);
        // Keep the projection onto the wish direction below the air
        // acceleration ceiling when a lateral correction is needed.
        const float lead=std::fabs(correction)>1.f?std::fabs(correction)*9.f/vel.Length2D():30.f;
        const Vector wish=heading*lead+side*correction;
        v.button&=~(IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT);
        if(v.velocity.z>0)v.button|=IN_DUCK;
        // A capture is a real aim point even while steering across the
        // flight path. Only ordinary waypoints allow looking past them.
        // Keep the view on the curve until the final approach. The
        // actual side input stays in world space through reproject().
        if(ahead>160 && std::fabs(off)>25)
            BotSetFacing(b,v.origin+v.view_ofs+bankHeading(heading,d)*200);
        else BotSetFacing(b,pad?target:v.origin+v.view_ofs+heading*std::max(160.f,ahead)+side*(off*blend));
        steer(b,v.origin+wish,std::min(b->f_max_speed,wish.Length()*3.f),false);
        return true;
    }
    Vector line=d.Length2D()>1?d.Normalize():Vector(0,0,0);
    Vector lateral(-line.y,line.x,0);
    Vector miss=d-vel*time;
    float along=DotProduct(miss,line), across=DotProduct(miss,lateral);
    float forward=std::max(26.f,along/time);
    if(pad && along< -9 && (d.Length()<150 || v.velocity.z<0))forward=along/time;
    // Preserve speed on through routes. On a capture, only counter a
    // predicted overshoot once the boost has actually been delivered.
    float side=across*2.5f/time;
    if(!pad && std::fabs(across)<4 && d.Length()>110 && vel.Length2D()>150 && forward>0)
        side=(int(b->f_think_time*8)&1?1.f:-1.f)*std::min(88.f,forward*1.4f);
    Vector wish=line*forward+lateral*side;
    if(pad && d.Length()<9)wish=vel*(-1.f);
    v.button&=~(IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT);
    if(v.velocity.z>0)v.button|=IN_DUCK;
    BotSetFacing(b,target);
    steer(b,v.origin+wish,std::min(b->f_max_speed,wish.Length()*3.f),false);
    return true;
}
// Use a separate timing curve for each handheld. In matched drills
// a frag gained height but shed horizontal speed with a later jump.
// A conc kept nearly the same horizontal speed over the same window.
// The combo also needs enough time for the rocket before the fuse.
inline float handReleaseAge(Boost type,Vector delta,float peak){
    float normal=concTime(delta);
    float rise=std::max(delta.z+35.f,peak);
    if(type==HandFrag){
        float sooner=std::clamp((298.f-rise)*.00038f,0.f,.046f);
        float planned=std::max(3.58f,normal-sooner);
        // Do not strand a 10 Hz bot between the 3.6 and 3.7 ticks.
        return planned>3.598f && planned<3.63f?3.598f:planned;
    }
    if(type==Combo)return std::min(normal,3.69f);
    return normal;
}
inline bool jumpRun(bot_t* b,Move& m) {
    auto& v=b->pEdict->v;
    const float now=b->f_think_time, age=now-m.prime;
    const bool rocket=m.boost==Rocket || m.boost==Combo;
    const bool timed=m.boost!=Rocket;
    Vector target=wp(m.land)+m.shortOf;
    const Vector start=m.start;
    const float takeoff=timed?handReleaseAge(m.boost,target-standing(v),m.peak):0.f;
    const float d=(start-v.origin).Length2D();
    b->f_dontEvadeTime=now+.25f;
    b->f_pause_time=0;
    b->f_duck_time=0;
    b->branch_waypoint=-1;
    if(now>=m.limit || v.waterlevel || b->nadePrimed || botdontshoot) return finish(b,m);
    if(m.mode==RunUp) {
        if(boostBlocked(b,standing(v)) || boostBlocked(b,start))return finish(b,m);
        if(!durable(b,m.boost) || (m.carrying && !b->bot_has_flag) ||
           (!m.direct && !b->bot_has_flag && b->enemy.ptr && b->enemy.f_seenDistance<235) ||
           (timed && age>=3.91f && d>96 && !m.carrying))return finish(b,m);
        if(m.carrying){
            v.button&=~(IN_ATTACK|IN_ATTACK2|IN_JUMP|IN_DUCK);
            b->goto_wp=m.land;b->flag_toss_target_index=0;
            b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
        }
        // Do not insist on reaching one node if a usable takeoff opens
        // during a primed approach, or if the runner is a step late.
        if(timed && m.carrying && !m.direct && age>=2.95f && grounded(b)){
            Vector bow;
            float peak=capArc(b,standing(v),target,m.boost,&bow);
            if(peak>0 && cleanLaunch(b,v.origin,m.boost==HandConc?64.f:112.f)){
                m.direct=true;m.start=standing(v);m.peak=peak;m.bow=bow;
            }
        }
        // If the flag is collected already in launch range, keep moving
        // on solid footing while priming. Never navigate back to the pickup.
        if(timed){
            v.button&=~(IN_JUMP|IN_DUCK|IN_ATTACK|IN_ATTACK2);
            b->f_bunnyHopTime=now+.3f;
        }
        if(timed && m.direct && (m.carrying || m.stride) && age<takeoff){
            m.start=v.origin;
            Vector lane=launchAim(m,target)-v.origin;lane.z=0;
            // Reserve a sprint for every handheld payload, including a
            // frag picked up mid-run. Keep enough distance to clear the lip.
            float lead=std::clamp((lane.Length()-126.f)/std::max(180.f,runningSpeed(b)),.24f,.54f);
            float left=takeoff-age;
            float speed=left<=lead?b->f_max_speed:std::clamp(
                (lane.Length()-std::min(725.f,(m.boost==HandConc?480.f:m.boost==Combo?545.f:540.f)+lead*runningSpeed(b)))/
                std::max(.25f,left-lead),0.f,b->f_max_speed);
            Vector dir=lane.Normalize();
            Vector preview;
            if(speed>0 && (footing(b,dir,48)<47 || (left>lead && !flightPath(b,standing(v)+dir*38,target,m.peak,preview))))speed=0;
            // A short runway needs only a partial run-up for a frag.
            // A full sprint sends both the frag and combo past the pad.
            if(m.boost==HandFrag || m.boost==Combo)
                speed=std::min(speed,runningSpeed(b)*std::clamp(lane.Length2D()/(m.boost==Combo?905.f:790.f),.79f,1.f));
            steer(b,launchAim(m,target),speed);
            return true;
        }
        if(timed && d>126 && age<takeoff-.20f && b->current_wp!=m.from) {
            if(!go(b,m.from)) return finish(b,m);
            // Match the remaining distance without changing the player's physics.
            float remain=float(WaypointDistanceFromTo(b->current_wp,m.from,m.team));
            if(indexOK(b->current_wp)) remain+=(wp(b->current_wp)-v.origin).Length2D();
            if(m.carrying && indexOK(m.from))remain-=(wp(m.from)-start).Length2D();
            if(remain>0 && age<3.2f) {
                float pace=std::clamp(remain/std::max(.12f,takeoff-.27f-age),.38f*runningSpeed(b),b->f_max_speed);
                b->f_move_speed=std::min(b->f_move_speed,pace);
            }
            return true;
        }
        b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
        if(!m.direct && d>62 && (!timed || age<takeoff-.32f)) {
            steer(b,start,b->f_max_speed);
            return true;
        }
        if(rocket && b->current_weapon.iId!=TF_WEAPON_RPG) {
            if(m.readyAt==0 || now>m.readyAt+.28f){
                UTIL_SelectItem(b->pEdict,"tf_weapon_rpg");m.readyAt=now+.52f;
            }
            b->f_move_speed=b->f_side_speed=0;
            if(timed && age>3.72f) return finish(b,m);
            return true;
        }
        if(rocket && !timed && m.carrying && m.direct && blueAssault(m) && grounded(b) &&
           (target-v.origin).Length2D()>455 && now-m.prime<.42f &&
           DotProduct((launchAim(m,target)-v.origin).Normalize(),v.velocity)<runningSpeed(b)*.84f &&
           footing(b,(launchAim(m,target)-v.origin).Normalize(),48)>46){
            angleRocket(b,m,launchAim(m,target));
            return true;
        }
        if(rocket && m.readyAt>now && !timed){
            b->f_move_speed=b->f_side_speed=0;
            angleRocket(b,m,launchAim(m,target));
            return true;
        }
        if(rocket && b->current_weapon.iClip<1) {
            v.button|=IN_RELOAD;
            return finish(b,m);
        }
        if(timed && age<takeoff-std::min(.48f,122.f/std::max(180.f,runningSpeed(b)))) {
            steer(b,start,std::clamp((d-14)*3.f,0.f,b->f_max_speed));
            return true;
        }
        steer(b,launchAim(m,target),b->f_max_speed);
        if(timed && age<takeoff)return true;
        if(timed && heavyClass(b) && (!heavyLane(b,standing(v),target) || m.bow.Length2D()>0))
            return finish(b,m);
        if(timed && (!forwardConc(b,launchAim(m,target)-standing(v)) || !takeoffWindow(age,takeoff))){
            // A shove, hard turn or brief stop can spoil the run-up.
            // Continue to accelerate. Do not jump vertically on the fuse.
            if(age>4.08f)return finish(b,m);
            if(!grounded(b))return airSteer(b,target,m.carrying);
            return true;
        }
        if(m.carrying){
            if(m.boost==Combo && blueAssault(m) &&
               (target-standing(v)).Length2D()>finalRocketRange)return finish(b,m);
            float peak=capArc(b,standing(v),target,m.boost,&m.bow);
            if(peak<=0 || !cleanLaunch(b,v.origin,m.carrying?(m.boost==HandConc?64.f:timed?112.f:90.f):(timed?140.f:95.f))){
                m.retryCap=now+.12f;
                return finish(b,m);
            }
            m.peak=peak;m.start=standing(v);
        }
        if(!grounded(b) || (!m.carrying && (d>148 || std::fabs(start.z-v.origin.z)>68)) ||
           !cleanLaunch(b,v.origin,m.carrying?(m.boost==HandConc?64.f:timed?112.f:90.f):(timed?140.f:95.f)))return finish(b,m);
        if((v.oldbuttons & IN_JUMP) && (!timed || age<3.9f)){
            v.button&=~IN_JUMP;
            return true;
        }
        if(!rocket && !m.carrying && (!dryStep(b,standing(v)) || !dryStep(b,target)))return finish(b,m);
        if(!m.team && (m.land!=capFor(m) || !scoringRunway(b,standing(v),target,m.bow) ||
           !arcClear(b,standing(v),target,m.peak,m.bow)))return finish(b,m);
        if(!m.carrying && !flightPath(b,standing(v),target,m.peak,m.bow)){
            m.cooldown=now+.18f;
            return finish(b,m);
        }
        m.start=standing(v);
        if(!landingOpen(b,m.start,target,m.peak)){
            if(!m.team)return finish(b,m);
            // A late arrival can invalidate a landing after priming. Leave
            // space on the near side and finish the approach on foot.
            Vector line=target-m.start;line.z=0;
            bool open=false;
            for(float back:{88.f,132.f}){
                if(!timed || line.Length2D()<back+155)break;
                Vector pad,n,bow;
                if(!terrain(b,target-line.Normalize()*back,pad,n) || std::fabs(pad.z-target.z)>16 ||
                   !dryStep(b,pad) || !walkway(b,pad,target) || !landingOpen(b,m.start,pad,m.peak) ||
                   !flightPath(b,m.start,pad,m.peak,bow) ||
                   (heavyClass(b) && (!heavyLane(b,m.start,pad) || bow.Length2D()>0)))continue;
                target=pad;m.shortOf=pad-wp(m.land);m.bow=bow;open=true;break;
            }
            if(!open){m.retryCap=now+.24f;return finish(b,m);}
        }
        if(!jumpHeadroom(b,m.start) || !arcClear(b,m.start,target,m.peak,m.bow))return finish(b,m);
        if(timed && !forwardConc(b,launchAim(m,target)-m.start))return finish(b,m);
        if(rocket)angleRocket(b,m,launchAim(m,target));
        else steer(b,launchAim(m,target),b->f_max_speed);
        v.button|=IN_JUMP;
        if(rocket)m.rockets=b->current_weapon.iClip;
        m.mode=Air;m.jump=now;trackFlight(b,m.land,int(m.boost));
        return true;
    }
    const float fly=now-m.jump;
    if(!grounded(b)) m.leftGround=true;
    v.button&=~IN_JUMP;
    if(m.leftGround && grounded(b) && fly>.16f && (m.shot || timed)){
        bool nearCap=onRun(b,m) && (v.origin-wp(capFor(m))).Length2D()<165;
        finish(b,m,m.land);
        if(nearCap){
            b->goto_wp=capFor(m);
            return false;
        }
        m.rolledUntil=now+.15f;
        b->f_bunnyHopTime=now-.001f;
        Vector vel=v.velocity;vel.z=0;
        if(vel.Length2D()>60)steer(b,v.origin+vel,b->f_max_speed,false);
        return false;
    }
    if(timed && age>4.08f) release(b,m);
    if((m.leftGround && grounded(b) && fly>.16f) || (!m.leftGround && fly>.39f) ||
        fly>2.35f) return finish(b,m,m.land);
    if(!grounded(b) && rocket && m.shot && !m.carrying)
        return followBend(b,m,target) || airSteer(b,target,false);
    steer(b,launchAim(m,target),b->f_max_speed);
    // A single launch frame can land in a weapon-switch lockout.
    // Retry once, only while still close to ground with the same clip.
    const bool retry=m.carrying && m.shot && !m.secondPress && fly>.091f && fly<.155f &&
        v.origin.z-m.start.z<44 && b->current_weapon.iClip==m.rockets &&
        v.velocity.z<315 && v.velocity.z>0;
    if(rocket && (!m.shot || retry) && fly<.19f) {
        angleRocket(b,m,launchAim(m,target));
        if(m.leftGround && durable(b,m.boost) && cleanLaunch(b,v.origin,88) &&
           landingOpen(b,m.start,target,m.peak,fly) && b->current_weapon.iId==TF_WEAPON_RPG && b->current_weapon.iClip>0) {
            if(!retry)recordRocket(b,m.start,wp(m.land));
            v.button|=IN_ATTACK;m.shot=true;m.secondPress=retry;
        }
    } else if(timed && age<4.015f && !grounded(b)){
        // Keep driving through the pulse. Braking for an estimated
        // landing too early loses the momentum the conc amplifies.
        if(!followBend(b,m,target))steer(b,target,b->f_max_speed);
    } else if(fly>.1f && !grounded(b)) {
        if(followBend(b,m,target))return true;
        if(!heavyClass(b) && onRun(b,m) && m.land!=capFor(m) && m.shortOf.Length2D()<1 &&
           (v.origin-wp(capFor(m))).Length2D()<540 && clear(v.origin,wp(capFor(m))) &&
           landingOpen(b,m.start,wp(capFor(m)),m.peak,fly))m.land=capFor(m);
        return airSteer(b,wp(m.land)+m.shortOf,onRun(b,m) && m.land==capFor(m) && m.shortOf.Length2D()<1);
    }
    return true;
}
#include "vulpine_routes.h"
// B3 has two major approaches per stage. Turbines markers 259 and
// 294 share the same first gate. Alternate that gate with 300, and
// remember the inner fork separately. A known threat may override it.
struct LaneHistory {
    unsigned map=0;float used=-1;
    int via=-1,inner=-1,first=-1,lastSpecial=-1,skip=0;
    RunLog pickups{};
};
inline LaneHistory lastLane[3]{};
inline LaneHistory& laneMemory(int stage,float t){
    auto& h=lastLane[stage];
    if(h.map!=vulpineGraphRevision || h.used>t+.5f){h={};h.map=vulpineGraphRevision;}
    return h;
}
inline int chooseLane(bot_t* b,int stage){
    constexpr int via[3][3]={{103,79,-1},{259,300,294},{500,547,-1}};
    int start=b->current_wp,cap=stage+3;
    if(!indexOK(start)||stage<0||stage>2)return -1;
    int length=WaypointDistanceFromTo(start,cap,0);
    if(length<1200 || length>14900)return -1;
    float t=b->f_think_time;
    auto& h=laneMemory(stage,t);
    const LaneRisk risk(b,cap);
    int best=-1;float value=-1e7f;
    for(int i:via[stage]){
        if(i<0 || !WaypointAvailable(i,0))continue;
        int a=WaypointDistanceFromTo(start,i,0),z=WaypointDistanceFromTo(i,cap,0);
        int extra=a+z-length;
        if(a<130 || z<0 || z>=length-95 || extra>std::min(1650,length/3) ||
           exposure(start,i,cap,Vector(0,0,0),0)<0)continue;
        float score=random_long(0,180)-extra*.14f;
        if(risk.n || risk.sights){
            CarryPath path;
            if(!path.make(start,i,cap,0))continue;
            score-=risk.cost(path);
        }
        int side=(stage==1 && i==294)?259:i;
        if(h.first==side)score-=1360;
        if(stage==1){
            if(h.first<0 && i==300)score-=300;
            if(i==h.inner)score-=530;
        }
        if(b->f_injured_time>0 && t-b->f_injured_time<4 && b->enemy.ptr &&
           b->enemy.f_lastSeen+.85f>t && clear(b->enemy.lastLocation,wp(i)))score-=1750;
        if(score>value){best=i;value=score;}
    }
    if(best>=0){
        h.via=best;h.used=t;h.first=(stage==1 && best==294)?259:best;
        if(stage==1 && best!=300)h.inner=best;
    }
    return best;
}
inline void pickLane(bot_t* b,Move& m){
    int cap=m.stage+3;
    float t=b->f_think_time;
    if(!m.routePicked && t>=m.tryLane){
        m.tryLane=t+.45f;
        m.laneExit=-1;m.laneVia=chooseLane(b,m.stage);
        m.routePicked=indexOK(m.laneVia);
        // A dropped flag may be well beyond the first gates. Look for a
        // real forward split from here, never go back for an earlier one.
        if(!m.routePicked && b->current_wp!=m.stage &&
           WaypointDistanceFromTo(b->current_wp,cap,0)+300<WaypointDistanceFromTo(m.stage,cap,0))
            m.laneVia=graphLane(b,cap,laneMemory(m.stage,t).pickups,m.routePicked,m.laneExit);
        b->branch_waypoint=m.laneVia;
    }
    if(indexOK(m.laneVia)){
        // A gate may have been shut on the first decision. Preserve an
        // assigned split through temporary detours and goal changes.
        if(indexOK(m.laneExit) && (b->current_wp==m.laneVia || b->current_wp==m.laneExit)){
            m.laneVia=m.laneExit;m.laneExit=-1;
        }
        int via=m.laneVia;
        if(!WaypointAvailable(via,0)){
            m.routePicked=false;m.tryLane=t;m.laneVia=m.laneExit=-1;b->branch_waypoint=-1;
        }else if(pastFork(b->current_wp,via,indexOK(m.laneExit)?m.laneExit:cap,0) ||
           (wp(cap)-b->pEdict->v.origin).Length2D()<500){
            if(b->branch_waypoint==via)b->branch_waypoint=-1;
            m.laneVia=m.laneExit=-1;
        }else b->branch_waypoint=via;
    }
    if(indexOK(b->branch_waypoint)){
        b->lastgoto_wp=cap;
        if(!WaypointAvailable(b->branch_waypoint,0) || b->current_wp==b->branch_waypoint ||
           (wp(cap)-b->pEdict->v.origin).Length2D()<500)b->branch_waypoint=-1;
    }
    if(indexOK(m.laneExit) || t<m.checkLane || !b->lastEnemySentryGun)return;
    m.checkLane=t+.42f;
    int keep=b->branch_waypoint;
    b->branch_waypoint=-1;
    if(!carrier(b) || b->branch_waypoint<0)b->branch_waypoint=keep;
    else m.laneVia=b->branch_waypoint;
}
// Deliberate shots only, with the gun already in view and no change of
// destination. The carrier keeps running and keeps the last boost rocket.
inline bool shootStructure(bot_t* b,Vector point,bool runner){
    auto& v=b->pEdict->v;
    int id=b->current_weapon.iId;
    float range=(point-v.origin).Length();
    if(heavyClass(b)){
        BotSetFacing(b,point);
        bool aligned=linedUp(b,point,std::clamp(1.f-98.f/std::max(400.f,range*range),.984f,.99995f));
        return heavyAttack(b,aligned);
    }
    bool rpg=id==TF_WEAPON_RPG && range>226 && (!runner || b->current_weapon.iClip>1);
    bool clip=id==TF_WEAPON_SHOTGUN || id==TF_WEAPON_SUPERSHOTGUN || rpg;
    bool direct=id==TF_WEAPON_AUTORIFLE || id==TF_WEAPON_NAILGUN || id==TF_WEAPON_SUPERNAILGUN ||
        id==TF_WEAPON_RAILGUN || (id==TF_WEAPON_IC && range>220);
    if(!clip && !direct){
        if(runner)return false;
        for(auto gun:{TF_WEAPON_SUPERSHOTGUN,TF_WEAPON_SHOTGUN,TF_WEAPON_AUTORIFLE,TF_WEAPON_NAILGUN}){
            if(!(v.weapons&(1<<gun)))continue;
            const char* name=gun==TF_WEAPON_SUPERSHOTGUN?"tf_weapon_supershotgun":
                gun==TF_WEAPON_SHOTGUN?"tf_weapon_shotgun":gun==TF_WEAPON_AUTORIFLE?"tf_weapon_autorifle":"tf_weapon_ng";
            UTIL_SelectItem(b->pEdict,name);return true;
        }
        return false;
    }
    if(clip && b->current_weapon.iClip<1){v.button|=IN_RELOAD;return !runner;}
    int slot=weapon_defs[id].iAmmo1;
    if(direct && slot>=0 && slot<MAX_AMMO_SLOTS && !b->m_rgAmmo[slot])return false;
    BotSetFacing(b,point);
    if(linedUp(b,point,std::clamp(1.f-98.f/std::max(400.f,range*range),.984f,.99995f))){
        v.button&=~IN_RELOAD;v.button|=IN_ATTACK;
    }
    return true;
}
#include "vulpine_runner.h"
#include "vulpine_repair.h"
inline bool shootPadInLane(bot_t* b,Vector goal);
inline bool fireOnWay(bot_t* b,int cap){
    auto& v=b->pEdict->v;
    if(botdontshoot || !grounded(b) || v.waterlevel || v.movetype==MOVETYPE_FLY ||
       b->nadePrimed || (wp(cap)-v.origin).Length2D()<175 || v.button&(IN_JUMP|IN_USE))return false;
    Vector goal=wp(indexOK(b->current_wp)?b->current_wp:cap)-v.origin;goal.z=0;
    if(goal.Length2D()<48){goal=wp(cap)-v.origin;goal.z=0;}
    float yaw=v.v_angle.y*.01745329252f;
    Vector motion(std::cos(yaw)*b->f_move_speed+std::sin(yaw)*b->f_side_speed,
                  std::sin(yaw)*b->f_move_speed-std::cos(yaw)*b->f_side_speed,0);
    if(motion.Length2D()>55)goal=motion;
    if(closeShot(b,goal))return true;
    edict_t* e=nullptr;Vector spot;
    while((e=FIND_ENTITY_BY_CLASSNAME(e,"building_sentrygun")) && !FNullEnt(e)){
        if(!gunSpot(b,e,spot) || (spot-v.origin).Length()>1420)continue;
        Vector d=spot-v.origin;d.z=0;
        if(DotProduct(d.Normalize(),goal.Normalize())<.80f)continue;
        b->lastEnemySentryGun=e;
        if(shootStructure(b,spot,true))return true;
    }
    return shootPadInLane(b,goal);
}
struct ExitWatch {
    edict_t* player=nullptr;edict_t* pad=nullptr;
    int serial=0;float refresh=0,until=0,again=0;
};
inline ExitWatch sightings[32]{};
inline bool exitSpot(bot_t* b,edict_t* e,Vector& point){
    if(!hostilePad(b,e))return false;
    point=e->v.absmax.z>e->v.absmin.z?center(e):e->v.origin+Vector(0,0,5);
    auto& v=b->pEdict->v;
    Vector eye=v.origin+v.view_ofs;
    float dist=(point-eye).Length();
    if(dist>1150 || !linedUp(b,point,dist<130?.08f:.60f))return false;
    TraceResult tr{};
    UTIL_TraceLine(eye,point,dont_ignore_monsters,b->pEdict,&tr);
    return !tr.fStartSolid && !tr.fAllSolid && (tr.pHit==e || (!tr.pHit && tr.flFraction>=1.f));
}
// A carrier may fire the equipped weapon straight down the running
// lane. Do not leave that lane, stop for a pad or start a build hunt.
inline bool shootPadInLane(bot_t* b,Vector goal){
    if(!b->bot_has_flag || b->enemy.ptr || !g_engfuncs.pfnFindEntityByString ||
       goal.Length2D()<1 || b->f_blinded_time>b->f_think_time)return false;
    const Vector axis=goal.Normalize();edict_t* e=nullptr;
    while((e=FIND_ENTITY_BY_CLASSNAME(e,"building_teleporter")) && !FNullEnt(e)){
        Vector point;
        if(!exitSpot(b,e,point))continue;
        Vector d=point-b->pEdict->v.origin;d.z=0;
        if(DotProduct(d.Normalize(),axis)>.90f && shootStructure(b,point,true))return true;
    }
    return false;
}
inline bool destroyExitBlocked(const bot_t* b){
    return BufferedJobIndex(b,JOB_GET_UNSTUCK)>=0 || BufferedJobIndex(b,JOB_BIN_GRENADE)>=0 ||
       BufferedJobIndex(b,JOB_ROCKET_JUMP)>=0 || BufferedJobIndex(b,JOB_CONCUSSION_JUMP)>=0 ||
       (b->pEdict->v.playerclass==TFC_CLASS_SNIPER && charges[b-bots].active);
}
inline bool destroyExit(bot_t* b){
    auto& v=b->pEdict->v;
    if(destroyExitBlocked(b) || !g_engfuncs.pfnFindEntityByString || b->sentryThrow.gun || b->f_blinded_time>b->f_think_time ||
       b->bot_has_flag || b->nadePrimed || botdontshoot || v.movetype==MOVETYPE_FLY ||
       v.waterlevel || !grounded(b) || v.playerclass==TFC_CLASS_CIVILIAN || b->enemy.ptr ||
       pipeDuty(b) || tending(b) || buildingHere(b) || gateRun(b) || gateClaim(b) || requested(b) ||
       BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0 || BufferedJobIndex(b,JOB_DEFEND_FLAG)>=0 ||
       v.button&IN_USE || b->f_injured_time+.32f>b->f_think_time)return false;
    auto& r=sightings[b-bots];float now=b->f_think_time;
    if(r.player!=b->pEdict || now+.3f<r.refresh)r=ExitWatch{};
    if(now<r.again)return false;
    Vector point;
    if(r.pad && (r.pad->serialnumber!=r.serial || !exitSpot(b,r.pad,point)))r.pad=nullptr;
    if(now>=r.refresh && !r.pad){
        r.player=b->pEdict;r.refresh=now+.18f;
        edict_t* p=nullptr;float best=1e7f;
        while((p=FIND_ENTITY_BY_CLASSNAME(p,"building_teleporter"))&&!FNullEnt(p)){
            Vector q;
            if(!exitSpot(b,p,q))continue;
            float score=(q-v.origin).Length()-(p->v.iuser1==W_FL_TFC_TELEPORTER_EXIT?1200:0);
            if(score<best){best=score;r.pad=p;r.serial=p->serialnumber;point=q;}
        }
        if(r.pad)r.until=now+2.25f;
    }
    if(!r.pad)return false;
    if(now>r.until){r.pad=nullptr;r.again=now+.65f;return false;}
    if(!shootStructure(b,point,false))return false;
    v.button&=~(IN_JUMP|IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT);
    b->f_bunnyHopTime=now+.20f;
    b->f_move_speed=b->f_side_speed=0;
    b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
    return true;
}
inline void chooseBranch(bot_t*,Move&,int);
#include "vulpine_breakthrough.h"
inline bool runFlag(bot_t* b,Move& m) {
    if(!onRun(b,m) || (b->nadePrimed && !b->sentryThrow.gun) ||
       BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0 ||
       BufferedJobIndex(b,JOB_GET_UNSTUCK)>=0 || BufferedJobIndex(b,JOB_PUSH_BUTTON)>=0 ||
       BufferedJobIndex(b,JOB_BIN_GRENADE)>=0)return false;
    int cap=capFor(m);
    if(!WaypointAvailable(cap,m.team))return false;
    auto& v=b->pEdict->v;
    b->f_pause_time=0;b->f_dontEvadeTime=b->f_think_time+.2f;
    b->flag_toss_target_index=0;
    if((wp(cap)-v.origin).Length2D()<920 &&
       ((v.playerclass==TFC_CLASS_SOLDIER && (v.weapons&(1<<TF_WEAPON_RPG) ||
           b->current_weapon.iId==TF_WEAPON_RPG) && durable(b,Rocket)) ||
        (bot_use_grenades && (((v.playerclass==TFC_CLASS_SCOUT || v.playerclass==TFC_CLASS_MEDIC) &&
            b->grenades[SecondaryGrenade]>0) || (b->grenades[PrimaryGrenade]>0 && durable(b,HandFrag))))))
        b->f_bunnyHopTime=b->f_think_time+.11f;
    v.button&=~(IN_ATTACK|IN_ATTACK2);
    if(v.playerclass==TFC_CLASS_SOLDIER && b->current_weapon.iId==TF_WEAPON_RPG &&
       b->current_weapon.iClip==0)v.button|=IN_RELOAD;
    if(b->goto_wp!=cap) b->branch_waypoint=-1;
    b->goto_wp=cap;
    // An authored marker may be on the lip of the scoring brush. Walk
    // the last few units to the real center if the floor is continuous.
    Vector stand,pad;
    if(VulpineRelayEndpoints(stand,pad) && (wp(cap)-v.origin).Length()<215 && grounded(b)){
        pad.z=wp(cap).z;
        if((pad-v.origin).Length()<208 && std::fabs(pad.z-standing(v).z)<42 &&
           firingWalk(b,standing(v),pad) &&
           hullFree(b->pEdict,v.origin+Vector(0,0,4),pad+Vector(0,0,4))){
            steer(b,pad,b->f_max_speed);
            if(!botdontshoot)closeShot(b,pad-v.origin);
            return true;
        }
    }
    if(!grounded(b) && !v.waterlevel && v.movetype!=MOVETYPE_FLY && v.velocity.Length2D()>105 &&
       (wp(cap)-v.origin).Length2D()<816 && clear(v.origin,wp(cap)) &&
       (!hops[b-bots].inFlight || (wp(cap)-v.origin).Length2D()<165))
        return airSteer(b,wp(cap),true);
    if((wp(cap)-v.origin).Length()<164 && std::fabs(wp(cap).z-v.origin.z)<48 &&
       (!VulpineAutomatic() || firingWalk(b,standing(v),wp(cap))) &&
       hullFree(b->pEdict,v.origin+Vector(0,0,4),wp(cap)+Vector(0,0,4))) {
        steer(b,wp(cap),b->f_max_speed);
        if(!botdontshoot && grounded(b))closeShot(b,wp(cap)-v.origin);
        return true;
    }
    if(!indexOK(b->current_wp))BotFindCurrentWaypoint(b);
    if(!indexOK(b->current_wp))return false;
    if(relieveCap(b,cap))return true;
    if(m.goal>=0)chooseBranch(b,m,cap);else pickLane(b,m);
    reconsiderLane(b,m,cap);
    if(indexOK(b->branch_waypoint))b->lastgoto_wp=cap;
    bool moved=BotNavigateWaypoints(b,false);
    if(moved){
        // Normal FoXBot navigation sets the intended yaw and supplies
        // forward/side speeds relative to it. The player may still be
        // looking at the previous target while the next node turns away.
        const bool level=grounded(b) && !v.waterlevel && v.movetype!=MOVETYPE_FLY &&
            !(v.button&(IN_JUMP|IN_USE)) && indexOK(b->current_wp) &&
            !(waypoints[b->current_wp].flags&(W_FL_LADDER|W_FL_JUMP|W_FL_LIFT));
        if(level && b->f_move_speed>0)reproject(b,v.ideal_yaw);
        if(level)fireOnWay(b,cap);
    }
    return moved;
}
inline void getConc(bot_t* b,Move& m) {
    if(m.sought || m.team || spyFinish(b) || m.stage>1 || !bot_use_grenades || b->bot_has_flag || b->nadePrimed ||
       b->enemy.ptr || !indexOK(b->current_wp) ||
       !grounded(b) || BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0)return;
    int cls=b->pEdict->v.playerclass;
    const bool conc=cls==TFC_CLASS_MEDIC || cls==TFC_CLASS_SCOUT;
    if((!conc && cls!=TFC_CLASS_DEMOMAN && cls!=TFC_CLASS_SPY) ||
       b->grenades[conc?SecondaryGrenade:PrimaryGrenade]>0)return;
    const Vector q=b->pEdict->v.origin;
    if(m.stage==0 ? (q.y < -2310 || q.y > -700 || q.x > -1660) :
        (q.x < 680 || q.x>1740 || q.y<2176))return;
    const int id=m.stage?14:6;
    if(!route(b->current_wp,id,0) || WaypointDistanceFromTo(b->current_wp,id,0)>(conc?3050:1250))return;
    // A single runner at a time. A missing or recently collected pack cannot stall the team.
    for(auto& o:state)if(&o!=&m && o.stage==m.stage && o.mode==Resupply &&
        std::fabs(o.last-b->f_think_time)<.5f)return;
    m.from=id;m.mode=Resupply;m.sought=true;m.limit=b->f_think_time+13;
    m.wait=0;
}
inline bool resupply(bot_t* b,Move& m) {
    auto& v=b->pEdict->v;
    const bool conc=v.playerclass==TFC_CLASS_MEDIC || v.playerclass==TFC_CLASS_SCOUT;
    if(b->enemy.ptr || b->nadePrimed || b->bot_has_flag || b->grenades[conc?SecondaryGrenade:PrimaryGrenade]>0 ||
       b->f_think_time>m.limit || BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0)return finish(b,m);
    if((v.origin-wp(m.from)).Length()<47) {
        if(m.wait==0)m.wait=b->f_think_time+.42f;
        if(b->f_think_time>m.wait)return finish(b,m);
        steer(b,wp(m.from),std::min((wp(m.from)-v.origin).Length()*4.f,135.f));
        return true;
    }
    if(!go(b,m.from))return finish(b,m);
    return true;
}
// Gate openings use five seconds, route obstructions use twenty,
// and defensive traps at a flag or capture point use fifty.
// A timed pack supplements the remote pipes. It cannot track a moving flag.
enum PackStep { ApproachPack, EnterCanal, SettlePack, HoldPack, LeavePack };
struct Pack {
    PackStep step=ApproachPack;
    edict_t* flag=nullptr;
    Vector point{0,0,0},drop{0,0,0};
    float next=0,start=0,steady=-1,placed=0,until=0;
    int node=-1,cover=-1,leg=0;
    bool canal=false,armed=false,longFuse=false;
    // A timed opening is tied to one brush, one stage, and one countdown.
    edict_t* gate=nullptr;
    int gateSerial=0,openingStage=-1,fuse=0;
    bool retreated=false;
    float opening=-1,travel=0,gateDelay=0;
    Vector outward{0,0,0},gateEntry{0,0,0};
    int rampVia=-1,runTo=-1;
    float runCheck=0,runDistance=0;
    unsigned declined=0;float unreportedUntil=0;
    int goal=-1,serial=0;
    float gateScan=0;
    bool pendingGate=false;
    edict_t* live=nullptr;
    int liveSerial=0;
    PackRequest guard{};
    unsigned level=0,graph=0;
    PackRequest setting{};
    float expires=0;
    float recheck=0,progress=0;
    Vector previous{0,0,0};
    int avoid=-1;
};
inline Pack packs[32]{};
inline bool grateClosed(){
    auto* e=findNamed("func_breakable","drain_grate");
    return e && !(e->v.flags&FL_KILLME) && e->v.solid!=SOLID_NOT && e->v.health>0;
}
inline bool livePack(Vector q,float distance){
    edict_t* e=nullptr;
    while((e=FIND_ENTITY_BY_CLASSNAME(e,"detpack")) && !FNullEnt(e))
        if(!e->free && !(e->v.flags&FL_KILLME) && (q-e->v.origin).Length()<distance)return true;
    return false;
}
inline bool unclaimed(const bot_t* b) {
    for(int i=0;i<32;++i){
        const auto& m=state[i];
        if(&bots[i]!=b && m.mode==Plant && bots[i].is_used && m.team==b->current_team &&
           bots[i].pEdict && bots[i].pEdict->v.health>0 && std::fabs(b->f_think_time-m.last)<.6f)return false;
    }
    return true;
}
#include "vulpine_pack_cover.h"
#include "vulpine_long_pack.h"
#include "vulpine_gate_pack.h"
inline bool packDanger(const bot_t* b){
    auto* e=b->enemy.ptr;
    return e && !e->free && e->v.health>0 && b->enemy.f_lastSeen+.65f>=b->f_think_time &&
       b->enemy.f_seenDistance<415 && clear(b->pEdict->v.origin+b->pEdict->v.view_ofs,e->v.origin+e->v.view_ofs);
}
inline bool interruptedPack(const bot_t* b,const Pack& q){
    // An opponent queued behind the shut gate is the reason to plant.
    // A threat that made it through onto our side is still dangerous.
    if(q.gate && b->enemy.ptr && !b->enemy.ptr->free){
        Vector mid=(q.gate->v.absmin+q.gate->v.absmax)*.5f;
        if(DotProduct(b->enemy.ptr->v.origin-mid,q.outward)<0)return false;
    }
    return packDanger(b);
}
// Start with a connected, physically accessible waypoint. A spawn or a
// script change can leave the previous cap's node selected or no node at all.
inline int openingStart(bot_t* b){
    const int tm=b->current_team,id=b->current_wp;
    const Vector here=standing(b->pEdict->v);
    if(vulpine::profiles::usable(id,tm) && (wp(id)-here).Length()<310)return id;
    int best=-1;float nearest=290;
    for(int i=0;i<num_waypoints;i++){
        if(!vulpine::profiles::usable(i,tm) || (waypoints[i].flags&(W_FL_LADDER|W_FL_LIFT)))continue;
        auto delta=wp(i)-here;
        float d=delta.Length();
        if(d>=nearest || std::fabs(delta.z)>65 || !firingWalk(b,here,wp(i)))continue;
        nearest=d;best=i;
    }
    return best;
}
// Reserve the defender's pack during a confirmed countdown. Check this
// before cap defense, support, and optional teleporter jobs. Only the
// planting input waits for the scheduled server tick.
// Dustbowl moves living players to the next spawn. A Demoman who
// spent the last detpack can retain a zero HUD value across that move.
// Keep the new gate assignment. Only a real planted entity confirms a set.
inline bool handoffGate(const bot_t* b){
    const auto& c=gateTime::clock;
    return c.map==gateTime::Dust && (c.stage==1 || c.stage==2) &&
        b->current_team==1 && b->detpack==0 && c.opening>b->f_think_time &&
        padIndex(defendedPad(b))==c.stage;
}
inline bool dispatchOpening(bot_t* b,Move& m){
    const auto& v=b->pEdict->v;
    const float t=b->f_think_time;
    if(v.playerclass!=TFC_CLASS_DEMOMAN || b->bot_has_flag || botdontshoot || !gateDefense(b))return false;
    confirmOpening(b);
    if(t>gateLastStart(gateTime::clock.opening))return false;
    const int n=int(b-bots);
    auto& q=packs[n];
    if(q.guard.player || q.armed || m.held || breachRequests[n].player)return false;
    if(b->nadePrimed || b->sentryThrow.gun || (b->detpack!=2 && b->detpack!=-1 && !handoffGate(b)) ||
       (b->detpack==-1 && (q.declined>=2 || t<q.unreportedUntil)) ||
       (q.declined && t<q.next) || v.waterlevel>1 ||
       BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0 || BufferedJobIndex(b,JOB_BIN_GRENADE)>=0)
        return true;
    if(t<q.gateScan)return q.pendingGate;
    q.gateScan=t+(b->current_team==1?.23f:.42f);
    const int start=openingStart(b);
    Pack pick{};pick.declined=q.declined;
    if(start<0){q.pendingGate=true;return true;}
    q.pendingGate=false;
    if(!planOpening(b,pick,nullptr,start,&q.pendingGate) || interruptedPack(b,pick))return q.pendingGate;
    q=pick;q.start=t;
    m.mode=Plant;m.limit=q.opening;m.assisting=false;
    b->current_wp=start;b->branch_waypoint=b->lastgoto_wp=-1;
    b->goto_wp=indexOK(q.rampVia)?q.rampVia:q.node;
    b->routeFailureTally=0;b->curr_wp_diff=-1;b->f_navProblemStartTime=0;
    b->f_pause_time=b->f_duck_time=0;b->f_current_wp_deadline=t+BOT_WP_DEADLINE;
    walks[n]={};turns[n]={};
    return true;
}
inline void checkGateAssignment(bot_t* b,Move& m){
    const auto& q=packs[b-bots];
    // The manager may start one tick after cap defense was selected.
    // Replace only an unstarted long placement, never a set in progress.
    if(m.mode==Free || (m.mode==Plant && !q.gate && !q.canal && (q.longFuse || b->current_team==1) &&
       q.step<HoldPack && !q.guard.player && !m.held))dispatchOpening(b,m);
}
inline void planPack(bot_t* b,Move& m) {
    auto& v=b->pEdict->v;auto& q=packs[b-bots];float t=b->f_think_time;
    if(q.armed){prepareEscape(b,m,q);return;}
    if(dispatchOpening(b,m))return;
    if(breachRequests[b-bots].player)return;
    // Keep unknown inventory distinct from a real empty report. One
    // backed-off retry in that life is allowed if no pack materializes.
    if(v.playerclass!=TFC_CLASS_DEMOMAN || b->bot_has_flag || (b->detpack!=2 && b->detpack!=-1) ||
       botdontshoot || b->nadePrimed || !indexOK(b->current_wp) ||
       t<q.next || BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0)return;
    if(b->detpack==-1 && (q.declined>=2 || t<q.unreportedUntil))return;
    const auto misses=q.declined;
    q=Pack{};q.next=t+.28f;q.declined=misses;
    if(packDanger(b) || !unclaimed(b))return;
    if(usesDamLayout() && !m.team){
        if(m.stage!=0 || v.origin.y< -1935 || v.origin.y> -240 || v.origin.x< -1800 ||
           !grateClosed() || !route(b->current_wp,101,0))return;
        q.canal=true;q.node=101;q.point=Vector(-380,-572,-2120);
        if(livePack(q.point,480))return;
    } else {
        if(!planDrop(b,q))return;
        q.longFuse=true;
    }
    q.start=t;m.mode=Plant;m.limit=t+(q.canal?17.f:12.f);
    b->branch_waypoint=-1;
}
inline bool packDone(bot_t* b,Move& m,Pack& q,int node=-1){
    q.guard={};q.live=nullptr;q.armed=false;q.step=ApproachPack;
    const float retry=q.gate && !q.placed ? .2f : 3.f;
    q.next=b->f_think_time+((q.canal && q.placed>0)?14.f:retry);
    return finish(b,m,node);
}
inline bool outOfCanal(bot_t* b,Move& m,Pack& q) {
    auto& v=b->pEdict->v;
    // Ladder opposite the incoming approach. The lip of the canal
    // screens the first landing, then move past the wall to rejoin 107.
    const Vector routeOut[]={{-412,-223,-2120},{-412,-148,-1944},{-412,-48,-1944},
         {-412,107,-1944},{-632,107,-1944},{-640,296,-1944},{-688,368,-1944}};
    if(q.guard.player && !q.live && b->f_think_time<q.until){
        // An underwater charge may arrive one server frame after release.
        if((q.live=plantedPack(b,q)))q.liveSerial=q.live->serialnumber;
    }
    const bool danger=q.guard.player && fuseLive(b,q);
    if(q.guard.player && !danger){
        q.guard={};q.live=nullptr;m.limit=b->f_think_time+6.f;
    }
    if(danger && q.leg>=3 && holdScreen(b,q))return true;
    if(q.leg>=7)return danger?seekScreen(b,q):packDone(b,m,q,107);
    auto dest=routeOut[q.leg];
    if(q.leg==0 && (dest-v.origin).Length2D()<31)++q.leg;
    if(q.leg==1 && v.origin.z< -1945){
        BotSetFacing(b,v.origin+v.view_ofs+Vector(0,58,96));
        v.button|=IN_FORWARD;b->f_move_speed=b->f_max_speed;b->f_side_speed=0;
        b->f_vertical_speed=b->f_max_speed;
        return true;
    }
    if(q.leg==1)++q.leg;
    if(v.origin.z< -1990 && q.leg>=2){q.leg=0;return true;}
    dest=routeOut[q.leg];
    if((dest-v.origin).Length2D()<25){
        ++q.leg;
        if(q.leg>=7)return danger?seekScreen(b,q):packDone(b,m,q,107);
        dest=routeOut[q.leg];
    }
    steer(b,dest,std::min(b->f_max_speed,(dest-v.origin).Length2D()*4.f));
    return true;
}
inline bool gateJourney(const bot_t* b){
    const int id=int(b-bots);
    const auto& q=packs[id];
    return state[id].mode==Plant && q.gate && q.step==ApproachPack &&
           (q.point-b->pEdict->v.origin).Length2D()>550;
}
inline bool settingAtGate(const bot_t* b){
    const int id=int(b-bots);
    const auto& q=packs[id];
    return state[id].mode==Plant && q.gate && (q.step==SettlePack || q.step==HoldPack);
}
inline bool packRun(bot_t* b,Move& m) {
    auto& v=b->pEdict->v;auto& q=packs[b-bots];const float t=b->f_think_time;
    if(!gateJourney(b))b->f_bunnyHopTime=t+.3f;
    b->f_dontEvadeTime=t+.3f;
    b->f_pause_time=b->f_duck_time=0;
    v.button&=~(IN_ATTACK|IN_ATTACK2|IN_JUMP|IN_DUCK);
    b->f_current_wp_deadline=t+BOT_WP_DEADLINE;
    const bool committing=q.step==HoldPack && t>=q.placed+2.7f;
    if(v.playerclass!=TFC_CLASS_DEMOMAN || (q.guard.player ? !q.guard.mine(b) :
       (t>=m.limit || (!committing && (botdontshoot || b->bot_has_flag || b->nadePrimed)))))
        return packDone(b,m,q);
    if(q.step<HoldPack) {
        if(q.gate){
            if(!currentOpening(q) || t>gateLastStart(gateTime::clock.opening))
                return packDone(b,m,q);
            q.opening=gateTime::clock.opening;m.limit=q.opening;
        }
        if((b->detpack!=2 && b->detpack!=-1 && !(q.gate && handoffGate(b))) || (q.canal?!grateClosed():!q.gate && !packDrop(q)) ||
           livePack(q.point,q.gate?86.f:384.f) || interruptedPack(b,q)){
            if(!q.canal || v.origin.z>=-1980)return packDone(b,m,q);
            q.step=LeavePack;m.limit=t+9;
        }
    }
    if(q.step==ApproachPack){
        if(!q.canal && (q.point-standing(v)).Length()<(q.gate?gateLeg:360.f) &&
           packWalk(b,q,standing(v),q.point)){
            q.step=SettlePack;
        }else if(q.gate && ((q.gateEntry-standing(v)).Length()<75 ||
                 (q.node==9 && gateTime::clock.map==gateTime::Dust && (q.gateEntry-standing(v)).Length()<151 && packWalk(b,q,standing(v),q.gateEntry))) &&
                 (q.gateEntry-standing(v)).Length()>10 && !packWalk(b,q,standing(v),q.point)){
            steer(b,q.gateEntry,std::min(130.f,(q.gateEntry-standing(v)).Length()*5.f));
            return true;
        }else if((wp(q.node)-v.origin).Length()>(q.canal?90:46)){
            if(turbinesGate(b,q) && runTurbines(b,q))return true;
            const int dest=indexOK(q.rampVia)?q.rampVia:q.node;
            if(q.gate){
                b->branch_waypoint=-1;b->f_shortcutCheckTime=t+.35f;
                if(!vulpine::profiles::usable(b->current_wp,b->current_team)){
                    b->current_wp=openingStart(b);
                    if(!indexOK(b->current_wp))BotFindCurrentWaypoint(b);
                }
            }
            if(!go(b,dest)){
                if(!q.gate)return packDone(b,m,q);
                // A missed node does not mean the gate assignment is over.
                BotFindCurrentWaypoint(b);
                if(!indexOK(b->current_wp) || !route(b->current_wp,dest,b->current_team))
                    return packDone(b,m,q);
            }
            return true;
        }
        q.step=q.canal?EnterCanal:SettlePack;
    }
    if(q.step==EnterCanal){
        if(v.origin.z>-2040){
            const Vector lip(-504,-572,-1792);
            if(v.waterlevel>0 || (lip-v.origin).Length2D()<42){
                b->f_vertical_speed=-b->f_max_speed;
                steer(b,Vector(-504,-572,-2120),std::min(b->f_max_speed,(lip-v.origin).Length2D()*4.f));
            }else steer(b,lip,b->f_max_speed);
            return true;
        }
        q.step=SettlePack;
    }
    // Finish the turn while backing down the ramp, including on slower
    // skill settings. The view direction is not a planting requirement.
    const bool backToGate=q.gate && q.outward.z==0 && (q.step==HoldPack ||
        (q.step==SettlePack && (q.point-v.origin).Length2D()<=180.f));
    if(backToGate)
        BotSetFacing(b,v.origin+v.view_ofs+q.outward*128.f);
    if(q.step==SettlePack){
        if(q.canal && v.waterlevel>0)b->f_vertical_speed=-b->f_max_speed;
        float d=(q.point-v.origin).Length2D();
        const bool ready=backToGate && atGateMark(b,q,standing(v));
        if(!q.canal && !ready && (d<14?std::fabs(standing(v).z-q.point.z)>16:
           !packWalk(b,q,standing(v),q.point))){
            if(!q.gate)return packDone(b,m,q);
            // Dropping off a step briefly invalidates the straight hull
            // walk. Recover the landing instead of losing the assignment.
            q.steady=-1;q.step=ApproachPack;
            if(!grounded(b))return true;
            if(d<125 && t>=q.recheck){
                Pack replacement{};replacement.declined=q.declined;
                if(planOpening(b,replacement,q.gate,q.node)){q=replacement;q.start=t;}
                q.recheck=t+.25f;
            }
            return true;
        }
        if(q.gate && d<125 && !ready && gateCrowded(b,q.point)){
            // Keep this assignment through brief congestion. Dropping it
            // here lets a different job carry the Demoman away from the gate.
            q.steady=-1;
            b->f_move_speed=b->f_side_speed=b->f_vertical_speed=0;
            v.button&=~(IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT);
            if(t<q.recheck)return true;
            Pack replacement{};
            replacement.declined=q.declined;
            const bool found=planOpening(b,replacement,q.gate,q.node);
            if(!found){q.recheck=t+.18f;return true;}
            q=replacement;q.start=t;
            if((q.point-v.origin).Length2D()>125)q.step=ApproachPack;
            else q.step=SettlePack;
            return true;
        }
        if(!ready && (d>(backToGate?gateStandTolerance:q.gate?6.f:13.f) ||
                      (backToGate && gateCrowded(b,standing(v))))){
            steer(b,q.point,std::clamp(d*4.f,backToGate?16.f:35.f,b->f_max_speed),!backToGate);
            q.steady=-1;return true;
        }
        b->f_move_speed=b->f_side_speed=0;
        v.button&=~(IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT|IN_USE|IN_RELOAD);
        if(!grounded(b) || (v.flags&FL_DUCKING) || v.velocity.Length2D()>15 || (q.canal && (v.waterlevel<1 || v.origin.z> -2090))) {
            if(q.canal)b->f_vertical_speed=-b->f_max_speed;
            q.steady=-1;return true;
        }
        if(!q.canal && ((v.origin-q.drop).Length2D()>128 || v.waterlevel>0))return packDone(b,m,q);
        if(backToGate && !ready){q.steady=-1;return true;}
        if(q.steady<0)q.steady=t;
        if(t-q.steady<(q.gate?.075f:.13f))return true;
        if(q.gate && t<gateSetAt(q.opening,q.gateDelay))return true;
        // A door may have opened or the last step may have changed the
        // angle around a corner. Verify an exit from the actual stance.
        if(q.longFuse){
            Vector src=standing(v)-Vector(0,0,25);
            if(!indexOK(q.cover) || !retreatRoute(q.node,q.cover,b->current_team,src,0) ||
               !hardShelter(src,wp(q.cover),nullptr))
                q.cover=refuge(q.node,src,b->current_team,nullptr,nullptr,-1,true);
            if(!indexOK(q.cover))return packDone(b,m,q);
        }
        b->f_vertical_speed=0;
        if(q.gate){
            if(!gateEscape(b,q,standing(v)))return packDone(b,m,q);
            q.point=standing(v);q.fuse=gateFuse;
            FakeClientCommand(b->pEdict,"+det5",nullptr,nullptr);
        }else{
            q.fuse=q.canal?breachFuse:50;
            if(q.declined%2)FakeClientCommand(b->pEdict,q.canal?"+det5":"+det50",nullptr,nullptr);
            else FakeClientCommand(b->pEdict,"detstart",q.canal?"5":"50",nullptr);
        }
        q.placed=t;q.step=HoldPack;m.held=q.canal?3:4;m.limit=t+15.f;
        q.level=gateTime::level;
        q.setting={b->pEdict,b->pEdict->serialnumber,b->current_team,b->last_spawn_time,t,q.point,false};
        return true;
    }
    if(q.step==HoldPack){
        b->f_move_speed=b->f_side_speed=b->f_vertical_speed=0;
        v.button&=~(IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT|IN_USE|IN_RELOAD);
        const bool lost=q.gate?!currentOpening(q):!packDrop(q);
        if(!q.canal && (lost || interruptedPack(b,q)) && t<q.placed+2.7f){
            release(b,m);return packDone(b,m,q);
        }
        if(t<q.placed+(q.gate?2.75f:3.4f))return true;
        q.live=plantedPack(b,q);
        if(!q.live && !q.canal){
            if(t<q.placed+4.35f)return true;
            ++q.declined;
            packDone(b,m,q);
            q.unreportedUntil=t+8.f;q.next=t+(q.declined%2?1.2f:12.f);
            return false;
        }
        if(q.live){
            q.declined=0;q.liveSerial=q.live->serialnumber;
        }else ++q.declined; // Always exit the water after a set attempt.

        release(b,m);q.step=LeavePack;
        q.until=std::min(t,q.placed+gateSetTime)+q.fuse;
        watchFuse(b,q);
        if(!q.canal){
            q.armed=true;q.next=q.until+3;
            return finish(b,m,q.node);
        }
    }
    if(q.canal)return outOfCanal(b,m,q);
    if(!fuseLive(b,q))return packDone(b,m,q);
    // Red's nearest waypoint can be across the closed door or forbidden
    // by the team script. Retrace the proven final walk to our own node.
    if(q.gate && q.leg==0){
        auto p=standing(v);
        float distance=(p-q.gateEntry).Length();
        // An ally can be standing on the approach marker. Once close,
        // keep the passing line through to the next supported route leg
        // instead of reversing into that ally with the fuse burning.
        int through=-1;
        if(distance<=148 && indexOK(q.node) && indexOK(q.cover) &&
           q.node!=q.cover && WaypointAvailable(q.node,b->current_team)){
            int next=WaypointRouteFromTo(q.node,q.cover,b->current_team);
            if(indexOK(next) && next!=q.node && normal(next) && WaypointAvailable(next,b->current_team) &&
               (wp(next)-q.point).Length2D()>(p-q.point).Length2D()+24 &&
               (wp(next)-p).Length2D()<=gateLeg+48 && packWalk(b,q,p,wp(next)))through=next;
        }
        if(indexOK(through))b->current_wp=through;
        else if(distance<=32 && indexOK(q.node) && WaypointAvailable(q.node,b->current_team))
            b->current_wp=q.node;
        else if(distance>32 && packWalk(b,q,p,q.gateEntry)){
            if(!q.progress || (p-q.previous).Length()>20){q.progress=t+.55f;q.previous=p;}
            if(t<q.progress){
                steer(b,q.gateEntry,b->f_max_speed);
                return true;
            }
        }
        q.leg=1;q.progress=0;q.recheck=0;
    }
    // A freshly planted gate pack has priority until we reach cover.
    // Far from the blast, keep defending until the final escape window.
    if(q.gate && t<q.until-escapeLead(b) && hardShelter(blastSpot(q),standing(v),q.live)){
        q.armed=q.retreated=true;
        return finish(b,m);
    }
    return seekScreen(b,q);
}
inline bool sheltering(bot_t* b){
    const auto& q=packs[b-bots];
    const bool returning=q.live && q.level==gateTime::level && q.guard.player==b->pEdict &&
        q.guard.serial==b->pEdict->serialnumber && q.guard.team==b->current_team &&
        b->f_think_time<=q.expires;
    return (q.guard.mine(b) || returning) &&
        ((q.gate && !q.retreated) || !q.armed || b->f_think_time>=q.until-escapeLead(b));
}
// A death invalidates the old walk, not the physical hazard. Reacquire
// only our own confirmed charge in this level, never a nearby substitute.
inline bool recoverFuse(bot_t* b,Pack& q,Move& m){
    const auto& id=q.guard;
    if(!q.live || !id.player || id.player!=b->pEdict || id.player->serialnumber!=id.serial ||
       id.team!=b->current_team || q.level!=gateTime::level ||
       (id.spawn==b->last_spawn_time && q.graph==vulpineGraphRevision) ||
       b->pEdict->v.playerclass!=TFC_CLASS_DEMOMAN ||
       b->f_think_time<id.at || b->f_think_time>q.expires)return false;
    edict_t* e=nullptr;
    while((e=FIND_ENTITY_BY_CLASSNAME(e,"detpack")) && !FNullEnt(e)){
        if(e!=q.live)continue;
        q.guard.spawn=b->last_spawn_time;
        if(!fuseLive(b,q))return false;
        q.graph=vulpineGraphRevision;
        q.step=LeavePack;q.armed=true;q.leg=1;q.retreated=false;
        q.cover=q.avoid=q.node=q.rampVia=q.runTo=-1;
        q.recheck=q.progress=0;q.canal=false;
        m=Move{};m.player=b->pEdict;m.team=b->current_team;
        m.spawn=b->last_spawn_time;m.last=b->f_think_time;m.stage=usesDamLayout()?stageIndex():-1;
        b->branch_waypoint=-1;
        return true;
    }
    return false;
}
// Shared by B3, stock waypoints and other maps. This has to run before
// normal job arbitration, including flag chasing and area avoidance.
inline bool escapeDue(bot_t* b){
    const int n=int(b-bots);
    auto& q=packs[n];auto& m=state[n];auto& r=breachRequests[n];
    const float now=b->f_think_time;
    // Death can come after TFC creates the pack but before our next
    // command observes it. Never resume a set or issue +det5 on respawn.
    // Require explicit ownership in this narrow unconfirmed case.
    if(!q.guard.player && q.setting.player && q.step==HoldPack &&
       (m.mode!=Plant || q.setting.spawn!=b->last_spawn_time)){
        const auto prior=q.setting;
        q.setting={};
        if(q.level==gateTime::level && prior.player==b->pEdict &&
           prior.serial==b->pEdict->serialnumber && prior.team==b->current_team &&
           b->pEdict->v.playerclass==TFC_CLASS_DEMOMAN && now>=prior.at+2.7f &&
           now<prior.at+gateSetTime+q.fuse){
            auto* live=plantedPack(b,q);
            if(live && live->v.owner==b->pEdict){
                q.live=live;q.liveSerial=live->serialnumber;
                q.until=prior.at+gateSetTime+q.fuse;
                watchFuse(b,q);q.guard.spawn=prior.spawn;
                q.step=LeavePack;q.armed=true;
            }
        }
    }
    if(r.player){
        if(!r.mine(b) || now>r.at+6.f || q.guard.player)r={};
        else if(now>=r.at+1.5f){
            Pack probe{};
            probe.point=r.point;
            auto* e=plantedPack(b,probe);
            if(e && (!r.occupied || e->v.owner==r.player)){
                q=probe;q.placed=r.at;q.fuse=breachFuse;
                // A delayed sighting must not restart the countdown.
                q.until=std::min(now,r.at+gateSetTime)+q.fuse;
                q.live=e;q.liveSerial=e->serialnumber;
                q.step=LeavePack;
                watchFuse(b,q);
                r={};
                int j=BufferedJobIndex(b,JOB_DETPACK_WAYPOINT);
                if(j>=0 && b->job[j].phase==2)b->job[j].phase_timer=now-.1f;
            }
        }
    }
    if(!q.guard.player){
        // Keep the final walk and the plant together. A countdown can
        // change waypoint roles while the bot is turning at the door.
        const bool aligning=q.gate && q.step==SettlePack && now>=m.last && now-m.last<=1.f;
        const bool holding=q.step==HoldPack && (q.gate || now>=q.placed+2.7f);
        if(m.mode==Plant && (aligning || holding) &&
           m.player==b->pEdict && m.team==b->current_team && m.spawn==b->last_spawn_time &&
           b->pEdict->v.playerclass==TFC_CLASS_DEMOMAN){
            m.last=now;
            if(packRun(b,m))return true;
            if(q.gate && q.armed && prepareEscape(b,m,q))return packRun(b,m);
        }
        return false;
    }
    if((!q.guard.mine(b) || q.graph!=vulpineGraphRevision || q.level!=gateTime::level) && !recoverFuse(b,q,m)){
        q=Pack{};
        if(m.mode==Plant)m=Move{};
        return false;
    }
    if(q.armed && !prepareEscape(b,m,q))return false;
    if(m.mode!=Plant && m.player==b->pEdict && m.held)release(b,m);
    m.mode=Plant;m.last=now;m.limit=q.until+8.f;m.assisting=false;
    return packRun(b,m);
}
#include "vulpine_frag.h"
// The Spy needs a real sighting or a teammate's normal FoXBot report.
// Prefer genuine cover that hides both the body and head but still
// leaves a ballistic path. An active enemy disguise is the fallback.
struct Ambush {
    edict_t* target=nullptr;
    int serial=0,via=-1;
    Vector point{0,0,0},post{0,0,0},escape{0,0,0},aim{0,0,0};
    float scan=0,release=0,tried=0,progress=0,remaining=1e9f;
    float prime=0;
    Vector eye{0,0,0};
};
inline Ambush ambush[32]{};
inline bool liveTarget(const bot_t* b,const edict_t* e){
    return hostileGun(b,e);
}
inline bool undercover(bot_t* b){
    // The enemy colour can arrive while the disguise job is off the
    // active job stack. Waiting for that job again can waste the whole disguise.
    return b->disguise_state!=DISGUISE_NONE && UTIL_GetTeamColor(b->pEdict)==1-b->current_team;
}
inline bool screened(Vector origin,Vector gun){
    return !clear(gun,origin) && !clear(gun,origin+Vector(0,0,28));
}
#include "vulpine_ambush.h"
inline bool spyRun(bot_t* b,Move& m,Ambush& q){
    auto& v=b->pEdict->v;const float now=b->f_think_time;
    const bool valid=liveTarget(b,q.target) && q.target->serialnumber==q.serial;
    // Cancel the approach, never abandon a live fuse or the escape from it.
    if(m.mode==SpyApproach && !m.held && (spyFinish(b) || (valid && pendingThrow(b,q.target))))return finish(b,m);
    if(!valid && b->lastEnemySentryGun==q.target)b->lastEnemySentryGun=nullptr;
    if(botdontshoot || b->bot_has_flag || v.playerclass!=TFC_CLASS_SPY || b->nadePrimed ||
       v.waterlevel || now>=m.limit || (!valid && m.mode==SpyApproach))return finish(b,m);
    b->f_pause_time=0;b->f_dontEvadeTime=now+.25f;
    b->f_bunnyHopTime=now+.32f;b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
    v.button&=~(IN_ATTACK|IN_ATTACK2|IN_JUMP);
    if(m.mode==SpyEscape){
        Vector d=q.escape-v.origin;d.z=0;
        if(d.Length2D()<20 || footing(b,d.Normalize(),32)<30)return finish(b,m);
        steer(b,q.escape,b->f_max_speed);return true;
    }
    if(m.mode==SpyApproach){
        if(b->grenades[PrimaryGrenade]<=0 || BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0)return finish(b,m);
        const Vector here=standing(v);
        const float d=(q.post-here).Length2D();
        bool local=d<130 && firingWalk(b,here,q.post);
        if(d>10 || std::fabs(q.post.z-here.z)>22){
            const bool transit=!local && indexOK(q.via) && b->current_wp!=q.via;
            float remaining=transit && indexOK(b->current_wp)?
                WaypointDistanceFromTo(b->current_wp,q.via,m.team)+(wp(b->current_wp)-here).Length():d;
            if(remaining+12<q.remaining){q.remaining=remaining;q.progress=now;}
            if(now>q.progress+2.1f){q.tried=now;q.scan=now+.1f;return finish(b,m);}
            if(transit){
                if(!go(b,q.via))return finish(b,m);
            }else{
                if(!local && !firingWalk(b,here,q.post))return finish(b,m);
                q.via=-1;
                steer(b,q.post,std::min(b->f_max_speed,4*d));
            }
            return true;
        }
        if(!grounded(b))return true;
        if(!screened(v.origin,q.point) && !undercover(b))return finish(b,m);
        Toss shot;
        if(!lobAtGun(b,q.target,v.origin+v.view_ofs,q.point,176,shot,true)){
            q.tried=now;return finish(b,m);
        }
        BotSetFacing(b,shot.aim);
        if(!linedUp(b,shot.aim,.9994f))return true;
        q.aim=shot.aim;q.release=now+4.f-shot.release;q.prime=now;q.eye=v.origin+v.view_ofs;
        m.held=1;m.mode=SpyThrow;m.limit=now+3.73f;
        startVolley(b,q.target);
        FakeClientCommand(b->pEdict,"+gren1","102",nullptr);
        return true;
    }
    const Vector eye=v.origin+v.view_ofs;
    Toss correction;
    const bool safe=valid && lobAtGun(b,q.target,eye,q.point,176,correction,true) &&
        now<=q.prime+4.f-correction.release+.16f;
    if(safe){
        q.aim=correction.aim;q.release=q.prime+4.f-correction.release;q.eye=eye;
        moveSpyThrow(b,q.target,q.point,q.prime);
    }else if(valid && now+.38f<q.release){
        // Use the covered mark to recover a momentarily blocked lane.
        if(firingWalk(b,standing(v),q.post))walkTo(b,q.post,true);
        return true;
    }else if(spareArc(b,q.point,176,correction))q.aim=correction.aim;
    else return true; // the live fuse still has the hard deadline above
    BotSetFacing(b,q.aim);
    if(!linedUp(b,q.aim,safe?.9998f:.985f))return true;
    if(safe && now<q.release && (screened(v.origin,q.point) || undercover(b)) &&
       b->f_injured_time+.14f<now)return true;
    if(safe)expectFrag(b);
    release(b,m);
    q.tried=now;q.scan=now+.85f;m.mode=SpyEscape;m.limit=now+.8f;
    if((q.escape-v.origin).Length2D()<24){
        Vector away=v.origin-q.point;away.z=0;away=away.Normalize();
        Vector flank(-away.y,away.x,0);
        float best=0;
        for(Vector d:{away,flank,flank*(-1.f)}){
            float length=footing(b,d,145);
            if(length<40)continue;
            Vector p=v.origin+d*length;
            float score=length+(screened(p,q.point)?335.f:0.f);
            if(score>best){best=score;q.escape=p;}
        }
    }
    return true;
}
#include "vulpine_launch.h"
#include "vulpine_handoff.h"
#include "vulpine_spacing.h"
#include "vulpine_teamplay.h"
inline bool drive(bot_t* b) {
    if(!usesDamLayout()) return false;
    sampleFrag(b);
    Move& m=state[b-bots];
    int stage=stageIndex();
    const float now=b->f_think_time;
    if(m.player!=b->pEdict || m.spawn!=b->last_spawn_time || m.stage!=stage ||
        m.team!=b->current_team || now<m.last || now>m.last+1.f) {
        if(m.player==b->pEdict) release(b,m);
        if(!packs[b-bots].guard.player)packs[b-bots]=Pack{};
        ambush[b-bots]=Ambush{};
        m=Move{}; m.player=b->pEdict;m.spawn=b->last_spawn_time;m.stage=stage;m.team=b->current_team;
    }
    m.last=now;m.assisting=false;
    if(stage<0 || (m.team!=0 && m.team!=1)) return false;
    checkGateAssignment(b,m);
    if(m.mode==Plant && packs[b-bots].gate)return packRun(b,m);
    if(m.mode==Free && (chaseCorner(b)||openingFight(b)))return true;
    if(b->sentryThrow.gun)return b->bot_has_flag && runFlag(b,m);
    if(m.mode==SpyPickupJump)return spyRunway(b,m);
    if(m.mode==Free && spyRunway(b,m))return true;
    if(m.mode==Free && !b->bot_has_flag && b->pEdict->v.playerclass==TFC_CLASS_SPY)
        planAmbush(b,m,ambush[b-bots]);
    if(m.mode==SpyApproach || m.mode==SpyThrow || m.mode==SpyEscape)
        return spyRun(b,m,ambush[b-bots]);
    if((b->bot_has_flag || spyFinish(b)) && (m.mode==Resupply || m.mode==Plant)){
        release(b,m);m.mode=Free;m.routePicked=false;m.tryLane=0;
    }
    if(m.mode==Free && ((m.rolledUntil>now && !b->bot_has_flag) ||
       (requested(b) && !b->bot_has_flag && !gateClaim(b))))return false;
    if(m.mode==Free) {
        if(!b->bot_has_flag){m.routePicked=false;m.laneVia=m.laneExit=-1;m.tryLane=0;}
        if(m.mode==Free && teamPlay(b,stage,stage+3)){m.assisting=true;return true;}
        if(!b->bot_has_flag && !b->current_team && !requested(b) && !escapeDue(b) &&
           relieveCap(b,bluePad()))return true;
        if(objectivePlay(b))return true;
        followFlag(b);
        // The first volunteer can also be the only demolition bot.
        // Complete the canal breach before committing any launch shots.
        if(m.team || (stage==0 && (boostTeam.demo!=b ||
           (boostTeam.ready<0 && !CountPipebombs(b)))))planPack(b,m);
        if(m.mode==Plant && boostTeam.demo==b)releasePair(boostTeam,now);
        if(m.mode==Free && intercept(b))return true;
        if(m.mode==Free && !(b->bot_has_flag && !m.team &&
           (wp(m.stage+3)-b->pEdict->v.origin).Length2D()<1450))branch(b,m);
        if(m.mode==Free && (b->bot_has_flag || !attackWindow(b,stage)))getConc(b,m);
        if(m.mode==Free){
            const bool ready=now>=m.cooldown;
            planJump(b,m);
            // Try the measured dam shortcuts first.
            if(ready && m.mode==Free && !b->bot_has_flag && now-b->last_spawn_time>.35f &&
               BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)<0 && BufferedJobIndex(b,JOB_BIN_GRENADE)<0 &&
               BufferedJobIndex(b,JOB_GET_UNSTUCK)<0 && BufferedJobIndex(b,JOB_PUSH_BUTTON)<0 &&
               (!m.team || b->pEdict->v.playerclass==TFC_CLASS_SOLDIER))
                routeLaunch(b,m,indexOK(b->branch_waypoint)?b->branch_waypoint:m.team?b->goto_wp:stage+3);
        }
    }
    if(m.mode==Free)return b->bot_has_flag?runFlag(b,m):(fieldRepair(b) || destroyExit(b));
    if(m.mode==Plant)return packRun(b,m);
    if(m.mode==Resupply)return resupply(b,m);
    b->f_bunnyHopTime=now+.4f;
    if(m.mode==Tunnel) return service(b,m);
    if(takingRoute(m.mode)) return ride(b,m);
    return jumpRun(b,m);
}
#include "vulpine_react.h"
#include "vulpine_universal.h"
#include "vulpine_dust_ladder.h"
#include "vulpine_sentry_throw.h"
#include "vulpine_shore.h"
#include "vulpine_reload.h"
#include "vulpine_sentry_response.h"
#include "vulpine_ammo_supply.h"
} // namespace vulpine::ai
#endif
