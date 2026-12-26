// Modified for Vulpine on 2026-12-25.
// Modified for Vulpine on 2026-12-24.
// Modified for Vulpine on 2026-12-19.
// SPDX-License-Identifier: GPL-2.0-or-later
// Vulpine attack and defense tactics based on FoXBot.
// Requires the existing bot, waypoint and SDK declarations.
#ifndef VULPINE_TACTICS_H
#define VULPINE_TACTICS_H
#include "bot_job_functions.h"
#include "bot_job_think.h"
#include "bot_navigate.h"
#include "bot_weapons.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <climits>

extern bot_t bots[32];
extern WAYPOINT waypoints[MAX_WAYPOINTS];
extern PATH* paths[MAX_WAYPOINTS];
extern int num_waypoints;
extern bot_weapon_t weapon_defs[MAX_WEAPONS];

extern bool botdontshoot,botdontmove;
#include "vulpine_intake.h"
#include "vulpine_gate_clock.h"
#include "vulpine_pickups.h"
#include "vulpine_profile.h"
#include "vulpine_build_reply.h"
#define VULPINE_POSTS_3
namespace vulpine::ai {
inline float turnDistance(float current,float ideal){
    return std::fabs(std::remainder(ideal-current,360.f));
}
#include "vulpine_cannon.h"
inline bool usesDamLayout() {
    return gpGlobals && gpGlobals->pStringBase &&
        std::strcmp(STRING(gpGlobals->mapname), VULPINE_DAM_MAP) == 0 &&
        num_waypoints==916 && waypoints[913].origin.y==-2344 && waypoints[915].origin.y==2984 && std::fabs(waypoints[709].origin.x+118.6f)<.2f &&
        (waypoints[709].flags & (W_FL_TFC_SENTRY|W_FL_TFC_SENTRY_180))==W_FL_TFC_SENTRY &&
        (waypoints[879].flags&W_FL_TFC_SENTRY) && (waypoints[912].flags&W_FL_AIMING);
}
#include "vulpine_staging.h"
inline bool tactics(const bot_t* b){return usesDamLayout() || vulpine::profiles::active(b);}
inline bool red(const bot_t* b) { return b->current_team==1 && usesDamLayout(); }
inline bool lowDefender(const bot_t* b){
    return b->current_team==1 && b->pEdict->v.playerclass==TFC_CLASS_DEMOMAN;
}
// Apply only at a settled post or a protected waiting point. Travel,
// ladder dismounts and detpack setting retain their own controls.
inline void duckInCover(bot_t* b){
    auto& v=b->pEdict->v;
    if(!lowDefender(b) || v.movetype==MOVETYPE_FLY || v.waterlevel>=2)return;
    v.button=(v.button&~IN_JUMP)|IN_DUCK;
    b->f_duck_time=b->f_think_time+.2f;
}
inline bool indexOK(int i) { return i >= 0 && i < num_waypoints; }
#include "vulpine_takeoff.h"

// Both waypoint jobs and live trajectory planning spend the same rockets.
// Keep the last actual launch across route changes, job interrupts, and captures.
struct RocketLeg {
    const edict_t* player=nullptr;
    int team=-1;
    float spawn=0,shot=0,landed=-1;
    Vector start{},forward{};
};
inline RocketLeg lastRocket[32]{};
inline void recordRocket(const bot_t* b,Vector start,Vector goal){
    Vector forward=goal-start;forward.z=0;
    lastRocket[b-bots]={b->pEdict,b->current_team,b->last_spawn_time,b->f_think_time,-1,start,forward};
}
inline void observeRocket(const bot_t* b){
    auto& leg=lastRocket[b-bots];
    if(!leg.player)return;
    const float age=b->f_think_time-leg.shot;
    if(leg.player!=b->pEdict || leg.spawn!=b->last_spawn_time || leg.team!=b->current_team ||
       age<0 || age>=12.f){leg={};return;}
    if(leg.landed<0 && age>.16f && (b->pEdict->v.flags&FL_ONGROUND)){
        leg.landed=b->f_think_time;
        Vector actual=b->pEdict->v.origin-leg.start;actual.z=0;
        if(actual.Length2D()>100)leg.forward=actual;
    }
}
inline bool rocketAllowed(const bot_t* b,int id){
    if(!indexOK(id))return false;
    observeRocket(b);
    const auto& leg=lastRocket[b-bots];
    if(!leg.player)return true;
    const float now=b->f_think_time;
    if(now-leg.shot<3.f || (leg.landed>=0 && now-leg.landed<2.f) ||
       (leg.landed<0 && !(b->pEdict->v.flags&FL_ONGROUND)))return false;
    Vector goal=waypoints[id].origin,delta=goal-b->pEdict->v.origin;
    delta.z=0;
    // Reject a return to the takeoff area or a turn of more than 110
    // degrees, even after the bot picks up a different navigation order.
    return (goal-leg.start).Length2D()>165 &&
           DotProduct(delta,leg.forward)>=-.342f*delta.Length2D()*leg.forward.Length2D();
}

// Use the stage selected by the existing attack/defend script. Do not
// guess the active objective from spawn proximity or hidden goal entities.
inline int active(int flag) {
    int found = -1;
    for (int i=0; i<num_waypoints; ++i) {
        if (!(waypoints[i].flags & flag) || (waypoints[i].flags & W_FL_DELETED)
                || !WaypointAvailable(i,0)) continue;
        if (found >= 0) return -1;
        found=i;
    }
    return found;
}
// The original detpack job can disappear from the queue before setup
// finishes. Keep the request separate until the game confirms a pack.
struct PackRequest {
    edict_t* player=nullptr;
    int serial=0,team=-1;
    float spawn=0,at=0;
    Vector point{0,0,0};
    bool occupied=false;
    bool mine(const bot_t* b) const {
        return player && player==b->pEdict && player->serialnumber==serial &&
            b->last_spawn_time==spawn && b->current_team==team &&
            player->v.playerclass==TFC_CLASS_DEMOMAN && b->f_think_time>=at;
    }
};
// Route-clearing and sealing jobs use the short detpack on both teams.
constexpr int breachFuse=5;
inline PackRequest breachRequests[32]{};
inline void markBreach(bot_t* b){
    auto& r=breachRequests[b-bots];
    r={b->pEdict,b->pEdict->serialnumber,b->current_team,b->last_spawn_time,
       b->f_think_time,b->pEdict->v.origin,false};
    edict_t* e=nullptr;
    while((e=FIND_ENTITY_BY_CLASSNAME(e,"detpack")) && !FNullEnt(e))
        if(!e->free && !(e->v.flags&FL_KILLME) && (e->v.origin-r.point).Length()<96)r.occupied=true;
}
inline bool clear(const Vector& a, const Vector& b) {
    TraceResult t{};
    UTIL_TraceLine(a,b,ignore_monsters,nullptr,&t);
    return !t.fStartSolid && !t.fAllSolid && t.flFraction >= 1.0f;
}
#include "vulpine_traffic.h"
inline bool screenedRay(Vector source,Vector target,edict_t* ignore=nullptr,float wallRange=0){
    TraceResult tr{};
    UTIL_TraceLine(source,target,ignore_monsters,ignore,&tr);
    if(tr.fAllSolid || tr.fStartSolid || tr.flFraction<=.001f || tr.flFraction>=.999f)return false;
    if(wallRange>0 && (std::fabs(tr.vecPlaneNormal.z)>.55f ||
       (target-source).Length()*tr.flFraction>wallRange))return false;
    // A door, an Engineer's building, or a breakable is temporary.
    // The engine reports the world as edict zero. Replays use no entity.
    if(!tr.pHit || FNullEnt(tr.pHit))return true;
    const auto& v=tr.pHit->v;
    if(tr.pHit->free || v.flags&FL_KILLME || !v.classname)return false;
    const char* name=STRING(v.classname);
    return !std::strcmp(name,"worldspawn") ||
           (!std::strcmp(name,"func_wall") && v.solid==SOLID_BSP && v.velocity.Length()<1);
}
inline bool normal(int i) {
    constexpr int reject=W_FL_AIMING|W_FL_LADDER|W_FL_LIFT|W_FL_CROUCH|
        W_FL_JUMP|W_FL_TFC_JUMP|W_FL_TFC_SENTRY|W_FL_SNIPER|W_FL_TFC_FLAG|
        W_FL_TFC_FLAG_GOAL|W_FL_TFC_TELEPORTER_ENTRANCE|W_FL_TFC_TELEPORTER_EXIT|
        W_FL_HEALTH|W_FL_ARMOR|W_FL_AMMO|W_FL_PATHCHECK|W_FL_TFC_DETPACK_SEAL|
        W_FL_TFC_DETPACK_CLEAR|W_FL_TFC_PIPETRAP;
    return waypoints[i].flags >= 0 && !(waypoints[i].flags & reject);
}
inline bool route(int start,int end,int team) {
    if (!indexOK(start) || !indexOK(end) || !WaypointAvailable(end,team)) return false;
    // The cached shortest route may cross an inactive stage.
    for(int steps=0,limit=(VulpineAutomatic() || VulpineRelayStage()>=0)?num_waypoints:96; steps<limit && start!=end; ++steps) {
        int next=WaypointRouteFromTo(start,end,team);
        if(!indexOK(next) || next==start || (!WaypointAvailable(next,team) &&
           !(next!=end && VulpinePastPost(next,team))))return false;
        start=next;
    }
    return start==end;
}
// The dam map associates impulses 300..302 with its three flag homes,
// which the waypoint file places at indices 0..2.
inline bool stageFlag(const edict_t* f) {
    if(!f || f->v.impulse<300 || f->v.impulse>302) return false;
    const int home=f->v.impulse-300;
    return indexOK(home) && (waypoints[home].flags&W_FL_TFC_FLAG) && WaypointAvailable(home,0);
}
inline bool spyExposed(const bot_t* b,const Vector& flag);
#include "vulpine_objective.h"
inline bool support(const bot_t* b){
    if(!b->pEdict || b->current_team!=0 || b->bot_has_flag || !blueObjective(b) || recoveryOwner(b))return false;
    int c=b->pEdict->v.playerclass;
    return c==TFC_CLASS_ENGINEER || c==TFC_CLASS_SNIPER;
}
inline bool spyYields(const bot_t* b,const Vector& target){
    if(spyExposed(b,target))return true;
    if(!b->pEdict || b->current_team || b->bot_has_flag ||
       b->pEdict->v.playerclass!=TFC_CLASS_SPY || !vulpine::profiles::active(b) ||
       vulpine::profiles::map.kind!=vulpine::profiles::Capture)return false;
    for(const auto& o:bots){
        if(!o.is_used || &o==b || !o.pEdict || o.pEdict->free || o.current_team ||
           o.bot_has_flag || o.nadePrimed || o.pEdict->v.health<=0 || o.pEdict->v.deadflag!=DEAD_NO ||
           specialist(&o) || o.pEdict->v.playerclass==TFC_CLASS_SPY ||
           o.pEdict->v.playerclass==TFC_CLASS_CIVILIAN)continue;
        const auto& v=o.pEdict->v;
        if((v.origin-target).Length()<720 && clear(v.origin+v.view_ofs,target+Vector(0,0,8)))return true;
    }
    return false;
}
inline bool leaveHomeFlag(const bot_t* b,const edict_t* f){
    if(f && !f->free && spyYields(b,f->v.origin))return true;
    if(!b->current_team && blueObjective(b))return !recoveryOwner(b) || f!=duty.item;
    if(b->pEdict && specialist(b) && !b->bot_has_flag && f && !f->free &&
       vulpine::profiles::active(b) && vulpine::profiles::map.kind==vulpine::profiles::Capture)
        return !lastResort(b,f);
    if(!support(b) || !stageFlag(f))return false;
    const Vector home=waypoints[f->v.impulse-300].origin;
    return (f->v.origin-home).Length()<420 || (b->pEdict->v.origin-home).Length()<320;
}
inline bool liveDrop(const job_struct& j) {
    auto* f=j.object;
    return f && !FNullEnt(f) && !f->free && stageFlag(f) && !f->v.owner && !(f->v.effects & EF_NODRAW)
        && (f->v.origin-j.origin).Length()<36.0f;
}
inline bool valid(const bot_t* b,const job_struct& j) {
    return b->mission==ROLE_DEFENDER && !b->bot_has_flag && liveDrop(j)
        && j.f_bufferedTime >= b->f_killed_time && b->f_think_time < j.f_bufferedTime+32.0f
        && indexOK(j.waypoint) && WaypointAvailable(j.waypoint,1)
        && (b->current_wp==j.waypoint || WaypointRouteFromTo(b->current_wp,j.waypoint,1)>=0);
}

struct Choice {
    int stand=-1, lane=-1;
    float score=-1.0e8f;
    bool cover=false;
};
// Estimate a likely re-entry point from the Blue team's static travel
// distances. This never reads an unseen player's position.
inline int entry(int home,const Vector& drop) {
    int nearest=-1;
    float best=256.0f;
    for(int i=0;i<num_waypoints;++i) {
        if(!normal(i)||!WaypointAvailable(i,0)) continue;
        const float d=(waypoints[i].origin-drop).Length();
        if(d<best && WaypointDistanceFromTo(home,i,0)>=0){ nearest=i;best=d; }
    }
    if(nearest<0) return -1;
    const int prior=WaypointDistanceFromTo(home,nearest,0);
    int bestWP=-1;
    best=1.0e8f;
    for(int i=0;i<num_waypoints;++i) {
        if(!normal(i)||!WaypointAvailable(i,0)) continue;
        const int r=WaypointDistanceFromTo(i,nearest,0);
        if(r<160||r>590) continue;
        const int progress=WaypointDistanceFromTo(home,i,0);
        if(progress<0||progress+110>prior||progress+r>prior+180) continue;
        const float s=std::fabs(float(r)-320.0f)+float(progress+r-prior);
        if(s<best && route(i,nearest,0)){bestWP=i;best=s;}
    }
    return bestWP;
}
// Pick an offset viewing angle rather than walking onto the flag.
// Limit expensive traces to a short list. Do this only on assignment.
inline Choice choose(int start, const Vector& drop, int home, int cap,
                     int partner, bool demo) {
    Choice best;
    if(!indexOK(start)||!indexOK(home)||!indexOK(cap)) return best;
    const int lane=entry(home,drop);
    struct Potential { int id; float score; };
    Potential list[20];
    int count=0;
    for(int i=0;i<num_waypoints;++i) {
        if(!normal(i)||!WaypointAvailable(i,1)) continue;
        const Vector p=waypoints[i].origin;
        const Vector v=p-drop;
        const float range=v.Length2D();
        if(range<(demo?190:140) || range>(demo?455:760) || v.z < -96 || v.z>225) continue;
        const int travel=WaypointDistanceFromTo(start,i,1);
        if(travel<0||travel>(demo?5600:1350)||!route(start,i,1)) continue;
        float s=0.38f*std::clamp(v.z-24.0f,-80.0f,116.0f)
            -0.075f*std::fabs(range-(demo?275.0f:410.0f))-0.042f*float(travel);
        if(indexOK(partner)) {
            const Vector mate=waypoints[partner].origin;
            if((mate-p).Length2D()<210) continue;
            const float dot=DotProduct((mate-drop).Normalize(),v.Normalize());
            if(dot>0.78f) continue;
            s+=30.0f*(1.0f-dot);
        }
        if(waypoints[i].flags&W_FL_TFC_PL_DEFEND) s+=7;
        int rank=count;
        while(rank>0 && list[rank-1].score<s) --rank;
        if(rank>=20) continue;
        if(count<20) ++count;
        for(int j=count-1;j>rank;--j) list[j]=list[j-1];
        list[rank]={i,s};
    }
    for(int n=0;n<count;++n) {
        const int i=list[n].id;
        const Vector p=waypoints[i].origin, eye=p+Vector(0,0,demo?-6:26);
        if(POINT_CONTENTS(p)!=CONTENTS_EMPTY || !clear(eye,drop+Vector(0,0,12))
           || !clear(p+Vector(0,0,10),drop+Vector(0,0,6))) continue;
        const Vector v=drop-p;
        const Vector side=Vector(-v.y,v.x,0).Normalize()*92.0f;
        const bool cover=!clear(eye,eye+side)||!clear(eye,eye-side);
        bool facing=false;
        if(indexOK(lane)) {
            const Vector point=waypoints[lane].origin+Vector(0,0,10);
            facing=DotProduct(v.Normalize(),(point-eye).Normalize())>0.30f && clear(eye,point);
        }
        const bool capView=(p-waypoints[cap].origin).Length()<850 &&
            clear(eye,waypoints[cap].origin+Vector(0,0,6));
        float score=list[n].score+(cover?42:0)+(facing?46:0)+(capView?18:0);
        if(demo){
            // Test intervening geometry along the approach, never hidden players.
            // Reward a small firing lane to the ring with cover on either side.
            score=list[n].score+(cover?61:0)-.14f*std::fabs(v.Length2D()-290);
            Vector prev=drop;
            int at=indexOK(lane)?lane:home;
            for(int k=0;k<8 && indexOK(at);k++){
                Vector sample=waypoints[at].origin+Vector(0,0,23);
                if((sample-prev).Length2D()>125){
                    if(clear(eye,sample))score-=19;
                    prev=sample;
                }
                if(at==home)break;
                at=WaypointRouteFromTo(at,home,0);
            }
            if(!clear(eye,drop+Vector(0,0,3)))score-=24;
        }
        if(score>best.score) best={i,facing?lane:-1,score,cover};
    }
    return best;
}
inline bool capTaken(const bot_t* me) {
    for(auto& other:bots) {
        if(&other==me||!other.is_used||other.current_team!=1||
           !other.pEdict||other.pEdict->v.health<=0) continue;
        const int j=BufferedJobIndex(&other,JOB_PIPETRAP);
        if(j>=0 && WaypointAvailable(other.job[j].waypoint,1)
           && BufferedJobIndex(&other,JOB_DEFEND_FLAG)<0) return true;
    }
    return false;
}
struct Report {edict_t* flag=nullptr; Vector drop{0,0,0};float time=-1;int serial=0;};
inline Report lastDrop{};
inline bool pipeEmpty(const bot_t* b){
    if(b->current_weapon.iId==TF_WEAPON_PL && b->current_weapon.iClip>0)return false;
    const int a=weapon_defs[TF_WEAPON_PL].iAmmo1;
    return a<0 || a>=MAX_AMMO_SLOTS || b->m_rgAmmo[a]<=0;
}
inline bool canRelieve(const bot_t* b,const bot_t* other,Vector drop);
// First-hand observation or a short-lived sighting by another defender.
inline bool observe(bot_t* b, edict_t* f,bool relay=false) {
    if(!red(b)) return false;
    if(!f || f->free || !stageFlag(f) || f->v.owner || (f->v.effects&EF_NODRAW) ||
       b->mission!=ROLE_DEFENDER || b->bot_has_flag || !indexOK(b->current_wp)) return true;
    const int cls=b->pEdict->v.playerclass;
    const bool demo=cls==TFC_CLASS_DEMOMAN;
    if(!demo&&cls!=TFC_CLASS_SOLDIER&&cls!=TFC_CLASS_HWGUY&&cls!=TFC_CLASS_PYRO) return true;
    int prev=BufferedJobIndex(b,JOB_DEFEND_FLAG);
    if(prev>=0 && !demo)return true;
    const int home=active(W_FL_TFC_FLAG), cap=active(W_FL_TFC_FLAG_GOAL);
    if(home<0||cap<0) return true;
    const Vector drop=f->v.origin;
    if((drop-waypoints[home].origin).Length()<112) return true;
    if(!relay)lastDrop={f,drop,b->f_think_time,f->serialnumber};
    if(prev>=0){
        auto& old=b->job[prev];
        if(old.object==f && valid(b,old) && (old.origin-drop).Length()<20){
            old.origin=drop;old.f_bufferedTime=b->f_think_time;return true;
        }
    }
    // The first available Demo takes the live drop, even if he was
    // guarding the pad alone. Leave any other Demo free to backfill.
    int partner=-1;
    job_struct* replaceGuard=nullptr;
    for(auto& other:bots) {
        if(&other==b||!other.is_used||other.current_team!=1||!other.pEdict||
           other.pEdict->v.health<=0) continue;
        const int k=BufferedJobIndex(&other,JOB_DEFEND_FLAG);
        if(k<0||other.job[k].object!=f||!valid(&other,other.job[k])) continue;
        if(!demo && partner>=0)return true;
        if(demo && other.pEdict->v.playerclass==TFC_CLASS_DEMOMAN){
            if(!canRelieve(b,&other,drop))return true;
            replaceGuard=&other.job[k];continue;
        }
        partner=other.job[k].waypoint;
    }
    Choice c=choose(b->current_wp,drop,home,cap,partner,demo);
    if(demo && c.stand<0 && partner>=0)c=choose(b->current_wp,drop,home,cap,-1,true);
    // A close reachable drop can still be covered when no long throw
    // exists. In particular this happens at the crest of a slope.
    if(demo && c.stand<0){
        float best=305;
        for(int i=0;i<num_waypoints;i++){
            if(!normal(i) || !WaypointAvailable(i,1))continue;
            Vector delta=waypoints[i].origin-drop;
            float distance=delta.Length2D();
            if(distance>=best || std::fabs(delta.z)>91 ||
               !route(b->current_wp,i,1) || !clear(waypoints[i].origin,drop+Vector(0,0,10)))continue;
            c.stand=i;best=distance;
        }
    }
    if(c.stand<0) {
        if(!demo)BlacklistJob(b,JOB_DEFEND_FLAG,2.0f);
        return true;
    }
    auto* j=prev>=0?&b->job[prev]:InitialiseNewJob(b,JOB_DEFEND_FLAG);
    if(!j)return true;
    if(prev>=0){
        j->phase=0;j->phase_timer=0;j->f_bufferedTime=b->f_think_time;
        j->priority=805;b->branch_waypoint=-1;
    }
    j->object=f; j->origin=drop; j->waypoint=c.stand; j->waypointTwo=c.lane;
    if(prev<0 && !SubmitNewJob(b,JOB_DEFEND_FLAG,j))return true;
    if(replaceGuard)replaceGuard->object=nullptr;
    return true;
}

// Fusion of the stock pipe job and B3 objective observations. Inputs only.
// The real TFC entities, not a count of attack commands, establish coverage.
constexpr float triggerRadius=72.f;
#include "vulpine_pipe_range.h"
constexpr float ringRadius=16.f;
constexpr float keepRadius=32.f;
constexpr int pipeLimit=8;
// Eight available shots and sectors. Five confirmed close landings are
// sufficient to guard a flag, even if the rest are still in flight.
constexpr int protectedFlag=5;
inline bool trapReady(int close,int budget,bool flag){
    return close>=(flag && budget==pipeLimit?protectedFlag:budget);
}
struct AirbornePipe {
    const edict_t* mine=nullptr;
    int serial=0,sector=0;
    float fired=0;
};
struct Trap {
    // A short-lived glimpse belongs to this trap and this player life.
    struct Glimpse {
        const edict_t* who=nullptr;
        int serial=0;
        float time=-1;
        Vector at{0,0,0},velocity{0,0,0},mark{0,0,0};
    };
    std::array<Glimpse,32> seen{};
    AirbornePipe flying[pipeLimit]{};
    bool volley=false;
    Vector station{0,0,0};
    int sector=0;
    PipeRange shot{};
    edict_t *player=nullptr, *flag=nullptr;
    float spawn=0, refreshed=0, nextScan=0, nextDet=0, nextShot=0;
    int stage=-1;
    bool drop=false;
    Vector base{0,0,0},desired{0,0,0};
    float corrected=0,shotAt=-1,selectAt=0;
    const edict_t* previous[pipeLimit]{};
    int serial[pipeLimit]{}, before=0;
    Vector axis{0,0,0};
    float lateral=0;
    int misses=0,failed=0;
    bool pad=false,launch=false,ctf=false,sideBank=false;
    bool full=false,intercept=false;
};
inline Trap traps[32]{};
inline bool linedUp(const bot_t* b,Vector point,float threshold) {
    const auto& v=b->pEdict->v;
    Vector f;
    UTIL_MakeVectorsPrivate(v.v_angle,f,nullptr,nullptr);
    return DotProduct(f,(point-v.origin-v.view_ofs).Normalize())>threshold;
}
// Only the roaming Demo cuts off a visible carrier. The cap guard
// remains available for a pass, a missed interception or a second wave.
struct Cutoff {
    edict_t *player=nullptr,*runner=nullptr;
    Vector mark{0,0,0},route{0,0,0};
    float spawn=0,seen=-1,planAt=0;int post=-1,stage=-1;
};
inline Cutoff cuts[32]{};
inline void updateCutoff(bot_t* b,edict_t* runner,int home){
    auto& c=cuts[b-bots];auto& v=b->pEdict->v;
    const float now=b->f_think_time;
    if(BufferedJobIndex(b,JOB_PIPETRAP)>=0 || runner!=b->enemy.ptr || !runner ||
       runner->free || runner->v.health<=0 || runner->v.team!=1 ||
       b->enemy.f_lastSeen+.32f<now || !indexOK(b->current_wp) || !indexOK(home+3) ||
       !(runner->v.flags&FL_ONGROUND) || runner->v.waterlevel ||
       (runner->v.origin-v.origin).Length()>985 ||
       !clear(v.origin+v.view_ofs,runner->v.origin))return;
    Vector lead=runner->v.velocity;lead.z=0;
    if(lead.Length()>360)lead=lead.Normalize()*360;
    Vector mark=runner->v.origin+lead*.48f;
    if(!clear(runner->v.origin,mark))mark=runner->v.origin;
    mark.z-=runner->v.flags&FL_DUCKING?10.f:26.f;
    if(!clear(v.origin+v.view_ofs,mark+Vector(0,0,8)))return;
    if(c.player!=b->pEdict || c.spawn!=b->last_spawn_time || c.stage!=home ||
       c.runner!=runner || c.seen>now || c.seen+.5f<now)c=Cutoff{};
    if(now>=c.planAt || (c.mark-mark).Length()>205){
        c.post=choose(b->current_wp,mark,home,home+3,-1,true).stand;
        c.planAt=now+.55f;
    }
    c.seen=now;c.player=b->pEdict;c.runner=runner;c.spawn=b->last_spawn_time;
    c.stage=home;c.mark=mark;c.route=runner->v.origin;
}
// A carrier can only be tracked using a live sightline. Recheck the next
// drop promptly, even when an older guard assignment is still buffered.
inline void followFlag(bot_t* b){
    if(!red(b) || b->pEdict->v.playerclass!=TFC_CLASS_DEMOMAN || b->bot_has_flag ||
       b->mission!=ROLE_DEFENDER || !indexOK(b->current_wp))return;
    static float next[32]{};
    float& tick=next[b-bots];float t=b->f_think_time;
    if(t<tick && tick-t<.18f)return;
    tick=t+.16f;
    Vector eye=b->pEdict->v.origin+b->pEdict->v.view_ofs;
    edict_t* f=nullptr;
    while((f=FIND_ENTITY_BY_CLASSNAME(f,"item_tfgoal"))&&!FNullEnt(f)){
        if(f->free || !stageFlag(f))continue;
        if(f->v.owner){
            updateCutoff(b,f->v.owner,f->v.impulse-300);
            return;
        }
        cuts[b-bots]=Cutoff{};
        if(f->v.effects&EF_NODRAW)return;
        Vector target=f->v.origin+Vector(0,0,9);
        bool seen=(target-eye).Length()<1500 && clear(eye,target) &&
                  ((target-eye).Length()<320 || linedUp(b,target,.34f));
        bool team=lastDrop.flag==f && lastDrop.serial==f->serialnumber &&
                  (lastDrop.drop-f->v.origin).Length()<18 && t>=lastDrop.time && t-lastDrop.time<1.2f;
        if(seen || team)observe(b,f,!seen);
        return;
    }
}
inline bool watching(const bot_t* b,const Trap& r) {
    if(!b->pEdict || b->pEdict!=r.player || r.spawn!=b->last_spawn_time ||
       r.stage<0 || !WaypointAvailable(r.stage,0) || b->pEdict->v.health<=0 ||
       b->f_think_time<r.refreshed || b->f_think_time>r.refreshed+32.f) return false;
    if(r.intercept)return b->f_think_time-r.refreshed<1.15f;
    if(!r.drop) return true;
    if(!r.flag || r.flag->free || !stageFlag(r.flag))return false;
    // An immediate pickup should not make the ring inert on that same tick.
    if(r.flag->v.owner || (r.flag->v.effects&EF_NODRAW))return b->f_think_time-r.refreshed<.45f;
    return (r.flag->v.origin-r.base).Length2D()<36;
}
inline bool inside(const Vector& feet,const Vector& pos) {
    return std::fabs(pos.z-feet.z)<86 && (pos-feet).Length2D()<=triggerRadius;
}
inline bool nearTrap(const edict_t* ent,const Vector& pad) {
    return ent && !ent->free && !(ent->v.flags&FL_KILLME) &&
           std::fabs(ent->v.origin.z-pad.z)<54 && (ent->v.origin-pad).Length2D()<112;
}
inline Vector frontOfCap(int k){
    return k==1?Vector(1,0,0):Vector(0,-1,0);
}
// Signed distance down the incoming lane distinguishes the raised square
// from the lower strip in front. Keep the two budgets independent.
inline float apron(){return usesDamLayout()?110.f:91.f;}
inline int padBand(Vector rel,Vector axis){
    if(std::fabs(rel.z)>19)return -1;
    if(rel.Length2D()<=54.f)return 0;
    const float depth=DotProduct(rel,axis);
    const float lateral=std::fabs(rel.x*axis.y-rel.y*axis.x);
    if(depth>=apron()-19.f && depth<=apron()+31.f && lateral<=58.f)return 1;
    return -1;
}
inline Vector capSlot(Vector pad,Vector dir,int i){
    Vector side(-dir.y,dir.x,0);
    constexpr int offsets[4][2]={{-7,-12},{11,12},{-7,12},{11,-12}};
    constexpr int strip[4]={-11,11,-32,32};
    if(i>=4)return pad+dir*apron()+side*strip[i-4]-Vector(0,0,usesDamLayout()?6.f:0.f);
    return pad+dir*offsets[i][0]+side*offsets[i][1];
}
// In the sloped recess, either side of the pad can hold the volley.
// Existing hits on the approach still count toward the eight rounds.
inline bool inRecess(Vector rel,Vector along){
    return (std::fabs(rel.x)<=63 && std::fabs(rel.y)<=63 && std::fabs(rel.z)<=19) ||
        padBand(rel,along)==1;
}
inline int pipeLayout(const bot_t* b,const Vector& pos,const Vector& along, int limit,int& mask,bool pad=false,bool bank=false) {
    mask=0;
    int n=0;
    Vector side(-along.y,along.x,0);
    edict_t* e=nullptr;
    while((e=FIND_ENTITY_BY_CLASSNAME(e,"tf_gl_pipebomb")) && !FNullEnt(e)) {
        if(e->v.owner!=b->pEdict || e->free || e->v.flags&FL_KILLME ||
           (!pad && !nearTrap(e,pos)))continue;
        // Count resting rounds only. The mask separately records angles.
        if(!restingPipe(e))continue;
        const Vector rel=e->v.origin-pos;
        if(bank && pad){
            if(n<limit && inRecess(rel,along))mask|=1<<n++;
            continue;
        }
        if(pad){
            // Staged launches have a single cluster. A defensive pad
            // instead fills distinct vacancies within each half of the set.
            int zone=limit==pipeLimit ? padBand(rel,along) :
                (rel.Length2D()<=padRadius && std::fabs(rel.z)<=16?0:-1);
            if(zone<0)continue;
            int closest=-1;float best=1000;
            for(int k=4*zone;k<std::min(limit,4*zone+4);k++){
                if(mask&(1<<k))continue;
                float d=(e->v.origin-capSlot(pos,along,k)).Length2D();
                if(d<best){closest=k;best=d;}
            }
            if(closest>=0){mask|=1<<closest;++n;}
            continue;
        }
        if(rel.Length2D()>keepRadius || std::fabs(rel.z)>35 ||
           !clear(e->v.origin+Vector(0,0,5),pos+Vector(0,0,6)))continue;
        float a=std::atan2(DotProduct(rel,side),DotProduct(rel,along));
        const int sector=(int(std::round(a*limit/6.2831853f))+limit)%limit;
        // Coverage is physical proximity first. Fill missing angles on
        // subsequent shots, but never discard close pipes for symmetry.
        mask|=1<<sector;
        ++n;
    }
    return n;
}
// A distant or empty guard must not reserve a bare drop while a
// loaded Demoman is already beside it. Keep a working trap assigned.
inline bool canRelieve(const bot_t* b,const bot_t* other,Vector drop){
    if((b->pEdict->v.origin-drop).Length()>255 || pipeEmpty(b))return false;
    const Trap& r=traps[other-bots];
    if(watching(other,r) && r.drop && r.shotAt>=0)return false;
    if(!pipeEmpty(other) && (other->pEdict->v.origin-drop).Length()<460)return false;
    int mask=0;
    return !pipeLayout(other,drop,Vector(1,0,0),pipeLimit,mask);
}
// The check is independent of the single combat target. A Blue player has
// to be on the same level and in the blast path of an actual owned pipe.
inline bool watchingOther(const bot_t*,const Trap&);
inline bool guardingCorner(const bot_t*,const Trap&);
inline float pipeTeamHold[32]{};
// Use the observed objective owner, never a Spy's apparent team color.
// A pickup may request a fresh sight check between regular scans.
inline edict_t* flagThief(const bot_t* b){
    const int team=b->current_team;
    if(team<0 || team>1 || vulpine::profiles::map.kind!=vulpine::profiles::Capture || !vulpine::profiles::active(b))return nullptr;
    auto& item=vulpine::profiles::carried[1-team];
    auto* e=item.valid()?item.e->v.owner:nullptr;
    if(!e || e->free || e==b->pEdict || e->v.team!=2-team || e->v.health<=0 ||
       e->v.deadflag!=DEAD_NO || (e->v.flags&(FL_KILLME|FL_NOTARGET)))return nullptr;
    return e;
}
constexpr float watchRange=512.f;
inline Vector flagSignal(Vector base){return base+Vector(0,0,20);}
inline bool seesEntrant(Vector eye,const entvars_t& guest){
    return clear(eye,guest.origin) || clear(eye,guest.origin+guest.view_ofs) ||
           clear(eye,guest.origin+Vector(0,0,14));
}
// When the runner vanishes around a corner, use only their last visible
// movement. A miss is possible if they stop or turn while out of view.
inline bool watchRunner(Trap& r,int slot,edict_t* e,Vector eye,float now,Vector& pos,bool& predicted){
    if(slot<0 || slot>=32)return false;
    auto& seen=r.seen[slot];
    const Vector delta=e->v.origin-r.base;
    if(delta.Length2D()<=210 && std::fabs(delta.z)<90 && seesEntrant(eye,e->v)){
        pos=e->v.origin;
        seen={e,e->serialnumber,now,pos,e->v.velocity,r.base};
        return true;
    }
    float age=now-seen.time;
    if(seen.who!=e || seen.serial!=e->serialnumber || age<0 || age>.36f ||
       (r.base-seen.mark).Length()>12)return false;
    Vector vel=seen.velocity,run=r.base-seen.at;
    vel.z=run.z=0;
    if(vel.Length2D()<90 || std::fabs(seen.velocity.z)>150 ||
       run.Length2D()>180 || DotProduct(run.Normalize(),vel.Normalize())<.91f)return false;
    pos=seen.at+vel*age;
    if((pos-r.base).Length2D()>58 || !clear(seen.at,pos) ||
       !clear(seen.at,flagSignal(r.base)))return false;
    predicted=true;
    return true;
}
inline bool trapCheck(bot_t* b) {
    float until=pipeTeamHold[b-bots];
    if(!b->current_team && until>0 && until>=b->f_think_time && until<=b->f_think_time+.21f)return true;
    if(b->pEdict->v.playerclass!=TFC_CLASS_DEMOMAN) return false;
    auto& r=traps[b-bots];
    const float now=b->f_think_time;
    auto* thief=r.ctf && !botdontshoot && r.player==b->pEdict && r.spawn==b->last_spawn_time &&
        now>=r.refreshed && now-r.refreshed<.45f ? flagThief(b) : nullptr;
    if(!thief && (red(b) ? !watching(b,r) : !watchingOther(b,r))) return false;
    if(botdontshoot || b->f_blinded_time>now)return true;
    if((!thief && now<r.nextScan) || now<r.nextDet) return true;
    r.nextScan=now+.045f;
    const Vector eye=b->pEdict->v.origin+b->pEdict->v.view_ofs;
    const bool flagWatch=(r.ctf || r.drop) && !r.launch && !r.intercept;
    if(flagWatch && (eye-flagSignal(r.base)).Length()>watchRange)return true;
    for(int n=1;n<=gpGlobals->maxClients;++n) {
        auto* e=INDEXENT(n);
        if(!e || e->free || e==b->pEdict || e->v.team!=2-b->current_team || e->v.health<=0 ||
           e->v.deadflag!=DEAD_NO || (e->v.effects&EF_NODRAW) || e->v.solid==SOLID_NOT) continue;
        Vector p=e->v.origin;
        bool predicted=false;
        if(flagWatch && !watchRunner(r,n-1,e,eye,now,p,predicted))continue;
        bool front=r.pad && !r.launch && padBand(p-r.base-Vector(0,0,24),r.axis)==1;
        // Knowledge of the carrier never substitutes for an actual view.
        const bool pickup=!predicted && e==thief && (p-r.base).Length2D()<105 && std::fabs(p.z-r.base.z)<80;
        if((b->pEdict->v.origin-r.base).Length2D()<135 ||
           (!pickup && !inside(r.base,p) && !front))continue;
        const bool blind=!flagWatch && !clear(eye,p);
        if(blind && !guardingCorner(b,r))continue;
        if(!clear(r.base+Vector(0,0,13),p))continue;
        edict_t* mine=nullptr;
        while((mine=FIND_ENTITY_BY_CLASSNAME(mine,"tf_gl_pipebomb")) && !FNullEnt(mine)) {
            if((blind || predicted) && (mine->v.waterlevel || mine->v.velocity.Length()>30 ||
               (mine->v.origin-b->pEdict->v.origin).Length()<150))continue;
            if(mine->v.owner!=b->pEdict || (!nearTrap(mine,r.base) &&
               (!r.pad || mine->free || (mine->v.flags&FL_KILLME) || padBand(mine->v.origin-r.base,r.axis)!=1)) ||
               (mine->v.origin-p).Length()>128 || (front && (mine->v.origin-b->pEdict->v.origin).Length()<128) ||
               !clear(mine->v.origin+Vector(0,0,3),p)) continue;
            FakeClientCommand(b->pEdict,"detpipe",nullptr,nullptr);
            if(flagWatch)for(auto& sample:r.seen)sample={};
            r.nextDet=now+.18f;
            r.nextShot=now+.25f;
            return true;
        }
    }
    return true;
}
inline bool immediateThreat(const bot_t* b) {
    return b->enemy.ptr && b->enemy.f_seenDistance<415;
}
inline bool pressed(const bot_t* b){
    return b->pEdict->v.playerclass==TFC_CLASS_DEMOMAN ?
        (b->enemy.ptr && b->enemy.f_seenDistance<128) : immediateThreat(b);
}
// Deliberately separate the aiming tolerance from the trigger area.
// A pipe that rolled off its exact slot can still defend a flag pickup.
inline bool guardsFlag(const edict_t* mine,Vector base){
    return nearTrap(mine,base) && restingPipe(mine) &&
           std::fabs(mine->v.origin.z-base.z)<=35 &&
           clear(mine->v.origin+Vector(0,0,5),base+Vector(0,0,12));
}
inline bool flagProtected(const bot_t* b,Vector base){
    edict_t* e=nullptr;
    while((e=FIND_ENTITY_BY_CLASSNAME(e,"tf_gl_pipebomb")) && !FNullEnt(e))
        if(e->v.owner==b->pEdict && guardsFlag(e,base))return true;
    return false;
}
// TFC can only detonate the entire set. Never clear a stale set if an ally
// is close to any mine, or if the last shot may still be bouncing.
inline bool retireOld(bot_t* b,Trap& r,bool incomplete=false){
    if(b->f_think_time<r.nextDet)return false;
    edict_t* mine=nullptr;bool stale=false;
    while((mine=FIND_ENTITY_BY_CLASSNAME(mine,"tf_gl_pipebomb"))&&!FNullEnt(mine)){
        if(mine->v.owner!=b->pEdict || mine->free || (mine->v.flags&FL_KILLME))continue;
        if(mine->v.velocity.Length()>22 || (mine->v.origin-b->pEdict->v.origin).Length()<185)return false;
        // A full CTF ring is indivisible. Never sacrifice a working
        // flag defense to improve its spread or clear a stray round.
        if(r.ctf && guardsFlag(mine,r.base))return false;
        // A clean-up detonation is all or nothing. Keep a live dropped
        // flag covered even if only part of the set landed on target.
        if(r.drop && guardsFlag(mine,r.base) &&
           (mine->v.origin-r.base).Length2D()<=keepRadius)return false;
        if(incomplete || (mine->v.origin-r.base).Length()>190)stale=true;
        for(int i=1;i<=gpGlobals->maxClients;i++){
            auto* e=INDEXENT(i);
            if(e && !e->free && e->v.health>0 && e->v.team==b->pEdict->v.team &&
               (mine->v.origin-e->v.origin).Length()<185)return false;
        }
    }
    if(!stale)return false;
    FakeClientCommand(b->pEdict,"detpipe",nullptr,nullptr);
    r.nextDet=b->f_think_time+1;r.nextShot=b->f_think_time+.36f;
    return true;
}
inline void rememberMines(bot_t* b,Trap& r){
    edict_t* mine=nullptr;r.before=0;
    while(r.before<pipeLimit && (mine=FIND_ENTITY_BY_CLASSNAME(mine,"tf_gl_pipebomb")) && !FNullEnt(mine)){
        if(mine->v.owner!=b->pEdict || mine->free || mine->v.flags&FL_KILLME)continue;
        r.previous[r.before]=mine;r.serial[r.before++]=mine->serialnumber;
    }
}
// CountPipebombs includes rounds in flight. Reserve their directions
// without counting any as protection until the physical entity settles.
inline int pendingMask(const Trap& r){
    int bits=0;
    for(auto& air:r.flying)if(air.mine)bits|=1<<air.sector;
    return bits;
}
inline bool covers(const Trap& r,const edict_t* mine){
    const Vector d=mine->v.origin-r.base;
    if(r.drop)return d.Length2D()<=keepRadius && std::fabs(d.z)<=35 &&
          clear(mine->v.origin+Vector(0,0,5),r.base+Vector(0,0,6));
    if(r.launch)return d.Length2D()<=padRadius && std::fabs(d.z)<=16;
    if(r.sideBank && r.pad)return inRecess(d,r.axis);
    if(r.pad)return padBand(d,r.axis)>=0;
    return (mine->v.origin-r.desired).Length2D()<=36;
}
inline void checkVolley(bot_t* b,Trap& r){
    for(auto& air:r.flying){
        auto* mine=air.mine;
        if(!mine)continue;
        if(mine->free || mine->serialnumber!=air.serial || (mine->v.flags&FL_KILLME) ||
           mine->v.owner!=b->pEdict){air={};continue;}
        const float age=b->f_think_time-air.fired;
        bool landed=age>=.2f && restingPipe(mine);
        if(!landed && !mine->v.waterlevel && age<3.2f)continue;
        if(!landed || !covers(r,mine)){
            r.volley=false;
            r.misses=std::min(4,r.misses+1);
            ++r.failed;
        }else if(r.drop)r.misses=0;
        air={};
    }
}
inline void learnBounce(bot_t* b,Trap& r){
    checkVolley(b,r);
    const float age=b->f_think_time-r.shotAt;
    if(r.shotAt<0 || age<.04f)return;
    auto& shot=r.shot;
    edict_t* mine=nullptr;
    bool found=false;
    while((mine=FIND_ENTITY_BY_CLASSNAME(mine,"tf_gl_pipebomb"))&&!FNullEnt(mine)){
        if(mine->v.owner!=b->pEdict || mine->free || mine->v.flags&FL_KILLME)continue;
        bool old=false;
        for(int i=0;i<r.before;i++)
            if(mine==r.previous[i] && mine->serialnumber==r.serial[i])old=true;
        if(old || (shot.tracked && (mine!=shot.tracked || mine->serialnumber!=shot.serial)))continue;
        found=true;
        shot.tracked=mine;shot.serial=mine->serialnumber;
        const Vector travel=mine->v.origin-shot.from;
        const float dist=DotProduct(travel,shot.line);
        const float side=DotProduct(travel,Vector(-shot.line.y,shot.line.x,0));
        shot.peak=std::max(dist,shot.peak);
        const Vector d=mine->v.origin-r.base;
        const bool fallen=mine->v.waterlevel || (d.z<(shot.slope?-85.f:-45.f) &&
                          dist>(r.base-shot.from).Length2D()*.6f);
        if(!fallen && (!restingPipe(mine) || age<.20f)){
            // Require an actual new projectile even after calibration. A
            // rejected attack or a reload cannot reserve a fictitious slot.
            if((r.launch || (r.volley && (shot.from-r.station).Length()<=12)) && shot.precise){
                for(auto& air:r.flying)if(!air.mine){
                    air={mine,mine->serialnumber,r.sector,r.shotAt};
                    r.shotAt=-1;return;
                }
            }
            break;
        }
        const bool miss=fallen || !covers(r,mine);
        r.volley=shot.precise && !miss;
        if(r.volley)r.station=shot.from;
        if(shot.precise && !r.sideBank){
            // A splash beyond the far edge is a lower bound on reach.
            // A round in a near-side hole calls for a new lane instead.
            if(fallen){
                if(shot.peak>(r.desired-shot.from).Length2D()+15.f)
                    shot.observe(shot.peak+24,side,true);
            }else if(std::fabs(side)<72.f && dist+45.f>=shot.peak){
                if(r.drop && shot.flagAim && !shot.measured && !shot.slope &&
                   std::fabs(side)<24.f && std::fabs(shot.from.z-mine->v.origin.z-24.f)<18.f &&
                   std::fabs(dist-(r.desired-shot.from).Length2D())<105.f &&
                   std::fabs(shot.peak-dist)<12.f && shot.pitch<88.3f){
                    // Transfer only a clean, flat opening observation to
                    // the next drop. Never train from a bank, slope, or pit.
                    auto& bias=flagRoll(b);
                    const float residual=dist-(r.desired-shot.from).Length2D();
                    bias=std::clamp(bias+.6f*std::clamp(residual,-40.f,40.f),0.f,135.f);
                }
                shot.observe(dist,side,false);
            }
        }else{
            const Vector err=mine->v.origin-r.desired;
            r.corrected=std::clamp(r.corrected+.48f*DotProduct(err,shot.line),-52.f,95.f);
            r.lateral=std::clamp(r.lateral-.4f*side,-34.f,34.f);
        }
        if(miss)++r.failed;
        r.misses=miss?std::min(4,r.misses+1):0;
        r.shotAt=-1;
        return;
    }
    // A rejected trigger pull and a real, still bouncing pipe are different.
    if(age<(found?3.2f:1.20f))return;
    if(shot.precise && shot.peak>(r.desired-shot.from).Length2D()+16)
        shot.observe(shot.peak,0,true);
    r.volley=false;++r.failed;r.shotAt=-1;r.misses=std::min(4,r.misses+1);
}
// Solve the contact point on a real wall by mirroring the target.
// The outgoing leg loses speed, so account for the extra drop. Don't
// bank off moving doors, players, grates or grazing corners.
inline bool rebound(bot_t* b,Vector eye,Vector desired,Vector& aim){
    Vector dir=desired-eye;dir.z=0;
    if(dir.Length2D()<140 || dir.Length2D()>500)return false;
    dir=dir.Normalize();
    Vector side(-dir.y,dir.x,0);
    for(float span:{.68f,.39f,.89f}){
        Vector origin=eye+(desired-eye)*span;origin.z=eye.z+12;
        for(float sign:{1.f,-1.f}){
            TraceResult wall{};
            UTIL_TraceLine(origin,origin+side*sign*206,ignore_monsters,b->pEdict,&wall);
            if(wall.flFraction>=1 || wall.fStartSolid || wall.fAllSolid ||
               (wall.pHit && !FNullEnt(wall.pHit)) || std::fabs(wall.vecPlaneNormal.z)>.12f)continue;
            Vector n=wall.vecPlaneNormal;n.z=0;n=n.Normalize();
            float a=DotProduct(eye-wall.vecEndPos,n),c=DotProduct(desired-wall.vecEndPos,n);
            if(a<35 || c<14 || a+c>355)continue;
            Vector mirror=desired-n*(2*c);
            Vector contact=eye+(mirror-eye)*(a/(a+c));
            float first=(contact-eye).Length2D(),last=(desired-contact).Length2D();
            if(first<70 || last<24 || first+last>605 || a/first<.22f)continue;
            float t=first/700.f,u=last/465.f;
            float vz=(desired.z-eye.z+250.f*(t*t+u*u)+333.f*t*u)/(t+.666f*u);
            contact.z=eye.z+vz*t-250.f*t*t;
            TraceResult check{};
            UTIL_TraceLine(contact+n*6,contact-n*5,ignore_monsters,b->pEdict,&check);
            if(check.flFraction>=1 || check.fStartSolid || check.fAllSolid ||
               DotProduct(check.vecPlaneNormal,n)<.96f || (check.pHit && !FNullEnt(check.pHit)))continue;
            Vector mid=(eye+contact)*.5f+Vector(0,0,62.5f*t*t);
            Vector mid2=(contact+desired)*.5f+Vector(0,0,62.5f*u*u);
            if(!clear(eye,mid) || !clear(mid,contact+n*3) || !clear(contact+n*3,mid2) ||
               !clear(mid2,desired+Vector(0,0,5)))continue;
            aim=contact+Vector(0,0,250.f*t*t);return true;
        }
    }
    return false;
}
// At short range a normal shallow shot rolls well past the flag.
// Use a near-vertical ground contact and let the first bounce travel.
inline Vector dropAim(Vector eye,Vector desired){
    Vector d=desired-eye;d.z=0;
    const float run=std::clamp((d.Length2D()-15.f)*.19f,.15f,16.f);
    return eye+d.Normalize()*run-Vector(0,0,48);
}
// Confirm the low inside face, clear of the lip. A trace above the
// slanted coping can clear the wall and send a round out of the pad.
inline bool sideContact(bot_t* b,Vector eye,Vector center,int side,int adjust,Vector& aim){
    for(int i=0;i<2;++i){
        const float sign=((side+i)&1)?-1.f:1.f;
        Vector point(std::clamp(eye.x-4.f+float(adjust%3)*3.f,center.x-43,center.x+16),
                     center.y+sign*51,center.z);
        TraceResult floor{},wall{};
        UTIL_TraceLine(point+Vector(0,0,26),point-Vector(0,0,32),ignore_monsters,b->pEdict,&floor);
        if(floor.fStartSolid || floor.flFraction>=1 || floor.vecPlaneNormal.z<.88f)continue;
        auto start=floor.vecEndPos+Vector(0,0,adjust%2?6.f:10.f);
        UTIL_TraceLine(start,start+Vector(0,29*sign,0),ignore_monsters,b->pEdict,&wall);
        if(wall.fStartSolid || wall.flFraction>=1 || wall.vecPlaneNormal.y*sign>-.95f ||
           (wall.pHit && !FNullEnt(wall.pHit)))continue;
        aim=wall.vecEndPos;
        if(clear(eye,aim+wall.vecPlaneNormal*2))return true;
    }
    return false;
}
// Re-aim at vacant sectors after observing where previous rounds settled.
// Bounce and friction are still simulated by TFC, so the radius is an aim point.
inline bool lay(bot_t* b,const Vector& target,const Vector& entryPoint,int limit,edict_t* flag=nullptr,bool closeLay=false,bool pad=false,bool assist=false,bool ring=false) {
    if(b->pEdict->v.playerclass!=TFC_CLASS_DEMOMAN || pressed(b) || b->nadePrimed ||
       botdontshoot || limit<1 || limit>pipeLimit) return false;
    auto& v=b->pEdict->v;
    const bool dry=pipeEmpty(b);
    const Vector eye=v.origin+v.view_ofs;
    const float range=(target-eye).Length2D();
    const bool precise=flag || pad || ring;
    if(precise)v.button&=~IN_ATTACK;
    if((range<115 && !flag && !closeLay) || (target-eye).Length()>585 || !clear(eye,target+Vector(0,0,6)))return false;
    Vector dir=entryPoint-target;dir.z=0;
    if(dir.Length()<1)dir=Vector(target.x-eye.x,target.y-eye.y,0);
    if(dir.Length2D()<1)dir=Vector(1,0,0);
    dir=dir.Normalize();
    auto& r=traps[b-bots];
    const float now=b->f_think_time;
    if(r.player!=b->pEdict || r.spawn!=b->last_spawn_time || now<r.refreshed || (usesDamLayout() && r.stage>=0 && r.stage!=active(W_FL_TFC_FLAG)))r=Trap{};
    if(r.flag!=flag || (r.base-target).Length()>(flag?18.f:48.f)){
        // A new base has no bounce history, but the same weapon cooldown.
        float shot=r.nextShot,det=r.nextDet;
        r=Trap{};r.nextShot=shot;r.nextDet=det;
    }
    r.shot.flagAim=flag!=nullptr;
    r.ctf=ring && vulpine::profiles::map.kind==vulpine::profiles::Capture && !usesDamLayout();
    r.intercept=false;r.pad=pad;r.launch=assist;r.base=target;r.flag=flag;r.drop=flag!=nullptr;r.player=b->pEdict;
    if(usesDamLayout() && r.stage<0)r.stage=active(W_FL_TFC_FLAG);
    r.spawn=b->last_spawn_time;r.refreshed=now;
    b->f_duck_time=now+.22f;v.button|=IN_DUCK;
    if(pad && !assist && usesDamLayout())dir=frontOfCap(r.stage);
    else if(r.axis.Length2D()>.9f)dir=r.axis;
    r.axis=dir;
    const Vector side(-dir.y,dir.x,0);
    int mask=0;
    const bool bank=r.sideBank && closeLay && pad && !flag && !assist && range<59;
    const int count=pipeLayout(b,target,dir,limit,mask,pad,bank);
    int prior=r.failed;
    learnBounce(b,r);
    if(r.failed!=prior)return true;
    r.full=trapReady(count,limit,!assist && (flag || r.ctf));
    if(r.full || dry)return false;
    const bool opener=flag && !r.shot.measured;
    if(opener)r.shot.opener=r.shot.slope?openingRoll:flagRoll(b);
    int total=CountPipebombs(b);
    if(assist && total>=limit)return false;
    if(!assist && total>=(precise?pipeLimit:limit) && !pendingMask(r) && now>r.nextShot+.12f && r.shotAt<0 &&
       retireOld(b,r,r.drop && count<limit && total>=pipeLimit))return true;
    if(total>=pipeLimit || (!precise && total>=limit && count==0))return false;
    if(precise && !bank && (range<(flag?flagMinimum:minimumSetback) || range>maximumSetback))return false;
    if(r.volley && (eye-r.station).Length()>12)r.volley=false;
    mask|=pendingMask(r);
    // Stop the stock combat / evasion commands from moving the muzzle.
    b->f_move_speed=b->f_side_speed=0;
    b->f_bunnyHopTime=now+.45f;
    b->f_duck_time=now+.2f;
    v.button&=~(IN_JUMP|IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT|IN_ATTACK|IN_ATTACK2);
    v.button|=IN_DUCK;
    if(b->current_weapon.iId!=TF_WEAPON_PL) {
        // Re-selecting every frame can keep restarting a weapon change.
        if(now>=r.selectAt){
            UTIL_SelectItem(b->pEdict,"tf_weapon_pl");
            r.selectAt=now+.35f;
        }
        return true;
    }
    if(b->current_weapon.iClip==0) {v.button|=IN_RELOAD;return true;}
    r.selectAt=0;
    // Select a free sector, alternating opposite sides for partial rings.
    Vector aim=target;bool aimed=false;
    int first=pad ? count : count*3%limit;
    if(pad && !assist && limit==pipeLimit){
        // Start at the centre. Reserve moving shots separately so the
        // launcher cannot queue a fifth when the fourth is still in flight.
        int top=0,front=0;
        for(int k=0;k<4;++k){
            top+=(mask>>k)&1;front+=(mask>>(k+4))&1;
        }
        first=(top<=front)?0:4;
    }
    if(bank){
        int next=count;
        for(auto& f:r.flying)if(f.mine)++next;
        if(next>=limit || !sideContact(b,eye,target,next+r.failed,r.failed,aim))return false;
        if(r.shotAt<0){r.sector=next;r.desired=target;}
        aimed=true;
    }
    for(int j=0;!aimed && j<limit;++j) {
        int slot=(first+j)%limit;
        if(mask&(1<<slot))continue;
        float a=6.2831853f*slot/limit;
        // After a miss aim inside the requested sector before spreading
        // out again, to recover close protection as soon as possible.
        const float radius=flag && !r.shot.measured?0.f:(flag && r.misses>0?8.f:ringRadius);
        Vector desired=assist ? target : pad ? capSlot(target,dir,slot) :
            target+(dir*std::cos(a)+side*std::sin(a))*radius;
        // Keep all static trap shots on the measured steep trajectory,
        // including the fallback firing posts used on other authors' maps.
        if(precise){
            if(pad && !assist && slot>=4){
                TraceResult support{};
                UTIL_TraceLine(desired+Vector(0,0,40),desired-Vector(0,0,64),ignore_monsters,b->pEdict,&support);
                if(support.fStartSolid || support.fAllSolid || support.flFraction>=1 ||
                   support.vecPlaneNormal.z<.74f || std::fabs(support.vecEndPos.z+6-target.z)>18 ||
                   POINT_CONTENTS(support.vecEndPos+Vector(0,0,4))!=CONTENTS_EMPTY)continue;
                desired.z=support.vecEndPos.z+6.f;
            }
            if(VulpineHazard(desired-Vector(0,0,9)))desired=target;
            if(!clear(eye,desired+Vector(0,0,7)))continue;
            if(r.shotAt<0){r.desired=desired;r.sector=slot;}
            aim=pitchAim(r.shot,eye,desired);aimed=true;break;
        }
        Vector forward=desired-eye;forward.z=0;forward=forward.Normalize();
        float distance=(desired-eye).Length2D();
        const float lead=std::clamp(std::min(distance*.24f,77.f)+r.corrected,8.f,std::max(8.f,distance*.54f));
        const float sec=(distance-lead)/700.f;
        Vector candidate=desired-forward*lead+Vector(-forward.y,forward.x,0)*r.lateral+
            Vector(0,0,250.f*sec*sec-11.f);
        candidate.z=std::max(candidate.z,target.z-2.f);
        bool direct=clear(eye,candidate) && clear(eye,desired+Vector(0,0,6));
        Vector bank;
        if((!direct || (j==0 && r.misses>=2 && r.shotAt<0)) && rebound(b,eye,desired,bank))
            candidate=bank;
        else if(!direct)continue;
        if(r.shotAt<0)r.desired=desired;
        aim=candidate;aimed=true;break;
    }
    // A stair or wall may hide the last sectors even though the
    // centre has a clear line. Keep the close trap instead of stalling.
    if(precise && !aimed && (!pad || assist || (mask&15)!=15) && clear(eye,target+Vector(0,0,6))){
        if(r.shotAt<0){r.desired=target;r.sector=first%limit;}
        aim=pitchAim(r.shot,eye,target);
        aimed=true;
    }
    if(!aimed || (!bank && range<82))return false;
    if(assist){
        Vector to=target-eye;to.z=0;
        aim=eye+to.Normalize()*8.94f-Vector(0,0,256.f);
    }
    BotSetFacing(b,aim);
    if(!(v.flags&FL_ONGROUND) || !(v.flags&FL_DUCKING) || v.velocity.Length2D()>16 ||
       !(precise?onPitch(b,aim):linedUp(b,aim,.9987f)) || now<r.nextShot || r.shotAt>=0)return true;
    // On a steep opener a single degree of pitch error can move the
    // landing by a flag radius. Wait for the crouch and the final aim.
    if(opener){
        if(flag->v.owner || flag->v.velocity.Length2D()>18.f || std::fabs(flag->v.velocity.z)>45.f ||
           (flag->v.origin-target).Length2D()>4.f)return true;
        Vector f;UTIL_MakeVectorsPrivate(v.v_angle,f,nullptr,nullptr);
        const float actual=std::atan2(-f.z,f.Length2D())*57.29577951f;
        const float wanted=r.shot.requested((r.desired-eye).Length2D());
        if(v.velocity.Length2D()>4.f || std::fabs(actual-wanted)>.32f)return true;
    }
    v.button&=~IN_RELOAD;
    v.button|=IN_ATTACK;
    auto& fired=r.shot;
    fired.tracked=nullptr;fired.serial=0;fired.peak=0;fired.precise=precise;fired.from=eye;
    UTIL_MakeVectorsPrivate(v.v_angle,fired.line,nullptr,nullptr);
    fired.pitch=std::atan2(-fired.line.z,fired.line.Length2D())*57.29577951f;
    fired.line.z=0;fired.line=fired.line.Normalize();
    rememberMines(b,r);r.nextShot=now+.72f;r.shotAt=now;
    b->f_shoot_time=r.nextShot;
    return true;
}
inline bool intercept(bot_t* b){
    if(!red(b) || b->pEdict->v.playerclass!=TFC_CLASS_DEMOMAN || b->bot_has_flag ||
       b->nadePrimed || botdontshoot || pressed(b) || BufferedJobIndex(b,JOB_PIPETRAP)>=0 ||
       BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0 || BufferedJobIndex(b,JOB_DEFEND_FLAG)>=0)return false;
    auto& c=cuts[b-bots];
    auto& v=b->pEdict->v;
    if(c.player!=b->pEdict || c.runner!=b->enemy.ptr || !c.runner || c.runner->free ||
       c.spawn!=b->last_spawn_time || c.seen>b->f_think_time || c.seen+.24f<b->f_think_time ||
       !indexOK(c.stage) || !WaypointAvailable(c.stage,0) || !(v.flags&FL_ONGROUND) ||
       v.waterlevel || v.movetype==MOVETYPE_FLY)return false;
    float range=(c.mark-v.origin).Length2D();
    if(range>=190 && range<=440 && std::fabs(v.origin.z-c.mark.z)<116 &&
       clear(v.origin+v.view_ofs,c.mark+Vector(0,0,6))){
        if(CountPipebombs(b)>=pipeLimit)return false;
        bool result=lay(b,c.mark,c.route,pipeLimit);
        if(result)traps[b-bots].intercept=true;
        return result;
    }
    if(!indexOK(c.post) || !WaypointAvailable(c.post,1) ||
       (waypoints[c.post].origin-v.origin).Length()<35)return false;
    b->goto_wp=c.post;b->branch_waypoint=-1;b->f_side_route_time=b->f_think_time+.3f;
    return BotNavigateWaypoints(b,false);
}
// General combat throws. The dedicated Spy planner measures its own frags.
struct Toss {Vector aim{0,0,0};float release=0;};
inline bool traceToss(const bot_t* b, const edict_t* e,Vector eye,Vector point,Vector vel,Toss& shot){
    if(vel.Length2D()>385)vel=vel.Normalize()*385.f;
    float dist=(point-eye).Length();
    float raw=g_engfuncs.pfnCVarGetFloat?CVAR_GET_FLOAT("sv_gravity"):800.f;
    float gravity=std::clamp(raw,400.f,1200.f)*.8f;
    float sec=dist/650.f;
    Vector aim=point;
    for(int k=0;k<5;++k){
        aim=point+vel*std::min(.88f,sec)+Vector(0,0,.5f*gravity*sec*sec);
        float next=(aim-eye).Length()/650.f;
        if(next>1.64f || (k==4 && std::fabs(next-sec)>.062f))return false;
        sec=next;
    }
    Vector prev=eye;
    for(int k=1;k<=6;k++){
        float t=k/6.f;
        Vector next=eye+(aim-eye)*t-Vector(0,0,.5f*gravity*sec*sec*t*t);
        TraceResult tr{};
        UTIL_TraceLine(prev,next,dont_ignore_monsters,b->pEdict,&tr);
        if(tr.pHit==e)break;
        if(tr.flFraction<1 || tr.fAllSolid || tr.fStartSolid)return false;
        prev=next;
    }
    shot.aim=aim;
    shot.release=std::clamp(sec+.055f,.405f,1.68f);
    return true;
}
inline bool timeThrow(const bot_t* b,Toss& shot){
    auto* e=b->enemy.ptr;
    if(!tactics(b) || !b->nadePrimed || !e || e->free || e->v.health<=0 ||
       (e->v.effects&EF_NODRAW) || (e->v.flags&FL_KILLME) || b->bot_has_flag ||
       b->pEdict->v.health<32 || b->pEdict->v.waterlevel>=2 ||
       (b->nadeType!=GRENADE_FRAGMENTATION && b->nadeType!=GRENADE_MIRV))return false;
    const bool gun=e->v.classname && !std::strcmp(STRING(e->v.classname),"building_sentrygun");
    if(gun?BotTeamColorCheck(e)!=1-b->current_team:(e->v.team!=2-b->current_team ||
       b->enemy.f_lastSeen+.35f<b->f_think_time))return false;
    const auto& v=b->pEdict->v;
    Vector eye=v.origin+v.view_ofs;
    Vector point=gun && e->v.absmax.z>e->v.absmin.z?(e->v.absmin+e->v.absmax)*.5f:e->v.origin;
    float dist=(point-eye).Length();
    if(dist<(b->nadeType==GRENADE_MIRV?405:248) || dist>915 || !linedUp(b,point,.50f))return false;
    Vector vel=e->v.velocity;vel.z=0;
    return traceToss(b,e,eye,point,vel,shot);
}
#include "vulpine_sniper_lock.h"
#include "vulpine_bursts.h"
inline bool gunSpot(const bot_t* b,const edict_t* e,Vector& spot) {
    // All classes can spot the same visible part of a gun. A landing,
    // firing post, map profile, or builder identity is never required.
    return exposedGun(b,e,spot);
}
inline edict_t* visibleSentry(bot_t* b,Vector& aim){
    if(botdontshoot || b->f_blinded_time>b->f_think_time || b->pEdict->v.health<=0 ||
       b->pEdict->v.deadflag!=DEAD_NO)return nullptr;
    auto& scan=sweeps[b-bots];
    scan={b->pEdict,vulpineGraphRevision,b->last_spawn_time,b->f_think_time,b->current_team};
    edict_t *found=nullptr,*gun=nullptr;float best=1e9f;
    while((gun=FIND_ENTITY_BY_CLASSNAME(gun,"building_sentrygun")) && !FNullEnt(gun)){
        Vector point;
        if(!gunSpot(b,gun,point))continue;
        reportGun(b,gun,point);
        const auto* recent=gunReport(b,gun);
        float score=(point-b->pEdict->v.origin).Length()-(gun==b->enemy.ptr?135.f:0.f)
            -(recent?recent->contacts*36.f:0.f);
        if(score<best){best=score;found=gun;aim=point;}
    }
    return found;
}
inline bool pursuingCarrier(const bot_t* b){
    return b->enemy.ptr && b->enemy.seenWithFlag && b->enemy.f_lastSeen+.65f>=b->f_think_time &&
           !hostileGun(b,b->enemy.ptr);
}
inline bool challengeGun(const bot_t* b,const edict_t* e,Vector spot){
    if(!e || b->bot_has_flag || b->nadePrimed || pursuingCarrier(b))return false;
    const auto& v=b->pEdict->v;
    float distance=(spot-v.origin).Length();
    if(v.playerclass==TFC_CLASS_SPY)return distance<=1850;
    if(v.playerclass==TFC_CLASS_SNIPER)return true;
    if(b->enemy.ptr && b->enemy.ptr!=e && b->enemy.f_seenDistance<240 &&
       b->enemy.f_lastSeen+.24f>=b->f_think_time)return false;
    if(v.playerclass==TFC_CLASS_HWGUY)return distance<810;
    if(v.playerclass==TFC_CLASS_MEDIC || v.playerclass==TFC_CLASS_SCOUT ||
       v.playerclass==TFC_CLASS_ENGINEER)return distance<=1340;
    return distance<=((v.playerclass==TFC_CLASS_SOLDIER || v.playerclass==TFC_CLASS_DEMOMAN ||
                       v.playerclass==TFC_CLASS_PYRO)?1750:870);
}
inline edict_t* sniperTarget(bot_t* b) {
    Vector aim;
    return scanSentries(b,aim);
}
inline bool pipeDuty(const bot_t* b) {
    if(b->pEdict->v.playerclass!=TFC_CLASS_DEMOMAN || !red(b) || b->nadePrimed ||
       pressed(b) || b->currentJob<0 || b->currentJob>=JOB_BUFFER_MAX)return false;
    auto id=b->jobType[b->currentJob];
    if(id!=JOB_PIPETRAP && id!=JOB_DEFEND_FLAG)return false;
    auto i=b->job[b->currentJob].waypoint;
    if(!indexOK(i))return false;
    const auto& r=traps[b-bots];
    if(watching(b,r) && r.full && b->enemy.ptr && b->enemy.f_seenDistance<290)return false;
    return true;
}
inline bool snipingGun(const bot_t* b) {
    Vector spot;
    return b->pEdict->v.playerclass==TFC_CLASS_SNIPER && !botdontshoot &&
        !b->bot_has_flag && !b->nadePrimed && exposedGun(b,b->enemy.ptr,spot);
}
inline bool sightGun(bot_t* b){
    auto& v=b->pEdict->v;
    if(v.playerclass!=TFC_CLASS_SNIPER)return false;
    auto& lock=gunLocks[b-bots];
    const float now=b->f_think_time;
    if(botdontshoot || b->bot_has_flag || b->nadePrimed || v.health<=0 || v.waterlevel>1 ||
       v.movetype==MOVETYPE_FLY || b->f_blinded_time>now || !rifleAmmo(b)){
        lock={};return false;
    }
    int danger=BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE);
    if(danger>=0){
        auto& j=b->job[danger];
        if(j.object && !j.object->free && !(j.object->v.flags&FL_KILLME) &&
           (j.phase || j.f_bufferedTime+2.f>=now) &&
           (j.object->v.origin-j.origin).Length()<200.f)return false;
    }
    Vector aim;
    // The stock enemy scan can select a player or the foot of a pillar
    // every few frames. Keep an established, visible shot instead.
    auto* gun=lock.valid(b)?lock.gun:nullptr;
    if(gun && !b->current_team && claimedGun(b,gun))gun=nullptr;
    if(gun && rifleSight(b,gun,aim))lock.observe(b,gun,aim);
    else if(gun && now-lock.seen<=.58f && (v.origin-lock.from).Length()<60){
        // Someone crossing the sightline cannot supply a new aim point.
        // Retain only the previous visible position. No release on memory.
        aim=lock.point;
    }else{
        gun=scanSentries(b,aim);
        if(!gun){lock={};return false;}
        lock.observe(b,gun,aim);
    }
    if(lock.seen==now)reportGun(b,gun,aim);
    if(b->enemy.ptr!=gun){
        b->enemy.ptr=gun;b->enemy.f_firstSeen=now;
    }
    b->enemy.seenWithFlag=false;
    b->enemy.lastLocation=aim;b->enemy.f_lastSeen=lock.seen;
    b->enemy.f_seenDistance=(aim-v.origin).Length();
    return true;
}
inline void trackGun(bot_t* b) {
    auto& lock=gunLocks[b-bots];
    if(!lock.valid(b) || lock.gun!=b->enemy.ptr)return;
    BotSetFacing(b,lock.point);
    // Keep the eye height that made the shot possible. Stock rifle
    // idling alternates crouch and stand even under a low gate lintel.
    if(!b->current_team && (assembling(b) || (assembly.level==gateTime::level &&
        assembly.release>0 && std::fabs(assembly.release-b->f_think_time)<1.5f))){
        if(lock.low)b->pEdict->v.button|=IN_DUCK;
        else {b->pEdict->v.button&=~IN_DUCK;b->f_duck_time=0;}
    }
    b->pEdict->v.button&=~(IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT|IN_JUMP);
    b->f_dontEvadeTime=b->f_think_time+.3f;
    b->f_bunnyHopTime=b->f_think_time+.4f;
    b->f_view_change_time=b->f_think_time+.3f;
    b->f_move_speed=b->f_side_speed=0;
    b->f_current_wp_deadline=b->f_think_time+BOT_WP_DEADLINE;
}
// Timed estimate, no client memory or change to game damage. Count only
// continuous primary input with the rifle actually selected. Release must
// also intersect the target on the live aim ray, including other players.
constexpr float chargeSeconds=5.f;
struct Charge {
    edict_t* player=nullptr;
    float spawn=0,last=-1,start=-1,rearm=0,lastVisible=-1;
    bool active=false;
    unsigned level=0;
    edict_t* gatedGun=nullptr;
    int serial=0;
    float clearSince=-1;
};
inline Charge charges[32]{};
// A narrow sightline can appear under a lifting door several frames
// before it stops. Only wait on the aperture this rifle is aimed through.
inline bool throughOpening(Vector eye,Vector target,Vector low,Vector high){
    float enter=0,exit=1;
    for(int k=0;k<3;k++){
        const float step=target[k]-eye[k];
        if(std::fabs(step)<.001f){
            if(eye[k]<low[k] || eye[k]>high[k])return false;
        }else{
            float a=(low[k]-eye[k])/step,z=(high[k]-eye[k])/step;
            if(a>z)std::swap(a,z);
            enter=std::max(enter,a);exit=std::min(exit,z);
            if(enter>exit)return false;
        }
    }
    return true;
}
inline bool heldGateShot(const bot_t* b,const Charge& r){
    return r.active && r.level==gateTime::level && r.gatedGun && r.player==b->pEdict &&
        b->last_spawn_time==r.spawn && b->f_think_time>=r.last &&
        b->f_think_time-r.last<.36f && r.gatedGun->serialnumber==r.serial && hostileGun(b,r.gatedGun);
}
inline bool waitForLift(const bot_t* b,Charge& r,Vector spot,bool aimed){
    const float t=b->f_think_time;
    if(!b->enemy.ptr)return false;
    const Vector eye=b->pEdict->v.origin+b->pEdict->v.view_ofs;
    if(assembly.level==gateTime::level && assembly.home==gateOrigin()){
        for(int i=0;i<assembly.count;i++){
            const auto& d=assembly.doors[i];
            if(!throughOpening(eye,spot,d.low,d.high) || !d.blocked())continue;
            r.gatedGun=b->enemy.ptr;r.serial=r.gatedGun->serialnumber;
            r.level=gateTime::level;r.clearSince=-1;return true;
        }
    }
    if(r.gatedGun!=b->enemy.ptr || r.level!=gateTime::level ||
       r.serial!=b->enemy.ptr->serialnumber)return false;
    if(!aimed)r.clearSince=-1;
    else if(r.clearSince<0)r.clearSince=t;
    return !aimed || t-r.clearSince<.10f;
}
// TFC fires on button release. A movement or route update that skips the
// combat controller must not release a charged rifle against the gate.
inline void keepGateCharge(bot_t* b){
    auto& r=charges[b-bots];auto& v=b->pEdict->v;
    if(v.playerclass!=TFC_CLASS_SNIPER || !heldGateShot(b,r) || botdontshoot ||
       b->current_weapon.iId!=TF_WEAPON_SNIPERRIFLE || b->bot_has_flag || b->nadePrimed ||
       v.health<=0 || v.waterlevel>1 || !rifleAmmo(b) || b->f_think_time>r.lastVisible+1.f)return;
    if(r.last!=b->f_think_time)r.clearSince=-1;
    v.button=(v.button|IN_ATTACK)&~IN_JUMP;
}
inline bool alignedGun(const bot_t* b,const Vector& spot) {
    const auto& v=b->pEdict->v;
    const Vector eye=v.origin+v.view_ofs;
    Vector dir;UTIL_MakeVectorsPrivate(v.v_angle,dir,nullptr,nullptr);
    TraceResult tr{};
    UTIL_TraceLine(eye,eye+dir*((spot-eye).Length()+96.f),dont_ignore_monsters,b->pEdict,&tr);
    return tr.pHit==b->enemy.ptr && !tr.fStartSolid && !tr.fAllSolid &&
        DotProduct(dir,(spot-eye).Normalize())>.99f;
}
inline void rifleInput(bot_t* b,bool dodge) {
    auto& r=charges[b-bots];
    auto& v=b->pEdict->v;
    const float t=b->f_think_time;
    if(r.player!=b->pEdict || r.spawn!=b->last_spawn_time || t<r.last || t-r.last>.36f)
        r=Charge{};
    r.player=b->pEdict;r.spawn=b->last_spawn_time;r.last=t;
    if(botdontshoot || b->f_blinded_time>t || b->bot_has_flag || b->nadePrimed || v.health<=0 ||
       v.movetype==MOVETYPE_FLY || v.waterlevel>1 || !rifleAmmo(b)) {r=Charge{};return;}
    Vector spot;
    const bool direct=gunSpot(b,b->enemy.ptr,spot);
    const bool visible=direct || gateSight(b,b->enemy.ptr,spot);
    const bool aligned=direct && !dodge && alignedGun(b,spot);
    const bool lifting=visible && waitForLift(b,r,spot,aligned);
    // A release belongs to this gun and this life only.
    if(visible && r.gatedGun && (r.gatedGun!=b->enemy.ptr || r.gatedGun->serialnumber!=r.serial)){
        r.gatedGun=nullptr;r.clearSince=-1;
    }
    if(visible)r.lastVisible=t;
    else r.clearSince=-1;
    if(!visible && (!r.active || t>r.lastVisible+1.f)) {
        r.start=-1;r.active=false;
        if(dodge)v.button&=~IN_ATTACK;
        return;
    }
    const bool atGate=r.gatedGun && r.level==gateTime::level && r.gatedGun->serialnumber==r.serial;
    v.button&=~(IN_ATTACK2|IN_RELOAD|IN_JUMP);
    if(atGate && !r.active && (!(v.flags&FL_ONGROUND) || dodge || v.velocity.Length2D()>15.f)){
        v.button&=~IN_ATTACK;return;
    }
    b->f_primary_charging=-1;b->f_snipe_time=0;
    if(b->current_weapon.iId!=TF_WEAPON_SNIPERRIFLE) {
        v.button&=~IN_ATTACK;r.active=false;r.start=-1;
        if(visible && t>=r.rearm){UTIL_SelectItem(b->pEdict,"tf_weapon_sniperrifle");r.rearm=t+.36f;}
        return;
    }
    if(t<r.rearm) {
        v.button&=~IN_ATTACK;return;
    }
    v.button|=IN_ATTACK;r.active=true;
    if(!(v.flags&FL_ONGROUND) || v.velocity.Length2D()>49.f) {
        // A brief hit can push a braced Sniper back without cancelling
        // the held button. Require a stationary, freshly aligned shot.
        if(!atGate || !(v.flags&FL_ONGROUND) || r.start<0 || t-r.start<chargeSeconds)r.start=-1;
        r.clearSince=-1;return;
    }
    if(r.start<0){
        if(dodge || v.velocity.Length2D()>32)return;
        b->f_move_speed=b->f_side_speed=0;
        r.start=t;
    }
    if(t-r.start<chargeSeconds || lifting || !aligned)return;
    r.gatedGun=nullptr;r.clearSince=-1;
    v.button&=~IN_ATTACK;
    r.start=-1;r.active=false;r.rearm=t+1.65f;
    b->f_shoot_time=r.rearm;
}
// Once the trap is ready, take a short crouched step out of an exposed
// approach if the new position still has a view of the trap and safe footing.
inline bool floorAt(const bot_t* b,Vector p);
inline bool tuck(bot_t* b,Vector anchor,Vector approach){
    auto& r=traps[b-bots];auto& v=b->pEdict->v;
    if(v.playerclass!=TFC_CLASS_DEMOMAN || !watching(b,r) || !r.full ||
       !(v.flags&FL_DUCKING) || !(v.flags&FL_ONGROUND) || v.waterlevel)return false;
    v.button|=IN_DUCK;b->f_duck_time=b->f_think_time+.2f;
    Vector eye=v.origin+v.view_ofs;
    if(b->enemy.ptr && b->enemy.f_lastSeen+.3f>b->f_think_time)approach=b->enemy.lastLocation;
    if(!clear(eye,approach))return true;
    Vector axis=r.base-anchor;axis.z=0;axis=axis.Normalize();
    Vector side(-axis.y,axis.x,0);
    for(float sign:{1.f,-1.f}){
        Vector post=anchor+side*(sign*31.f);
        Vector dest=post-Vector(0,0,6);
        if(!clear(dest,r.base+Vector(0,0,9)) || clear(dest,approach) || !floorAt(b,post))continue;
        TraceResult tr{};
        g_engfuncs.pfnTraceHull(v.origin+Vector(0,0,21),post+Vector(0,0,3),0,1,b->pEdict,&tr);
        if(tr.fAllSolid || tr.fStartSolid || tr.flFraction<1)continue;
        Vector delta=post-v.origin;delta.z=0;
        if(delta.Length()>5){
            float yaw=v.v_angle.y*.01745329252f;
            Vector step=delta.Normalize()*std::min(97.f,4.f*delta.Length());
            b->f_move_speed=step.x*std::cos(yaw)+step.y*std::sin(yaw);
            b->f_side_speed=step.x*std::sin(yaw)-step.y*std::cos(yaw);
        }
        return true;
    }
    return true;
}
inline Vector standing(const entvars_t& v);
inline int approachPad(int cap);
#include "vulpine_placement.h"
#include "vulpine_watch.h"
inline int guard(bot_t* b,job_struct& j) {
    if(!valid(b,j)) return JOB_TERMINATED;
    if(pressed(b)||b->nadePrimed) return JOB_UNDERWAY;
    if(b->pEdict->v.playerclass==TFC_CLASS_DEMOMAN)return protectDrop(b,j);
    const auto eye=b->pEdict->v.origin+b->pEdict->v.view_ofs;
    const Vector drop=j.origin+Vector(0,0,12);
    const Vector post=waypoints[j.waypoint].origin;
    if((post-b->pEdict->v.origin).Length()>48) {
        b->goto_wp=j.waypoint;
        b->f_side_route_time=b->f_think_time+1.0f;
        if(BotNavigateWaypoints(b,false)) return JOB_UNDERWAY;
        BlacklistJob(b,JOB_DEFEND_FLAG,2.0f);
        return JOB_TERMINATED;
    }
    b->f_current_wp_deadline=b->f_think_time+BOT_WP_DEADLINE;
    b->f_move_speed=b->f_side_speed=0;
    // If a door closes, keep the original post briefly before releasing it.
    if(!clear(eye,drop)){
        if(j.phase!=2){ j.phase=2; j.phase_timer=b->f_think_time+1.0f; }
        if(b->f_think_time<j.phase_timer) return JOB_UNDERWAY;
        BlacklistJob(b,JOB_DEFEND_FLAG,2.0f);
        return JOB_TERMINATED;
    }
    if(j.phase==2) j.phase=0;
    const Vector approach=indexOK(j.waypointTwo)?waypoints[j.waypointTwo].origin+Vector(0,0,10):drop;
    if(j.phase_timer<=b->f_think_time) {
        const bool watchLane=j.phase!=1 && indexOK(j.waypointTwo) && clear(eye,approach);
        BotSetFacing(b,watchLane?approach:drop);
        j.phase=watchLane?1:0;
        j.phase_timer=b->f_think_time+(watchLane?1.35f:0.82f);
    }
    return JOB_UNDERWAY;
}
// A map-authored trap covers the active capture pad. In the stock routine
// the first matching item_tfgoal can be a different stage's flag.
inline int holdCap(bot_t* b,job_struct& j) {
    if(!indexOK(j.waypoint)||!WaypointAvailable(j.waypoint,1)) return JOB_TERMINATED;
    if(pressed(b)||b->nadePrimed) return JOB_UNDERWAY;
    if(j.phase==0){
        j.waypointTwo=active(W_FL_TFC_FLAG_GOAL);j.phase=1;
    }
    if(!indexOK(j.waypointTwo)||!WaypointAvailable(j.waypointTwo,0)) return JOB_TERMINATED;
    return protectPad(b,j);
}
// Rank only FoXBot's active sentry markers. Static route probes
// stand in for possible attack angles, without polling hidden snipers.
struct Site {
    int id=-1, closeViews=0, longViews=0;
    bool seesPad=false;
    float value=-1.0e8f;
};
// Intake has one authored navigation point serving two windows.
struct IntakeBay { edict_t* player=nullptr; float spawn=0,last=0; int side=0; };
inline IntakeBay intake[32]{};
inline int freeBay(const bot_t* b){
    int mask=0;
    for(auto& mate:bots){
        if(&mate==b || !mate.is_used || !mate.pEdict || mate.current_team!=1 ||
            mate.pEdict->v.playerclass!=TFC_CLASS_ENGINEER)continue;
        if(mate.has_sentry && mate.sentryWaypoint==190 && mate.sentry_edict && !mate.sentry_edict->free){
            mask|=mate.sentry_edict->v.origin.x<-1492?1:2;continue;
        }
        int k=BufferedJobIndex(&mate,JOB_BUILD_SENTRY);
        if(k<0 || mate.job[k].waypoint!=190)continue;
        auto& bay=intake[&mate-bots];
        if(bay.player==mate.pEdict && bay.spawn==mate.last_spawn_time && bay.side)
            mask|=bay.side<0?1:2;
        else mask|=(&mate<b)?1:2;
    }
    return !(mask&1)?-1:!(mask&2)?1:0;
}
inline bool automaticReserved(const bot_t*,int);
inline bool reserved(const bot_t* b,int id) {
    if(VulpineAutomatic())return automaticReserved(b,id);
    if(id==190 && red(b))return freeBay(b)==0;
    // Match the stock build job's 300-unit proximity check.
    const float separation=usesDamLayout()?300.f:154.f;
    auto crowded=[id,separation](int spot) {
        return indexOK(spot) && (waypoints[spot].origin-waypoints[id].origin).Length()<separation;
    };
    for(auto& mate:bots) {
        if(&mate==b||!mate.is_used||mate.current_team!=b->current_team) continue;
        if(mate.has_sentry && crowded(mate.sentryWaypoint)) return true;
        int k=BufferedJobIndex(&mate,JOB_BUILD_SENTRY);
        if(k>=0 && crowded(mate.job[k].waypoint)) return true;
    }
    return false;
}
// Use both teams' actual access flags. Include sniper decks, high ground
// and ledge approaches. A single visible top or side of an SG counts.
// Require the central pad and a usable lane onto it from the actual
// sentry muzzle. A clear view down a side passage alone is insufficient.
inline bool spillGuard(int id){
    return usesDamLayout() && (id==867 || id==905 || id==709);
}
inline Vector finalShift(int id,Vector dir){
    return id==867 ? Vector(dir.y,-dir.x,0)*48.f : Vector(0,0,0);
}
inline bool spillLane(Vector gun,Vector heading){
    Vector eye=gun+Vector(0,0,6);
    Vector pad=waypoints[5].origin+Vector(0,0,10);
    Vector towards=pad-eye;towards.z=0;
    if(DotProduct(heading,towards.Normalize())<.35f || !clear(eye,pad) ||
       !clear(eye,eye+heading*100))return false;
    int open=0;
    for(float x:{-100.f,0.f,100.f})for(float y:{-110.f,-245.f})
        if(clear(eye,pad+Vector(x,y,0)))++open;
    return open>=2;
}
inline bool finalAim(int id,Vector gun,Vector direction){
    return !spillGuard(id) || spillLane(gun,direction*((waypoints[id].flags&W_FL_TFC_SENTRY_180)?1.f:-1.f));
}
inline Site rateSite(int id,int cap) {
    const auto p=waypoints[id].origin;
    const int aim=WaypointFindNearestAiming(p);
    if(!indexOK(aim))return {};
    Vector v=waypoints[aim].origin-p;v.z=0;
    if(v.Length()<1)return {};
    const Vector gun=p+v.Normalize()*64+(spillGuard(id)?finalShift(id,v.Normalize()):Vector(0,0,0));
    if(!finalAim(id,gun,v.Normalize()))return {};
    if(POINT_CONTENTS(gun)!=CONTENTS_EMPTY || !clear(p,gun))return {};
    const int team=waypoints[id].flags&W_FL_TEAM;
    const Vector forward=v.Normalize()*((waypoints[id].flags&W_FL_TFC_SENTRY_180)?1.f:-1.f);
    Site s;s.id=id;
    int tower=0;
    for(int i=0;i<num_waypoints;++i) {
        const int f=waypoints[i].flags;
        if(f&(W_FL_DELETED|W_FL_AIMING|W_FL_LADDER|W_FL_TFC_JUMP) ||
           !WaypointAvailable(i,1-team))continue;
        const Vector q=waypoints[i].origin;
        const Vector rel=q-gun;
        const float d=rel.Length2D();
        if(d<140 || d>4000)continue;
        Vector h=Vector(rel.x,rel.y,0).Normalize();
        if(d<1000) {
            if(s.closeViews<6 && DotProduct(forward,h)>.36f && clear(gun,q+Vector(0,0,8)))++s.closeViews;
            continue;
        }
        const Vector eye=q+Vector(0,0,27),side(-h.y*13,h.x*13,0);
        if(clear(eye,gun+Vector(0,0,12)) || clear(eye,gun+side) || clear(eye,gun-side)){
            ++s.longViews;
            if(f&W_FL_SNIPER || rel.z>92)++tower;
        }
    }
    if(indexOK(cap) && (waypoints[cap].origin-gun).Length()<900)
        s.seesPad=clear(gun,waypoints[cap].origin+Vector(0,0,10));
    const bool room=id==190||id==371||id==638;
    s.value=std::min(s.closeViews,4)*3.f-2.3f*s.longViews-2.4f*tower;
    if(!s.closeViews&&!s.seesPad)s.value-=40;
    if(room)s.value+=32;
    if(s.seesPad && team==1)s.value+=8;
    if(id==709)s.value+=10;
    return s;
}
#include "vulpine_build_history.h"
// Sentry spacing belongs to automatic navigation only. Compare the
// projected pedestals, not the Engineer's stance or the waypoint number.
inline bool overlapsGun(Vector p,Vector other){
    const auto delta=p-other;
    // Builder markers sit slightly higher than a built pedestal.
    return (std::fabs(delta.z)<48?delta.Length2D():delta.Length())<320.f;
}
inline bool plannedBase(const bot_t* b,int id,Vector& result){
    if(!indexOK(id))return false;
    if(const auto* room=stagePost(b,id)){result=room->base;return true;}
    if(!(waypoints[id].flags&W_FL_TFC_SENTRY) || !VulpinePost(id,b->current_team))return false;
    const Vector p=waypoints[id].origin;
    const int marker=WaypointFindNearestAiming(p);
    if(!indexOK(marker))return false;
    auto axis=sentryLine(b,id,waypoints[marker].origin-p);axis.z=0;
    if(axis.Length2D()<1)return false;
    result=p+axis.Normalize()*64.f;return true;
}
inline bool gunSpaceTaken(const bot_t* b,Vector base){
    if(!VulpineAutomatic())return false;
    const float now=b->f_think_time;
    for(auto& mate:bots){
        if(&mate==b || !mate.is_used || mate.current_team!=b->current_team ||
           !mate.pEdict || mate.pEdict->free)continue;
        auto* gun=mate.sentry_edict;
        if(mate.has_sentry && gun && !gun->free && gun->v.health>0 &&
           !(gun->v.flags&FL_KILLME) && overlapsGun(base,gun->v.origin))return true;
        if(mate.pEdict->v.health<=0 || mate.pEdict->v.deadflag!=DEAD_NO ||
           mate.pEdict->v.playerclass!=TFC_CLASS_ENGINEER)continue;
        const auto& wait=pendingSentries[&mate-bots];
        if(wait.player==mate.pEdict && wait.serial==mate.pEdict->serialnumber &&
           wait.team==mate.current_team && wait.graph==vulpineGraphRevision &&
           wait.spawn==mate.last_spawn_time && now>=wait.sent && now-wait.sent<9.f &&
           overlapsGun(base,wait.base))return true;
        int slot=BufferedJobIndex(&mate,JOB_BUILD_SENTRY);
        Vector at;
        if(slot>=0 && plannedBase(&mate,mate.job[slot].waypoint,at) && overlapsGun(base,at))return true;
    }
    if(!g_engfuncs.pfnFindEntityByString)return false;
    for(const char* cls:{"building_sentrygun","building_sentrygun_base"}){
        edict_t* e=nullptr;
        while((e=FIND_ENTITY_BY_CLASSNAME(e,cls)) && !FNullEnt(e)){
            if(e->free || (e->v.flags&FL_KILLME) || !overlapsGun(base,e->v.origin))continue;
            const bool pedestal=!std::strcmp(cls,"building_sentrygun_base");
            if(!pedestal && e->v.health<=0)continue;
            int team=BotTeamColorCheck(e);
            if(team<0)team=e->v.team-1;
            auto* owner=e->v.owner;
            for(int depth=0;team<0 && depth<2 && owner && !owner->free;depth++){
                if(owner->v.flags&(FL_CLIENT|FL_FAKECLIENT))team=owner->v.team-1;
                owner=owner->v.owner;
            }
            if(team==b->current_team || (pedestal && team<0))return true;
        }
    }
    return false;
}
inline bool projectedRoom(const bot_t* b){
    if(!VulpineAutomatic())return true;
    Vector dir;UTIL_MakeVectorsPrivate(b->pEdict->v.v_angle,dir,nullptr,nullptr);dir.z=0;
    return !gunSpaceTaken(b,b->pEdict->v.origin+dir.Normalize()*64.f);
}
inline bool automaticReserved(const bot_t* b,int id){
    Vector base;
    return plannedBase(b,id,base) && gunSpaceTaken(b,base);
}

struct Review {
    const edict_t* builder=nullptr;
    int phaseKey=-1, stage=-1, team=-1, avoid=-1;
    float next=0,until=0;
    Site sites[8]{};
    int count=0;
};
inline Review reviews[32]{};
inline void failedSite(bot_t* b,int id) {
    auto& r=reviews[b-bots];
    r.avoid=id;r.until=b->f_think_time+22.f;r.next=0;
}
inline int gateSite(const bot_t* b);
inline Site sentry(const bot_t* b) {
    Site best;
    const int tm=b->current_team;
    if(!usesDamLayout() || (tm!=1 && tm!=0) || !indexOK(b->current_wp))return best;
    const int cap=active(W_FL_TFC_FLAG_GOAL);
    if(!indexOK(cap))return best;
    auto& r=reviews[b-bots];float t=b->f_think_time;
    const int phaseKey=(WaypointAvailable(190,1)?1:0) | (WaypointAvailable(371,1)?2:0) | (WaypointAvailable(638,1)?4:0);
    if(r.phaseKey!=phaseKey || r.builder!=b->pEdict || r.team!=tm || r.stage!=cap || t>r.next || r.next>t+3 || r.count==0) {
        r.phaseKey=phaseKey;r.builder=b->pEdict;r.stage=cap;r.team=tm;r.next=t+2.5f;r.count=0;
        for(int i=0;i<num_waypoints && r.count<8;++i) {
            if(!(waypoints[i].flags&W_FL_TFC_SENTRY) || (waypoints[i].flags&(W_FL_AIMING|W_FL_DELETED)) ||
               !WaypointAvailable(i,tm))continue;
            auto s=rateSite(i,cap);if(s.id>=0)r.sites[r.count++]=s;
        }
    }
    int gate=gateSite(b);
    const auto* history=completedSites(b);
    int rank=9;
    for(int j=0;j<r.count;++j) {
        auto s=r.sites[j];int i=s.id;
        if(!WaypointAvailable(i,tm)|| !clear(waypoints[i].origin,waypoints[i].origin+Vector(0,0,4)) || reserved(b,i) || !route(b->current_wp,i,tm))continue;
        if(i==gate)return s;
        if(history && (i==190 || i==371 || i==638))s.value-=58.f;
        s.value-=rebuildCost(history,i);
        const bool blocked=i==r.avoid && r.until>t && r.until-t<=22.f;
        int order=siteRank(history,i)+(blocked?3:0);
        if(blocked)s.value-=400;
        s.value-=std::min(WaypointDistanceFromTo(b->current_wp,i,tm),3200)*.001f;
        if(order<rank || (order==rank && s.value>best.value)){best=s;rank=order;}
    }
    return best;
}
// Blue flag carriers may already know a sentry from direct contact or a
// FoXBot teammate report. Never search the entity list for unknown guns.
struct Bypass { int via=-1, normalHits=0, newHits=0, extra=0; };

// Walk the two shortest-path legs, reject loops or disabled links, and
// sample the first ~900 units at identical intervals on both routes.
// A single trace is an exposure estimate, not an SG damage prediction.
inline int exposure(int start,int via,int goal,const Vector& gun,int samples) {
    int src=start, dest=via;
    bool seen[MAX_WAYPOINTS]{};
    float remaining=100;
    int rays=0,hits=0;
    for(int step=0;step<96 && src!=goal;++step) {
        if(!indexOK(src)||seen[src]||!WaypointAvailable(src,0)) return -1;
        seen[src]=true;
        if(src==dest) dest=goal;
        const int next=WaypointRouteFromTo(src,dest,0);
        if(!indexOK(next)||!WaypointAvailable(next,0)) return -1;
        const auto a=waypoints[src].origin, b=waypoints[next].origin;
        const float len=(b-a).Length();
        if(((waypoints[src].flags|waypoints[next].flags)&
            (W_FL_PATHCHECK|W_FL_TFC_DETPACK_CLEAR|W_FL_TFC_DETPACK_SEAL))&&!clear(a,b)) return -1;
        while(remaining<=len && rays<samples) {
            const auto p=a+(b-a)*(remaining/len);
            if((p-gun).Length()<1350 && clear(gun,p+Vector(0,0,12))) ++hits;
            ++rays;remaining+=128;
        }
        remaining-=len;
        src=next;
    }
    return src==goal && rays==samples && (via==goal||seen[via])?hits:-1;
}
inline Bypass safer(int start,int goal,const Vector& gun) {
    Bypass out;
    if(!indexOK(start)||!indexOK(goal)) return out;
    const int direct=WaypointDistanceFromTo(start,goal,0);
    if(direct<440||direct>4500) return out;
    const int samples=std::min(7,1+(direct-110)/128);
    out.normalHits=out.newHits=exposure(start,goal,goal,gun,samples);
    if(out.normalHits<2) return out;
    int best=0,budget=14;
    int first=WaypointRouteFromTo(start,goal,0);
    for(int i=0;i<num_waypoints && budget>0;++i) {
        if(!normal(i)||!WaypointAvailable(i,0)||i==start||i==goal) continue;
        int leg=WaypointDistanceFromTo(start,i,0), tail=WaypointDistanceFromTo(i,goal,0);
        if(leg<105||leg>850||tail<0||tail>=direct-60) continue;
        int extra=leg+tail-direct;
        if(extra<0||extra>360||extra>direct/3 || first==WaypointRouteFromTo(start,i,0)) continue;
        --budget;
        int hits=exposure(start,i,goal,gun,samples);
        if(hits<0||hits+2>out.normalHits) continue;
        int value=135*(out.normalHits-hits)-extra;
        if(value>best) {out.via=i;out.newHits=hits;out.extra=extra;best=value;}
    }
    return out;
}
inline bool carrier(bot_t* b) {
    if(b->current_team!=0 || !b->bot_has_flag || !usesDamLayout() || !indexOK(b->goto_wp)
       || !(waypoints[b->goto_wp].flags&W_FL_TFC_FLAG_GOAL) || !WaypointAvailable(b->goto_wp,0)
       || b->branch_waypoint!=-1 || !indexOK(b->current_wp)) return false;
    const edict_t* gun=b->lastEnemySentryGun;
    if(FNullEnt(gun)||gun->free || gun->v.health<=0 || (gun->v.effects&EF_NODRAW)
       || std::strcmp(STRING(gun->v.classname),"building_sentrygun")!=0
       || BotTeamColorCheck(gun)!=1 || (gun->v.origin-b->pEdict->v.origin).Length()>1650) return false;
    auto choice=safer(b->current_wp,b->goto_wp,gun->v.origin+Vector(0,0,24));
    if(choice.normalHits<0) return false;
    if(choice.via>=0) b->branch_waypoint=choice.via;
    // With a known threat prefer the current route to a random detour.
    return true;
}
// Keep one trap and fan the other defenders out.
inline int stageIndex() {
    int result=-1;
    for(int i=0;i<3;++i) if(WaypointAvailable(i,0)) {
        if(result>=0) return -1;
        result=i;
    }
    return result;
}
// Acquire the first available gate before optional armour, wandering or
// other construction. Reservations are checked again when metal arrives.
inline int gateSite(const bot_t* b){
    if(!red(b))return stagedGateSite(b);
    if(!b->pEdict || b->pEdict->v.playerclass!=TFC_CLASS_ENGINEER || b->bot_has_flag ||
       b->has_sentry || !indexOK(b->current_wp))return -1;
    const int k=stageIndex();
    if(k<0)return -1;
    const int room[]={190,371,638};
    const int id=room[k]; const auto& r=reviews[b-bots];
    if(completedSites(b) || !WaypointAvailable(id,1) || (r.avoid==id && r.until>b->f_think_time && r.until-b->f_think_time<=22.f)
       || reserved(b,id))return -1;
    return id;
}
inline bool gateClaim(const bot_t* b){
    if(!b->pEdict || b->pEdict->v.playerclass!=TFC_CLASS_ENGINEER ||
        b->has_sentry || b->bot_has_flag || b->nadePrimed || b->pEdict->v.health<35)return false;
    if(!red(b)){
        const int k=BufferedJobIndex(b,JOB_BUILD_SENTRY);
        if(k>=0)return stagePost(b,b->job[k].waypoint)!=nullptr;
        if(!stagedDefender(b))return false;
        // Keep work per combat frame bounded on large maps.
        struct Check {unsigned key=0;const edict_t* who=nullptr;float until=0;int post=-1;};
        static Check cache[32]{};
        auto& c=cache[b-bots];float now=b->f_think_time;
        if(c.key!=vulpine::profiles::map.serial || c.who!=b->pEdict || now>=c.until || now+.21f<c.until)
            c={vulpine::profiles::map.serial,b->pEdict,now+.20f,stagedGateSite(b)};
        return c.post>=0 && !completedSites(b);
    }
    const int id=gateSite(b);
    return id>=0 && route(b->current_wp,id,b->current_team);
}
inline bool openingEngineer(bot_t* b){
    if(!b->pEdict || b->pEdict->v.playerclass!=TFC_CLASS_ENGINEER || !red(b))return false;
    struct Rush {const edict_t* player=nullptr;int stage=-1;float spawn=0,next=0;};
    static Rush rush[32]{};
    auto& r=rush[b-bots];float now=b->f_think_time;
    int k=stageIndex();
    if(k<0 || b->bot_has_flag || b->pEdict->v.health<35 || b->nadePrimed || !indexOK(b->current_wp))return false;
    if(b->has_sentry && indexOK(b->sentryWaypoint)&&WaypointAvailable(b->sentryWaypoint,1))return false;
    if(r.player==b->pEdict && r.stage==k && r.spawn==b->last_spawn_time && now<r.next && r.next-now<=.25f)return false;
    r={b->pEdict,k,b->last_spawn_time,now+.2f};
    return gateSite(b)>=0 || (b->has_sentry && indexOK(b->sentryWaypoint) && !WaypointAvailable(b->sentryWaypoint,1));
}
inline bool frontClass(int cls) {
    return cls==TFC_CLASS_DEMOMAN || cls==TFC_CLASS_PYRO ||
           cls==TFC_CLASS_MEDIC || cls==TFC_CLASS_SCOUT || cls==TFC_CLASS_SPY ||
           cls==TFC_CLASS_SOLDIER || cls==TFC_CLASS_HWGUY;
}
inline int choosePost(bot_t* b,int stage) {
    int pick=-1, cost=1000000;
    int rotation=(int(b-bots)+int(b->f_think_time/17))%3;
    for(int i=0;i<3;i++) {
        int wp=881+stage*6+2*((rotation+i)%3);
        if(!route(b->current_wp,wp,1)) continue;
        int score=i*10;
        for(auto& other:bots) {
            if(!other.is_used || &other==b || other.current_team!=1) continue;
            int j=BufferedJobIndex(&other,JOB_GUARD_WAYPOINT);
            if(j>=0 && other.job[j].waypoint==wp) score+=1000;
        }
        if(score<cost){pick=wp;cost=score;}
    }
    return pick;
}
inline bool pressure(bot_t* b) {
    if(!red(b) || !frontClass(b->pEdict->v.playerclass) || b->bot_has_flag) return false;
    int k=stageIndex();
    if(k<0) return false;
    if(BufferedJobIndex(b,JOB_DEFEND_FLAG)>=0) return true;
    if(b->pEdict->v.playerclass==TFC_CLASS_DEMOMAN) {
        constexpr int pads[]={198,439,734};
        if(BufferedJobIndex(b,JOB_PIPETRAP)>=0) return true;
        if(!capTaken(b) && route(b->current_wp,pads[k],1)) {
            if(auto* j=InitialiseNewJob(b,JOB_PIPETRAP)) {
                j->waypoint=pads[k];
                if(SubmitNewJob(b,JOB_PIPETRAP,j)) return true;
            }
        }
    }
    if(auto* j=InitialiseNewJob(b,JOB_GUARD_WAYPOINT)) {
        j->waypoint=choosePost(b,k);
        if(j->waypoint>=0) SubmitNewJob(b,JOB_GUARD_WAYPOINT,j);
    }
    return true;
}
// A reachable walkway can end just around a post from its marked site.
// Try a short dogleg on either side of it, requiring standing clearance
// and floor support in both directions. No writes to the waypoint graph.
inline bool siteLeg(const bot_t* b,Vector a,Vector z,Vector& corner){
    corner=z;
    if(firingWalk(b,a,z))return true;
    Vector d=z-a;d.z=0;
    if(d.Length2D()>242.f || d.Length2D()<25 || std::fabs(a.z-z.z)>18)return false;
    Vector side=Vector(-d.y,d.x,0).Normalize();
    for(float width:{32.f,-32.f,48.f,-48.f,64.f,-64.f}){
        for(float t:{.32f,.5f,.18f,.68f}){
            Vector pt,n;
            if(!terrain(b,a+(z-a)*t+side*width,pt,n) || std::fabs(pt.z-a.z)>14)continue;
            if(firingWalk(b,a,pt) && firingWalk(b,pt,z) &&
               firingWalk(b,z,pt) && firingWalk(b,pt,a)){corner=pt;return true;}
        }
    }
    return false;
}
// Keep the authored target and aim separate from its approach. Some
// legacy graphs have a valid SG marker with no incoming walk edges.
inline int approachSite(const bot_t* b,int id){
    const int team=b->current_team,from=b->current_wp;
    if(!indexOK(from) || !vulpine::profiles::usable(id,team))return -1;
    if(route(from,id,team))return id;
    if(!vulpine::profiles::active(b))return -1;
    // Assessors and navigation often ask for the same detour in one
    // frame. Cache only the staging node. Still sweep each actual step.
    struct Detour { unsigned profile; int from,to,team,via; float until; };
    static Detour detours[32][8]{};
    auto& saved=detours[b-bots][id%8];
    const float now=b->f_think_time;
    if(saved.profile==vulpine::profiles::map.serial && saved.from==from && saved.to==id &&
       saved.team==team && saved.until>now && saved.until<=now+.36f)return saved.via;
    const auto dest=waypoints[id].origin;
    int best=-1;
    float nearest=238.f;
    for(int i=0;i<num_waypoints;i++){
        if(i==id || !normal(i) || !WaypointAvailable(i,team))continue;
        const auto a=waypoints[i].origin;
        const auto delta=a-dest;
        const float length=delta.Length2D();
        if(length>=nearest || std::fabs(delta.z)>18 || !route(from,i,team))continue;
        Vector corner;
        if(!siteLeg(b,a,dest,corner))continue;
        nearest=length;best=i;
    }
    saved={vulpine::profiles::map.serial,from,id,team,best,now+.35f};
    return best;
}
inline bool buildReachable(const bot_t* b,int id){
    if(!indexOK(id) || !WaypointAvailable(id,b->current_team))return false;
    return WaypointRouteFromTo(b->current_wp,id,b->current_team)>=0 ||
        (vulpine::profiles::active(b) && approachSite(b,id)>=0);
}
inline int sentryBudget(const bot_t* b){return vulpine::profiles::active(b)?130:140;}
inline bool engineer(const bot_t* b) {
    return b && b->pEdict && b->pEdict->v.playerclass==TFC_CLASS_ENGINEER &&
        (b->current_team==0 || b->current_team==1) && !b->bot_has_flag &&
        (usesDamLayout() || (vulpine::profiles::active(b) && (vulpine::profiles::map.guns[b->current_team] || b->has_sentry)) ||
         (b->has_sentry && indexOK(b->sentryWaypoint) && b->sentry_edict && !b->sentry_edict->free));
}
// Close the last metres without running through the marker. Navigate only
// until the last level segment. Keep the old aim direction and compensate
// for residual foot position so a narrow sill does not move the gun.
enum Settle { Travel, Align, Ready, Stalled };
struct Builder {
    const edict_t* player=nullptr;
    int id=-1;float spawn=0,since=0,last=0,stopped=-1;
    Vector corner{0,0,0};
    float cornerUntil=-1;
};
inline Builder builds[32]{};
inline float moveSeconds[32]{};
// At low tick rates one input lasts long enough to carry the builder
// right over the mark. Limit the last correction to part of the error.
// Do not damp movement along the approach route.
inline Vector buildApproach(Vector delta,Vector velocity,float seconds,float limit){
    if(seconds>.090f)return delta.Normalize()*std::min(limit,delta.Length2D()*.78f/seconds);
    velocity.z=0;
    const Vector stop=delta-velocity*.065f;
    return stop.Normalize()*std::min(limit,stop.Length2D()*7.f);
}
// Finish the two real ladder approaches without oscillating at the top node.
inline bool window(int i){return usesDamLayout() && (i==190||i==371||i==638);}
inline bool roomLadder(bot_t* b,int id){
    if(!red(b) || (id!=190 && id!=371))return false;
    auto& v=b->pEdict->v;
    const int first=id==190?171:360;
    const Vector foot=waypoints[first].origin,top=waypoints[first+2].origin;
    Vector in=id==190?Vector(0,-1,0):Vector(-1,0,0);
    Vector side(-in.y,in.x,0);
    float across=DotProduct(foot-v.origin,side),forward=DotProduct(foot-v.origin,in);
    bool climb=v.movetype==MOVETYPE_FLY;
    if(std::fabs(across)>46 || forward< -22 || forward>70 ||
       v.origin.z<foot.z-14 || v.origin.z>top.z+30 || v.waterlevel>1 ||
       (!climb && forward< -2 && v.origin.z>=top.z-3))return false;
    auto& t=builds[b-bots];float now=b->f_think_time;
    if(t.id!=-id || t.player!=b->pEdict || t.spawn!=b->last_spawn_time ||
       t.last+.5f<now || now<t.last)t={b->pEdict,-id,b->last_spawn_time,now,now,-1};
    t.last=now;
    if(now-t.since>4.2f)return false;
    b->branch_waypoint=-1;b->f_pause_time=b->f_duck_time=0;
    b->f_dontEvadeTime=b->f_bunnyHopTime=now+.35f;
    b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
    v.button&=~(IN_JUMP|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT|IN_DUCK|IN_ATTACK|IN_ATTACK2);
    Vector goal=in*70+side*across;
    bool level=v.origin.z>=top.z-2;
    if(level) b->current_wp=first+2;
    BotSetFacing(b,v.origin+v.view_ofs+goal+Vector(0,0,climb&&!level?185:0));
    const float rad=v.v_angle.y*.01745329252f;
    Vector wish=in*(std::fabs(across)>21?35.f:climb?185.f:145.f)+side*std::clamp(across*5,-112.f,112.f);
    b->f_move_speed=wish.x*std::cos(rad)+wish.y*std::sin(rad);
    b->f_side_speed=wish.x*std::sin(rad)-wish.y*std::cos(rad);
    if(climb)v.button|=IN_FORWARD;
    return true;
}
inline bool recoverGate(bot_t* b,int id){
    if(!red(b)||!window(id))return false;
    struct Retry {int id=-1,count=0;float spawn=0,last=0;};
    static Retry retry[32]{};
    auto& r=retry[b-bots];
    float t=b->f_think_time;
    if(r.id!=id||r.spawn!=b->last_spawn_time||r.last>t||r.last+5<t)r={id,0,b->last_spawn_time,t};
    if(r.count>0 && t-r.last<.25f)return true;
    if(r.count>=2)return false;
    ++r.count;r.last=t;
    b->branch_waypoint=-1;b->f_current_wp_deadline=t+BOT_WP_DEADLINE;
    BotFindCurrentWaypoint(b);
    return true;
}
inline bool floorAt(const bot_t* b,Vector p){
    TraceResult tr{};
    g_engfuncs.pfnTraceHull(p+Vector(0,0,4),p-Vector(0,0,16),1,1,b->pEdict,&tr);
    return !tr.fStartSolid && !tr.fAllSolid && tr.flFraction<1 && tr.vecPlaneNormal.z>.72f;
}
inline Vector standing(const entvars_t& v){
    return v.origin+Vector(0,0,(v.flags&FL_DUCKING)?18.f:0.f);
}
inline Vector spillwayAim(){return Vector(-.14f,1,0).Normalize();}
inline Vector station(int id,int attempt,Vector dir){
    if(id==638 && usesDamLayout()){
        // Allow a full standing hull 60 units ahead of the gun while
        // keeping the low firing line above the angled sill at Y -2984.
        constexpr int centers[][2]={{2624,-3070},{2586,-3071},{2662,-3073},{2608,-3075},{2644,-3077}};
        const auto& c=centers[std::clamp(attempt,0,4)];
        const Vector gun{float(c[0]),float(c[1]),waypoints[638].origin.z};
        return gun-spillwayAim()*64;
    }
    if(spillGuard(id))return waypoints[id].origin+finalShift(id,dir);
    const Vector side(-dir.y,dir.x,0);
    if(!usesDamLayout() && !VulpineAutomatic()){
        // Preserve the author's firing line and try both sides of a post.
        constexpr int offsets[][2]={{0,0},{-6,22},{-6,-22},{-14,40},{-14,-40}};
        const auto& delta=offsets[std::clamp(attempt,0,4)];
        return waypoints[id].origin+dir*delta[0]+side*delta[1];
    }
    // Offsets inside the dry, level window apron. Leave the barrel
    // parallel to the original marker even after a lateral retry.
    constexpr int shift[][2]={{0,0},{-14,24},{-8,42},{-32,18},{8,32}};
    const auto& d=shift[std::clamp(attempt,0,4)];
    return waypoints[id].origin+dir*d[0]+side*d[1];
}
inline Vector bayStand(int side,int attempt){
    // Keep clear of both supply plates (Y 1210), the central path and
    // the lip of the open window. The build centre is 64 units out.
    constexpr int pos[][2]={{216,1112},{201,1068},{224,1330},{193,1290},{174,1116}};
    const auto& pt=pos[std::clamp(attempt,0,4)];
    return Vector(-1492.f+side*pt[0],pt[1],waypoints[190].origin.z);
}
inline bool insideSpillway(const bot_t* b){
    if(!red(b) || !indexOK(638))return false;
    Vector pos=standing(b->pEdict->v);
    return std::fabs(pos.z-waypoints[638].origin.z)<=15 &&
        ((pos.x>=2260 && pos.x<2560 && std::fabs(pos.y+3232)<=58) ||
         (pos.x>=2560 && pos.x<2864 && pos.y>=-3312 && pos.y<=-2980));
}
#include "vulpine_stage_gate.h"
inline bool fieldFootprint(const bot_t* b,Vector stand,Vector dir){
    const Vector base=stand+dir*64.f,lift(0,0,3);
    TraceResult sweep{};
    g_engfuncs.pfnTraceHull(stand+lift,base+lift,1,1,b->pEdict,&sweep);
    return !sweep.fStartSolid && !sweep.fAllSolid && sweep.flFraction>=1 &&
        floorAt(b,base) && !VulpineHazard(base-Vector(0,0,36)) &&
        POINT_CONTENTS(base-Vector(0,0,28))==CONTENTS_EMPTY;
}
inline Settle settle(bot_t* b,int id,int attempt=0,int side=0) {
    auto& v=b->pEdict->v;
    const float now=b->f_think_time;
    auto& r=builds[b-bots];
    if(roomLadder(b,id))return Align;
    const auto* room=stagePost(b,id);
    const int aim=room?id:WaypointFindNearestAiming(waypoints[id].origin);
    if(!indexOK(aim))return Stalled;
    Vector line=room?room->line():sentryLine(b,id,waypoints[aim].origin-waypoints[id].origin);line.z=0;
    if(line.Length2D()<(room?.95f:1.f))return Stalled;
    const bool gate=red(b) && window(id);
    const bool general=vulpine::profiles::active(b);
    const bool field=general && !room && !VulpineAutomatic();
    const Vector from=(gate||general)?standing(v):v.origin;
    const bool bay=gate && id==190 && side;
    if(bay)line=Vector(float(side),0,0);
    if(gate && id==638){
        line=spillwayAim();
        // Walk through the doorway before turning toward the firing slit.
        // The authored build marker is well to the side of this window.
        if(from.x>=2260 && from.x<2560 && std::fabs(from.y+3232)<=57 &&
           std::fabs(from.z-waypoints[629].origin.z)<13 && v.movetype!=MOVETYPE_FLY){
            Vector inside=waypoints[629].origin;
            Vector leg=inside-from;
            Vector step=from+leg.Normalize()*std::min(132.f,leg.Length());
            if(walkway(b,from,step)){walkTo(b,step);return Align;}
        }
    }
    Vector stand=room?room->placement(attempt)-line*64.f:bay?bayStand(side,attempt):station(id,attempt,line.Normalize());
    if(general){
        if((stand-from).Length2D()>278.f || v.movetype==MOVETYPE_FLY)return Travel;
        Vector adjusted,n;
        if(!terrain(b,stand,adjusted,n) || std::fabs(adjusted.z-stand.z)>23.f)return Stalled;
        stand=adjusted;
        if(field && !fieldFootprint(b,stand,line.Normalize()))return Stalled;
        if((stand-from).Length2D()>9.f){
            Vector corner;
            const bool holdCorner=VulpineAutomatic() || field;
            if(holdCorner){
                if(r.id!=id || r.player!=b->pEdict || r.spawn!=b->last_spawn_time ||
                   now-r.last>.55f || now<r.last)
                    r={b->pEdict,id,b->last_spawn_time,now,now,-1};
                if(now-r.since>4.6f)return Stalled;
                r.last=now;
                // Hold the chosen side of a column until the final walk
                // clears. Recalculating a new bend every frame can orbit it.
                if(r.cornerUntil>now && (r.corner-from).Length2D()>9 &&
                   !firingWalk(b,from,stand) && firingWalk(b,from,r.corner)){
                    walkTo(b,r.corner);return Align;
                }
                r.cornerUntil=-1;
            }
            if(siteLeg(b,from,stand,corner)){
                const bool bend=(corner-stand).Length2D()>1;
                if(holdCorner && bend){
                    r.corner=corner;
                    r.cornerUntil=now+std::min(1.7f,.35f+(corner-from).Length2D()/125.f);
                }
                if((stand-from).Length2D()>90.f || std::fabs(stand.z-from.z)>12.f || bend){
                    walkTo(b,corner);return Align;
                }
            }else if(holdCorner)return Travel;
        }
    }
    auto delta=stand-from;
    if(delta.Length2D()>(bay?400.f:gate && id==638?310.f:window(id)?224.f:102.f) || std::fabs(delta.z)>15 || v.movetype==MOVETYPE_FLY)
        return Travel;
    TraceResult tr{};
    const Vector lift(0,0,3);
    g_engfuncs.pfnTraceHull(from+lift,stand+lift,1,1,b->pEdict,&tr);
    if(tr.fStartSolid || tr.fAllSolid || tr.flFraction<1)
        return general && delta.Length2D()<32.f ? Stalled : Travel;
    if(window(id) && delta.Length2D()>102){
        for(int i=1;i<6;++i) if(!floorAt(b,from+delta*(i/6.f)))return Travel;
    }
    if(id!=r.id || r.spawn!=b->last_spawn_time || r.player!=b->pEdict ||
       now-r.last>.55f || now<r.last)r={b->pEdict,id,b->last_spawn_time,now,now,-1};
    if(now-r.since>4.6f)return Stalled;
    r.last=now;
    b->f_dontEvadeTime=b->f_bunnyHopTime=now+.35f;
    b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
    b->f_pause_time=b->f_duck_time=0;
    v.button&=~(IN_FORWARD|IN_BACK|IN_JUMP|IN_DUCK|IN_ATTACK|IN_ATTACK2|IN_MOVELEFT|IN_MOVERIGHT);
    delta.z=0;
    const bool automatic=general && VulpineAutomatic();
    // Face the actual base as we slow into the post. A small error in
    // foot position need not trigger another pass over the same mark.
    const Vector aimVec=(gate || (room && !automatic)?Vector(0,0,0):delta)+line.Normalize()*64;
    BotSetFacing(b,v.origin+v.view_ofs+aimVec);
    b->f_move_speed=b->f_side_speed=0;
    float dist=delta.Length2D();
    const bool spill=gate && id==638;
    // On the first approach the whole central strip is available. Stop
    // as soon as the projected base fits, even when approaching side-on.
    // Use a narrower strip on retries to keep blocked footprints distinct.
    const bool inStrip=spill && std::fabs(delta.x)<=(attempt?4.f:16.f) &&
                       std::fabs(delta.y)<=(attempt?2.f:5.f);
    if(spill?!inStrip:dist>(automatic?12.f:field?8.f:gate?7.f:general?6.f:4.5f)){
        r.stopped=-1;
        const float rad=v.v_angle.y*.01745329252f;
        if(automatic || field || spill){
            // Brake before the mark, including sideways drift out of
            // the Spillway doorway. Small corrections need no speed floor.
            Vector lead=v.velocity;lead.z=0;
            if(spill)lead=lead*(.045f/.065f);
            const float limit=spill?std::clamp(std::max(dist*3.8f,dist*6.f-46.f),20.f,225.f):225.f;
            const Vector wish=buildApproach(delta,lead,moveSeconds[b-bots],limit);
            b->f_move_speed=DotProduct(wish,Vector(std::cos(rad),std::sin(rad),0));
            b->f_side_speed=DotProduct(wish,Vector(std::sin(rad),-std::cos(rad),0));
            return Align;
        }
        const auto wish=delta.Normalize()*std::clamp(dist*3.5f,gate?52.f:24.f,128.f);
        b->f_move_speed=wish.x*std::cos(rad)+wish.y*std::sin(rad);
        b->f_side_speed=wish.x*std::sin(rad)-wish.y*std::cos(rad);
        return Align;
    }
    // At 64 units out, a five-degree turn plus five units of drift
    // could pass alignment yet miss the build footprint by over ten.
    const float minDot=spill?.999f:(gate||automatic)?.996f:.9986f;
    if(!(v.flags&FL_ONGROUND) || ((gate || general) && (v.flags&FL_DUCKING)) ||
        v.velocity.Length2D()>(spill?6:gate||general?15:10) || !linedUp(b,v.origin+v.view_ofs+aimVec,minDot)){
        r.stopped=-1;
        return Align;
    }
    if(r.stopped<0)r.stopped=now;
    return now>=r.stopped+(automatic || field || spill?.06f:.16f) ? Ready:Align;
}
inline bool buildingHere(const bot_t* b){
    if(!engineer(b) || b->currentJob<0 || b->currentJob>=JOB_BUFFER_MAX)return false;
    auto id=b->jobType[b->currentJob];
    if(id!=JOB_BUILD_SENTRY && id!=JOB_BUILD_TELEPORT && !(id==JOB_BUILD_DISPENSER && (red(b)||vulpine::profiles::active(b))))return false;
    auto& j=b->job[b->currentJob];
    if(id==JOB_BUILD_DISPENSER && indexOK(j.waypointTwo) &&
       (j.origin-b->pEdict->v.origin).Length()<315.f)return true;
    return j.phase>0 || (indexOK(j.waypoint) &&
        (waypoints[j.waypoint].origin-b->pEdict->v.origin).Length()<(usesDamLayout() && j.waypoint==638?310:window(j.waypoint)?225:vulpine::profiles::active(b)?280:103));
}
inline int metal(const bot_t* b) {
    const int i=weapon_defs[TF_WEAPON_SPANNER].iAmmo1;
    return i<0 || i>=MAX_AMMO_SLOTS ? 0 : b->m_rgAmmo[i];
}
struct Supply { float until=0; int avoid=-1; float next=0,steered=-1; };
inline Supply supply[32]{};
// The current graph node can still be on the stairs or in the doorway
// after the last few strides to the gun. Use the pack in the same bay.
// Select a complete refill circuit from the defended post. Shortage or
// temporary depletion of a close pack should not pull a guard across a map.
inline int localStock(const bot_t* b){
    if(!b->pEdict || !b->has_sentry || !b->sentry_edict || b->sentry_edict->free ||
       !vulpine::profiles::active(b) || !indexOK(b->sentryWaypoint) || !indexOK(b->current_wp))return -1;
    const int tm=b->current_team,post=b->sentryWaypoint;
    const auto at=waypoints[post].origin;
    const auto& rec=supply[b-bots];
    int chosen=-1;float best=1e8f;
    for(int i=0;i<num_waypoints;i++){
        if(!(waypoints[i].flags&W_FL_AMMO) || !vulpine::profiles::usable(i,tm))continue;
        auto d=waypoints[i].origin-at;
        if(d.Length()>950 || std::fabs(d.z)>108)continue;
        int out=WaypointDistanceFromTo(post,i,tm),back=WaypointDistanceFromTo(i,post,tm);
        if(out<0 || back<0 || out+back>2900)continue;
        float score=out+back+.55f*d.Length()+3*std::fabs(d.z);
        if(rec.avoid==i && rec.until>b->f_think_time && rec.until<=b->f_think_time+11)score+=265;
        if(score>=best || !route(b->current_wp,i,tm) || !route(i,post,tm) || !route(post,i,tm))continue;
        best=score;chosen=i;
    }
    return chosen;
}
inline int roomSupply(const bot_t* b){
    if(!usesDamLayout())return localStock(b);
    if(!red(b) || !b->has_sentry || !b->sentry_edict || b->sentry_edict->free ||
       !window(b->sentryWaypoint) || !WaypointAvailable(b->sentryWaypoint,1))return -1;
    const int i=b->sentryWaypoint==638?21:b->sentryWaypoint==371?15:
        (b->sentry_edict->v.origin.x < -1492?9:10);
    const auto& s=supply[b-bots];
    if((s.avoid==i && s.until>b->f_think_time) || !vulpine::profiles::plain(i) ||
       !(waypoints[i].flags&W_FL_AMMO) || !WaypointAvailable(i,1) || !route(b->current_wp,i,1))return -1;
    return i;
}
inline int bag(const bot_t* b) {
    const int inside=roomSupply(b);
    if(inside>=0)return inside;
    const int tm=b->current_team;
    const auto& old=supply[b-bots];
    const int paired=b->has_sentry?VulpineRefill(b->sentryWaypoint,tm):-1;
    if(indexOK(paired) && (old.avoid!=paired || old.until<=b->f_think_time) &&
       route(b->current_wp,paired,tm) && route(paired,b->sentryWaypoint,tm))return paired;
    int best=5001, pick=-1;
    // These are the B3 field and spawn supplies. 6 and 14 only give grenades.
    const bool local=usesDamLayout();
    for(int i=local?7:0;i<(local?30:num_waypoints);i++) {
        if((local && i==14) || !vulpine::profiles::plain(i) || !(waypoints[i].flags&W_FL_AMMO) || !WaypointAvailable(i,tm)) continue;
        int d=WaypointDistanceFromTo(b->current_wp,i,tm);
        if(d<0 || d>5000) continue;
        if(old.avoid==i && old.until>b->f_think_time && old.until<b->f_think_time+12) d+=2500;
        if(d<best && route(b->current_wp,i,tm)) {best=d;pick=i;}
    }
    return pick;
}
// Keep the Engineer on the gun while it needs repairs. The game
// doesn't populate max_health on every sentry, so remember observed health
// for this specific instance and level as a fallback.
inline bool liveGun(const bot_t* b) {
    auto* g=b->sentry_edict;
    return engineer(b) && b->has_sentry && g && !g->free && g->v.health>0 &&
           !(g->v.flags&FL_KILLME) && indexOK(b->sentryWaypoint) &&
           WaypointAvailable(b->sentryWaypoint,b->current_team) &&
           (!vulpine::profiles::onward() || VulpinePost(b->sentryWaypoint,b->current_team));
}
// A gate assignment ends with this particular gun or this objective.
inline bool gateDuty(const bot_t* b){
    if(!liveGun(b))return false;
    const auto* h=completedSites(b);
    return h && h->gate && !h->lost && h->latest==b->sentryWaypoint &&
        h->gun==b->sentry_edict && h->gunSerial==b->sentry_edict->serialnumber;
}
// A healthy level one or two is still unfinished. Read the gun model
// itself, including after a teammate upgrades it. Never infer a level from
// a wrench swing, a timer, a metal debit or the health of the base.
inline bool upgrading(const bot_t* b){
    if(!liveGun(b))return false;
    const auto model=b->sentry_edict->v.model;
    if(!model)return true;
    const char* name=STRING(model);
    const char* slash=std::strrchr(name,'/');
    return std::strcmp(slash?slash+1:name,"sentry3.mdl")!=0;
}
// An upgrade uses the same metal budget as building a new gun.
constexpr int upgradeCost=130; // BUILD_COST_SENTRYGUN in tf_defs.h
// Only one exit exists for each side of the current stage. Don't send
// another Engineer to build a duplicate or start a stranded entrance.
inline bool pairClaimed(const bot_t* b) {
    if(!engineer(b))return false;
    auto activePad=[&](const edict_t* e,int i){
        return e && !e->free && !(e->v.flags&FL_KILLME) && indexOK(i) &&
            WaypointAvailable(i,b->current_team);
    };
    for(const auto& m:bots){
        if(&m==b || !m.is_used || !m.pEdict || m.current_team!=b->current_team ||
           m.pEdict->v.playerclass!=TFC_CLASS_ENGINEER)continue;
        if(activePad(m.tpEntrance,m.tpEntranceWP)||activePad(m.tpExit,m.tpExitWP))return true;
        int j=BufferedJobIndex(&m,JOB_BUILD_TELEPORT);
        if(j>=0 && indexOK(m.job[j].waypoint) &&
           WaypointAvailable(m.job[j].waypoint,b->current_team))return true;
    }
    return false;
}
inline bool gateRun(const bot_t* b) {
    if(!engineer(b) || b->has_sentry || b->nadePrimed ||
       b->currentJob<0 || b->currentJob>=JOB_BUFFER_MAX ||
       b->jobType[b->currentJob]!=JOB_BUILD_SENTRY)return false;
    int i=b->job[b->currentJob].waypoint;
    return red(b)?(window(i) && WaypointAvailable(i,1)):stagePost(b,i)!=nullptr;
}
inline bool own(const bot_t* b,const job_struct& j){
    return liveGun(b) && j.object==b->sentry_edict;
}
struct Condition {
    const edict_t* gun=nullptr;
    int serial=0,model=0;
    float high=0,last=0;
};
inline Condition condition[32]{};
inline bool damaged(const bot_t* b) {
    if(!liveGun(b))return false;
    auto& h=condition[b-bots];
    const auto* g=b->sentry_edict;
    const auto& v=g->v;
    const float t=b->f_think_time;
    if(h.gun!=g || h.serial!=g->serialnumber || h.model!=v.modelindex || t<h.last)
        h={g,g->serialnumber,v.modelindex,0,t};
    h.last=t;
    h.high=std::max(h.high,v.health);
    const float full=v.max_health>0?v.max_health:std::max(100.f,h.high);
    return v.health+.5f<full;
}
// Count a lull from the last sighting, hit or loss of sentry health.
// A partial fill ends a routine top-up. Construction has its own budget.
struct Wave {
    edict_t* gun=nullptr;int serial=0,previous=0;
    float spawn=0,last=0,hp=0,quietAt=0,backUntil=0;
    bool fetching=false;
    float shortSince=-1;
    int model=-1;
    float swinging=-1,contact=-1;
    int ammunition=-1;
    int gunAmmo=-1;
    float ammoPause=0;
    // Track attempts separately from confirmed changes in the building.
    float firstMiss=-1;
    int approach=0;
};
inline Wave waves[32]{};
// Use the confirmed ammo channels from WeaponList. Metal alone does
// not report the shells and rockets consumed when restocking a sentry.
inline int engineerRounds(const bot_t* b,int weapon){
    const auto& def=weapon_defs[weapon];
    return def.iId==weapon && def.iAmmo1>=0 && def.iAmmo1<MAX_AMMO_SLOTS ?
        b->m_rgAmmo[def.iAmmo1]:-1;
}
inline int engineerShells(const bot_t* b){
    const int shells=engineerRounds(b,TF_WEAPON_SUPERSHOTGUN);
    return shells>=0?shells:engineerRounds(b,TF_WEAPON_SHOTGUN);
}
inline int engineerStock(const bot_t* b){
    return std::max(0,engineerShells(b))+std::max(0,engineerRounds(b,TF_WEAPON_RPG))+
        std::max(0,engineerRounds(b,TF_WEAPON_NAILGUN));
}
inline bool lowRounds(const bot_t* b){
    const int shells=engineerShells(b),rockets=engineerRounds(b,TF_WEAPON_RPG),
              nails=engineerRounds(b,TF_WEAPON_NAILGUN);
    return (shells>=0 && shells<=12) || (rockets>=0 && rockets<=5) || (nails>=0 && nails<=8);
}
inline void observeWave(bot_t* b){
    if(!liveGun(b))return;
    auto& w=waves[b-bots];auto* gun=b->sentry_edict;
    const float t=b->f_think_time,h=gun->v.health;
    int stock=metal(b);
    if(w.gun!=gun || w.serial!=gun->serialnumber || w.spawn!=b->last_spawn_time || t<w.last)
        w={gun,gun->serialnumber,stock,b->last_spawn_time,t,h,t+2.5f,0,false};
    if((b->enemy.ptr && b->enemy.f_lastSeen+.65f>t && b->enemy.f_seenDistance<1050) ||
       (b->visEnemyCount>0 && b->enemy.f_lastSeen+.8f>t) || b->f_injured_time+.5f>t || h<w.hp)
        w.quietAt=t+2.5f;
    const int ammo=engineerStock(b);
    if(w.fetching && (stock>w.previous || (w.ammunition>=0 && ammo>w.ammunition))){
        w.backUntil=t+5;w.fetching=false;
    }
    // Allow a brief patch with remaining metal. An unhealthy or stale
    // health reading must never pin a penniless builder to a level-one gun.
    if(upgrading(b) && stock<upgradeCost && damaged(b)){
        if(w.shortSince<0)w.shortSince=t;
    }else w.shortSince=-1;
    w.ammunition=ammo;
    if((damaged(b) && !upgrading(b)) || (stock>=200 && !lowRounds(b)))w.fetching=false;
    if(h!=w.hp || stock!=w.previous || gun->v.modelindex!=w.model || b->sentry_ammo!=w.gunAmmo){
        w.swinging=w.firstMiss=-1;w.contact=-1;w.ammoPause=0;
        w.approach=0;
    }
    w.gunAmmo=b->sentry_ammo;
    w.model=gun->v.modelindex;
    w.previous=stock;w.last=t;w.hp=h;
}
inline bool upgradeTrip(const bot_t* b){
    if(!upgrading(b) || metal(b)>=upgradeCost)return false;
    const auto& w=waves[b-bots];
    return metal(b)<2 || !damaged(b) || (w.gun==b->sentry_edict &&
        w.serial==b->sentry_edict->serialnumber && w.shortSince>=0 &&
        b->f_think_time>=w.shortSince+1.1f);
}
inline int defendedPad(const bot_t* b);
inline bool latePad(const bot_t* b);
inline bool guardGun(const bot_t* b);
inline bool afterLoss(const bot_t* b);
inline edict_t* dispenserAt(int cap);
inline bool urgentRepair(const bot_t* b);
inline bool replacePad(const bot_t* b);
// Blue uses the same device queue on B3 as on authored and generated
// maps. Red's dedicated B3 gate and capture-point routines stay separate.
inline bool deviceJobs(const bot_t* b){
    return (usesDamLayout() && b->current_team==0) || vulpine::profiles::active(b);
}
inline bool fieldBuilder(const bot_t* b){
    return engineer(b) && defendedPad(b)<0;
}
inline bool capOwner(const bot_t* b);
inline bool savingForPad(const bot_t* b){
    if(b->has_dispenser || metal(b)>=100 || !capOwner(b) || urgentRepair(b))return false;
    if(!replacePad(b) && waves[b-bots].quietAt>b->f_think_time)return false;
    return !dispenserAt(defendedPad(b));
}
inline bool livePad(const edict_t* e);
// Apply to every owner, independently of the selected gate post. A missing
// device may still be queued. Never cancel an in-progress construction.
inline bool finishedNest(const bot_t* b){
    return liveGun(b) && !upgrading(b) && b->has_dispenser &&
        livePad(b->tpEntrance) && livePad(b->tpExit);
}
inline bool postOwner(const bot_t* b){
    return liveGun(b) && !b->bot_has_flag && !upgrading(b) &&
        (finishedNest(b) || (BufferedJobIndex(b,JOB_BUILD_DISPENSER)<0 &&
           BufferedJobIndex(b,JOB_BUILD_TELEPORT)<0 && !savingForPad(b)));
}
inline bool needsMetal(const bot_t* b){
    if(!engineer(b))return false;
    int n=metal(b);
    if(!b->has_sentry)return n<sentryBudget(b);
    if(!liveGun(b))return n<181;
    if(upgrading(b))return upgradeTrip(b);
    if(damaged(b)&&n>=2)return false;
    if(!(red(b) || vulpine::profiles::active(b)))return n<181;
    const auto& w=waves[b-bots];float t=b->f_think_time;
    if(vulpine::profiles::active(b)){
        if(!b->has_dispenser)return n<100;
        if(!gateDuty(b) && (!livePad(b->tpEntrance) || !livePad(b->tpExit)))return n<125 && w.quietAt<=t;
        return n<40;
    }
    if(finishedNest(b) && !replacePad(b))return n<40;
    if(n<125 && fieldBuilder(b) && w.quietAt<=t &&
       (!b->has_dispenser || !b->tpEntrance || !b->tpExit))return true;
    return n<40 || (n<200 && w.quietAt<=t && (w.backUntil<=t || savingForPad(b)));
}
inline bool needsSupplies(const bot_t* b){
    if(needsMetal(b))return true;
    if(!engineer(b) || !lowRounds(b) || upgrading(b) || damaged(b))return false;
    if(!liveGun(b))return !gateClaim(b) && !afterLoss(b);
    const auto& w=waves[b-bots];
    if(supply[b-bots].next>b->f_think_time && supply[b-bots].next<=b->f_think_time+4)return false;
    // Restock between waves, or immediately if the shell reserve is
    // empty. After a pickup, resume wrenching before another top-up.
    return w.backUntil<=b->f_think_time &&
        (w.quietAt<=b->f_think_time || engineerShells(b)==0);
}
inline bool urgentRepair(const bot_t* b){
    return engineer(b) && metal(b)>=2 && damaged(b) && !upgradeTrip(b);
}
inline bool tending(const bot_t* b){
    if(!liveGun(b) || b->nadePrimed)return false;
    const int id=b->currentJob>=0 && b->currentJob<JOB_BUFFER_MAX ? b->jobType[b->currentJob]:JOB_NONE;
    return id==JOB_MAINTAIN_OBJECT || id==JOB_GET_AMMO || urgentRepair(b) || upgrading(b) || guardGun(b) ||
           (b->sentry_edict->v.origin-b->pEdict->v.origin).Length()<160;
}
inline bool upkeep(bot_t* b) {
    if(!engineer(b)) return false;
    if(BufferedJobIndex(b,JOB_BUILD_SENTRY)>=0) return true;
    observeWave(b);
    auto& rec=supply[b-bots];
    const float t=b->f_think_time;
    const bool urgent=urgentRepair(b),level=upgrading(b);
    if(!level && (!guardGun(b) || vulpine::profiles::active(b)) && deviceJobs(b) && !urgent && (BufferedJobIndex(b,JOB_BUILD_TELEPORT)>=0 ||
       BufferedJobIndex(b,JOB_BUILD_DISPENSER)>=0))return true;
    if(!urgent && needsSupplies(b) && (level || savingForPad(b) || rec.next<=t || rec.next>t+4 || metal(b)<40 || !b->has_sentry)) {
        const int have=BufferedJobIndex(b,JOB_GET_AMMO);
        if(have>=0){
            auto& j=b->job[have];
            int local=roomSupply(b);
            if(local>=0 && j.waypoint!=local){
                j.waypoint=local;j.phase=0;j.phase_timer=0;j.f_bufferedTime=t;
            }
            if((red(b) || vulpine::profiles::active(b))&&liveGun(b))waves[b-bots].fetching=true;
            return true;
        }
        if(auto* j=InitialiseNewJob(b,JOB_GET_AMMO)) {
            j->waypoint=bag(b);
            if(j->waypoint>=0 && SubmitNewJob(b,JOB_GET_AMMO,j)){
                if((red(b) || vulpine::profiles::active(b))&&liveGun(b))waves[b-bots].fetching=true;
                return true;
            }
        }
    }
    if(!liveGun(b) || metal(b)<2 || upgradeTrip(b))return level;
    const int activeJob=BufferedJobIndex(b,JOB_MAINTAIN_OBJECT);
    if(activeJob>=0 && !own(b,b->job[activeJob])){
        auto& task=b->job[activeJob];
        task.object=b->sentry_edict;task.waypoint=b->sentryWaypoint;
        task.phase=0;task.phase_timer=0;task.f_bufferedTime=t;
    }
    if(auto* j=InitialiseNewJob(b,JOB_MAINTAIN_OBJECT)) {
        j->object=b->sentry_edict;
        j->waypoint=b->sentryWaypoint;
        SubmitNewJob(b,JOB_MAINTAIN_OBJECT,j);
    }
    return urgent || level;
}
inline int servicePriority(const bot_t* b,const job_struct& j) {
    if(!own(b,j) || metal(b)<2 || upgradeTrip(b)) return INT_MIN;
    if(!urgentRepair(b) && !upgrading(b) &&
       (BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0 || BufferedJobIndex(b,JOB_DROWN_RECOVER)>=0 ||
        BufferedJobIndex(b,JOB_GET_UNSTUCK)>=0))return 210;
    if(urgentRepair(b))return 795;
    if(upgrading(b))return 793;
    if(vulpine::profiles::active(b)){
        if(needsSupplies(b))return 210;
        if(BufferedJobIndex(b,JOB_BUILD_DISPENSER)>=0 || BufferedJobIndex(b,JOB_BUILD_TELEPORT)>=0)return 690;
        return 791;
    }
    if(gateDuty(b))return needsSupplies(b)?210:791;
    if(needsSupplies(b) && lowRounds(b))return 210;
    if(finishedNest(b) && !needsSupplies(b))return 789;
    if(guardGun(b) && !needsMetal(b))return 772;
    if(postOwner(b) && !needsSupplies(b))return 769;
    if((red(b) || vulpine::profiles::active(b))&&metal(b)>=40){
        const auto& w=waves[b-bots];
        if(w.gun==j.object && (w.backUntil>b->f_think_time || w.quietAt>b->f_think_time))return 770;
    }
    if(metal(b)<40)return 210;
    if(b->enemy.ptr && (b->sentry_edict->v.origin-b->pEdict->v.origin).Length()<160)
        return 712;
    // Zero is also the uninitialised AmmoX value. It must not permanently
    // starve the teleporter queue when the game supplies no counter.
    if(b->sentry_ammo>0 && b->sentry_ammo<40)return 710;
    return 570; // higher than pursuing an enemy, lower than a teleporter
}
// The build marker gives the stable centre of the firing arc, including
// reverse builds. Avoid chasing the moving barrel as it scans left and right.
inline Vector rearOfGun(const bot_t* b,Vector gun){
    int id=b->sentryWaypoint;
    Vector rear=waypoints[id].origin-gun;rear.z=0;
    if(const auto* room=stagePost(b,id))return room->line()*(-1.f);
    if(id==638 && red(b))return spillwayAim()*(-1.f);
    if(id==190 && red(b) && (gun.x< -1650 || gun.x> -1334))
        return Vector(gun.x < -1492 ? 1.f : -1.f,0,0);
    if(window(id)||rear.Length2D()<1){
        int a=WaypointFindNearestAiming(waypoints[id].origin);
        if(!indexOK(a))return Vector(0,0,0);
        rear=waypoints[id].origin-waypoints[a].origin;rear.z=0;
    }
    return rear.Normalize()*(turnSentry(b,id)?1.f:-1.f);
}
inline bool repairStep(bot_t* b,Vector gun){
    auto& v=b->pEdict->v;
    Vector rear=rearOfGun(b,gun),side(-rear.y,rear.x,0);
    Vector rel=v.origin-gun;rel.z=0;
    if(rear.Length2D()<.9f || rel.Length2D()<1)return false;
    // floorAt and the shoulder sweep use the standing hull. Project the
    // crouched player back to standing height for these queries only.
    Vector start=v.origin;
    if(v.flags&FL_DUCKING)start.z+=18;
    gun.z=start.z;
    const float d=rel.Length2D();
    // Move around the collision box via the nearest shoulder, never through it.
    float angle=std::atan2(DotProduct(rel,side),DotProduct(rel,rear));
    const auto& w=waves[b-bots];
    const int attempt=w.approach;
    const float shoulder=attempt==1?.46f:attempt==2?-.46f:0.f;
    for(float offset : {shoulder,0.f,.54f,-.54f,1.05f,-1.05f,1.50f,-1.50f}){
        if(!floorAt(b,gun+(rear*std::cos(offset)+side*std::sin(offset))*42.f))continue;
        float turn=std::remainder(offset-angle,6.2831853f);
        if(std::fabs(turn)<.15f && d>=36 && d<=45)return true;
        float a=angle+std::clamp(turn,-.66f,.66f);
        const float radius=std::fabs(turn)>.67f?48.f:39.f;
        Vector step=gun+(rear*std::cos(a)+side*std::sin(a))*radius;
        Vector lift(0,0,3);
        TraceResult tr{};
        g_engfuncs.pfnTraceHull(start+lift,step+lift,0,1,b->pEdict,&tr);
        if(tr.fStartSolid||tr.fAllSolid||tr.flFraction<1||!floorAt(b,step))continue;
        const float yaw=v.v_angle.y*.01745329252f;
        Vector delta=step-start;
        Vector wish=delta.Normalize()*(d>84 && b->f_max_speed>0?b->f_max_speed:
            std::min(146.f,delta.Length2D()*4.6f));
        b->f_move_speed=wish.x*std::cos(yaw)+wish.y*std::sin(yaw);
        b->f_side_speed=wish.x*std::sin(yaw)-wish.y*std::cos(yaw);
        return true;
    }
    return false;
}
#include "vulpine_pickup_approach.h"
inline bool collectRoomMetal(bot_t* b,job_struct& j){
    if(j.phase || !indexOK(j.waypoint) || roomSupply(b)!=j.waypoint || !liveGun(b) || !needsSupplies(b))return false;
    auto& v=b->pEdict->v;
    auto from=standing(v),dest=waypoints[j.waypoint].origin;
    if(std::fabs(from.z-dest.z)>15 || v.movetype==MOVETYPE_FLY || !(v.flags&FL_ONGROUND))return false;
    dest.z=from.z;
    Vector leg=dest-from;
    float d=leg.Length2D();
    if(d>445)return false;
    Vector step=from+leg.Normalize()*std::min(128.f,d);
    if(!walkway(b,from,step) || !clear(from,dest))return false;
    walkTo(b,step,true);supply[b-bots].steered=b->f_think_time;
    if(d<11 && !(v.flags&FL_DUCKING)){
        b->f_move_speed=b->f_side_speed=0;
        b->current_wp=b->goto_wp=j.waypoint;
        j.phase=1;j.phase_timer=b->f_think_time+5.8f;
    }
    return true;
}
// The pedestal may intercept the trace to the head. A different building,
 // player, or a neighbouring gun is never evidence of tool contact.
inline bool ownPart(const bot_t* b,const edict_t* e){
    const auto* gun=b->sentry_edict;
    if(!e || e->free || !gun)return false;
    if(e==gun)return true;
    if(!e->v.classname || std::strcmp(STRING(e->v.classname),"building_sentrygun_base"))return false;
    auto delta=e->v.origin-gun->v.origin;
    return delta.Length2D()<12 && std::fabs(delta.z)<68 &&
        (!e->v.team || e->v.team==b->current_team+1);
}
inline int wrench(bot_t* b,job_struct& j) {
    if(!own(b,j) || metal(b)<2 || upgradeTrip(b)) return JOB_TERMINATED;
    if(b->nadePrimed) return JOB_UNDERWAY;
    b->f_dontEvadeTime=b->f_think_time+.25f;
    b->f_pause_time=0;
    if(usesDamLayout() || urgentRepair(b) || upgrading(b))b->branch_waypoint=-1;
    const auto& v=b->pEdict->v;
    Vector gun=j.object->v.origin;
    Vector aim=(j.object->v.absmin+j.object->v.absmax)*.5f;
    if((aim-gun).Length()>60)aim=gun;
    float d=(gun-v.origin).Length2D();
    if((gateDuty(b) || (red(b) && window(b->sentryWaypoint))) && d>100 && d<465 &&
       std::fabs(standing(v).z-waypoints[b->sentryWaypoint].origin.z)<15 && clear(standing(v),gun)){
        Vector dest=gun+rearOfGun(b,gun)*48;dest.z=standing(v).z;
        Vector a=standing(v),delta=dest-a;
        Vector step=a+delta.Normalize()*std::min(115.f,delta.Length());
        if(walkway(b,a,step)){walkTo(b,step);supply[b-bots].steered=b->f_think_time;return JOB_UNDERWAY;}
    }
    TraceResult toGun{};
    UTIL_TraceLine(v.origin+v.view_ofs,aim,ignore_monsters,b->pEdict,&toGun);
    if(d>112 || std::fabs(v.origin.z-gun.z)>80 || toGun.fStartSolid ||
       (toGun.flFraction<1 && !ownPart(b,toGun.pHit))) {
        if(vulpine::profiles::active(b)){
            const Vector stand=waypoints[b->sentryWaypoint].origin;
            Vector corner;
            if(d<334 && (stand-standing(v)).Length2D()>10 && siteLeg(b,standing(v),stand,corner)){
                walkTo(b,corner);return JOB_UNDERWAY;
            }
            b->goto_wp=approachSite(b,b->sentryWaypoint);
            if(!indexOK(b->goto_wp))return JOB_TERMINATED;
        }else b->goto_wp=b->sentryWaypoint;
        if(BotNavigateWaypoints(b,false)) return JOB_UNDERWAY;
        BlacklistJob(b,JOB_MAINTAIN_OBJECT,1.8f);
        return JOB_TERMINATED;
    }
    b->f_current_wp_deadline=b->f_think_time+BOT_WP_DEADLINE;
    b->f_bunnyHopTime=b->f_think_time+.6f;
    b->pEdict->v.button&=~(IN_ATTACK|IN_ATTACK2|IN_JUMP|IN_RELOAD);
    // A successful repair changes level, health, stock or ammunition.
    // Never infer contact from the input button. Hold a workable side
    // instead of orbiting to reach an abstract point behind the barrel.
    auto& w=waves[b-bots];
    observeWave(b);
    const float now=b->f_think_time;
    const bool structure=upgrading(b) || damaged(b);
    // Some servers stop sending the HUD ammunition count. After a
    // fruitless top-up, cover the gun and check stock again later.
    if(!structure && w.swinging>=0 && now-w.swinging>1.25f){
        w.ammoPause=now+5.f;w.swinging=w.firstMiss=w.contact=-1;
    }
    const bool work=structure || (now>=w.ammoPause && b->sentry_ammo>=0 && b->sentry_ammo<140);
    b->f_move_speed=b->f_side_speed=0;
    // A healthy Red gun is still a cover position. Keep the wrench trained
    // on the body. Don't use idle swings as evidence of a failed repair.
    const bool cover=b->current_team==1 && !b->bot_has_flag;
    if(!work && !cover && d<=62){
        w.firstMiss=-1;
        const auto rear=rearOfGun(b,gun);
        if(!b->enemy.ptr)BotSetFacing(b,v.origin+v.view_ofs-rear*160);
        return JOB_UNDERWAY;
    }
    Vector eye=v.origin+v.view_ofs;
    Vector face=aim+Vector(0,0,w.approach==1?0.f:w.approach==2?-4.f:9.f);
    BotSetFacing(b,face);
    if(b->current_weapon.iId!=TF_WEAPON_SPANNER)UTIL_SelectItem(b->pEdict,"tf_weapon_spanner");
    Vector fwd;UTIL_MakeVectorsPrivate(v.v_angle,fwd,nullptr,nullptr);
    bool close=d<=46 && (eye-face).Length()<=62;
    if(d<56 && (v.flags&FL_ONGROUND)){
        b->pEdict->v.button|=IN_DUCK;
        b->f_duck_time=now+.12f;
    }
    bool aligned=DotProduct(fwd,(face-eye).Normalize())>.962f;
    TraceResult hit{};
    if(d<=55 && aligned && g_engfuncs.pfnTraceLine)
        g_engfuncs.pfnTraceLine(eye,eye+fwd*64,0,b->pEdict,&hit);
    const bool body=aligned && !hit.fStartSolid && !hit.fAllSolid &&
        ownPart(b,hit.pHit) && hit.flFraction<=.98f;
    close=close || body;
    bool contact=body || (close && aligned && !hit.fStartSolid && !hit.fAllSolid &&
        !hit.pHit && clear(eye,face));
    if(!work && contact){w.firstMiss=-1;w.contact=-1;}
    if((work || !contact) && d<=55 && b->current_weapon.iId==TF_WEAPON_SPANNER){
        if(w.firstMiss<0)w.firstMiss=now;
        if(now-w.firstMiss>1.35f){
            w.firstMiss=now;w.approach=(w.approach+1)%3;
            w.contact=now+.36f;
        }
    }
    const auto rear=rearOfGun(b,gun);
    Vector rel=v.origin-gun;rel.z=0;
    const bool exposed=cover && !structure && d>1 && rear.Length2D()>.9f &&
                       DotProduct(rel,rear)<d*.84f;
    if(exposed && repairStep(b,gun) && std::hypot(b->f_move_speed,b->f_side_speed)>1)
        return JOB_UNDERWAY;
    if(w.contact>now || !close || (aligned && !contact)){
        if(!repairStep(b,gun) && d>42 && aligned)b->f_move_speed=std::min(108.f,4*(d-38));
    }else if(contact && (work || cover) && b->current_weapon.iId==TF_WEAPON_SPANNER){
        b->pEdict->v.button|=IN_ATTACK;
        if(work && w.swinging<0)w.swinging=now;
    }
    return JOB_UNDERWAY;
}
// Player calls use the existing buff job and normal equipment. Never
// redirect a carrier, an active builder, or a repair in progress.
inline bool mayAssist(const bot_t* b,const edict_t* patient){
    if(!b->is_used || !b->pEdict || b->pEdict==patient || b->pEdict->free ||
       b->pEdict->v.health<=0 || b->pEdict->v.deadflag!=DEAD_NO || b->bot_has_flag ||
       b->nadePrimed || !patient || patient->free || patient->v.health<=0 ||
       patient->v.team!=b->current_team+1 || patient->v.deadflag!=DEAD_NO ||
       (patient->v.origin-b->pEdict->v.origin).Length()>SUPPORT_MAX_CHASE_RANGE ||
       (b->enemy.ptr && b->enemy.f_seenDistance<250 && b->enemy.f_lastSeen+.5f>b->f_think_time))return false;
    int cls=b->pEdict->v.playerclass;
    if(cls==TFC_CLASS_MEDIC)return !MedicHasImmediateCombatThreat(b);
    return cls==TFC_CLASS_ENGINEER && !gateDuty(b) &&
           (!postOwner(b) || ((patient->v.origin-b->sentry_edict->v.origin).Length()<=100 &&
                            (patient->v.origin-b->pEdict->v.origin).Length()<=72)) && metal(b)>=20 && !urgentRepair(b) && !upgrading(b) &&
           !buildingHere(b) && !gateRun(b) && !PlayerIsInfected(patient) && PlayerArmorPercent(patient)<100;
}
inline int helpScore(const bot_t* b,const edict_t* patient){
    return mayAssist(b,patient) ? 785 : INT_MIN;
}
inline bool requested(const bot_t* b){
    return tactics(b) && b->f_support_request_time>b->f_think_time && b->support_requester_index>0 &&
           BufferedJobIndex(b,JOB_BUFF_ALLY)>=0;
}
inline bool heavy(const bot_t* b){
    return b->pEdict->v.playerclass==TFC_CLASS_HWGUY && !b->bot_has_flag && tactics(b);
}
inline bool closeInstead(const bot_t* b){
    if(!heavy(b)||b->nadePrimed || !b->enemy.ptr || b->enemy.ptr->free)return false;
    const auto& v=b->enemy.ptr->v;
    const bool underFire=b->f_injured_time+.68f>b->f_think_time;
    return (v.origin-b->pEdict->v.origin).Length()>cannonReach(b,underFire);
}
// Keep an engineer at a finished nest even on a frame with no maintenance
// ticket. Never pre-empt a device, a resource trip or an escape.
inline bool idleService(bot_t* b,int job){
    if(job!=JOB_NONE && job!=JOB_ROAM && job!=JOB_DEFEND_FLAG && job!=JOB_SEEK_WAYPOINT)return false;
    if(!liveGun(b) || b->bot_has_flag || b->nadePrimed || b->enemy.ptr ||
       metal(b)<2 || upgradeTrip(b) || (needsSupplies(b) && BufferedJobIndex(b,JOB_GET_AMMO)>=0) ||
       BufferedJobIndex(b,JOB_BUILD_TELEPORT)>=0 || BufferedJobIndex(b,JOB_BUILD_DISPENSER)>=0 ||
       BufferedJobIndex(b,JOB_GET_UNSTUCK)>=0 || BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0)return false;
    const auto& v=b->pEdict->v;
    auto delta=v.origin-b->sentry_edict->v.origin;
    if(!(v.flags&FL_ONGROUND) || v.waterlevel || delta.Length2D()>110 || std::fabs(delta.z)>70)return false;
    job_struct j{};j.waypoint=b->sentryWaypoint;j.object=b->sentry_edict;
    const bool worked=wrench(b,j)==JOB_UNDERWAY;
    if(worked)supply[b-bots].steered=b->f_think_time;
    return worked;
}
inline bool dispenser(const edict_t* e){
    return e && !e->free && e->v.classname && !(e->v.flags&FL_KILLME) &&
        !std::strcmp(STRING(e->v.classname),"building_dispenser");
}
inline int padTeam(const edict_t* e){
    if(!e || e->free || !e->v.classname || (e->v.flags&FL_KILLME) ||
       std::strcmp(STRING(e->v.classname),"building_teleporter"))return -1;
    int team=BotTeamColorCheck(e);
    if(team<0)team=e->v.team-1;
    if(team<0 && e->v.owner && !e->v.owner->free &&
       (e->v.owner->v.flags&(FL_CLIENT|FL_FAKECLIENT)))team=e->v.owner->v.team-1;
    if(team<0 && e->v.euser1 && !e->v.euser1->free &&
       (e->v.euser1->v.flags&(FL_CLIENT|FL_FAKECLIENT)))team=e->v.euser1->v.team-1;
    if(team<0)for(const auto& maker:bots){
        if(maker.is_used && maker.pEdict && !maker.pEdict->free &&
           maker.pEdict->v.playerclass==TFC_CLASS_ENGINEER &&
           (maker.tpEntrance==e || maker.tpExit==e)){team=maker.current_team;break;}
    }
    return team>=0 && team<MAX_TEAMS?team:-1;
}
inline bool hostilePad(const bot_t* b,const edict_t* e){
    const int team=padTeam(e),us=b->current_team;
    return team>=0 && us>=0 && us<MAX_TEAMS && team!=us &&
        !(team_allies[us]&(1<<team)) && e->v.health>0 && !(e->v.effects&EF_NODRAW);
}
inline bool enemyDepot(const bot_t* b,const edict_t* e){
    if(!dispenser(e) || b->current_team<0 || b->current_team>=MAX_TEAMS)return false;
    int tm=BotTeamColorCheck(e);
    if(tm<0)tm=e->v.team-1;
    if(tm<0 && e->v.owner && !e->v.owner->free)tm=e->v.owner->v.team-1;
    return tm>=0 && tm<MAX_TEAMS && tm!=b->current_team && !(team_allies[b->current_team]&(1<<tm));
}
#include "vulpine_entrances.h"
#include "vulpine_dispenser.h"
#include "vulpine_gate.h"
#include "vulpine_sites.h"
#include "vulpine_devices.h"
#include "vulpine_relay_orders.h"
#include "vulpine_spy.h"
#include "vulpine_branches.h"
#include "vulpine_drive.h"
#include "vulpine_walk.h"
} // namespace vulpine::ai
#endif
