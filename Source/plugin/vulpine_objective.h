// Modified for Vulpine on 2026-12-24.
// SPDX-License-Identifier: GPL-2.0-or-later
// Shared assignment for one visible, unclaimed attack flag. Server time only.
inline int stageIndex();
inline bool blueObjective(const bot_t* b){
    const auto& m=vulpine::profiles::map;
    return b && b->pEdict && (usesDamLayout() ||
       (vulpine::profiles::active(b) && m.attacker==0 &&
        (m.kind==vulpine::profiles::Assault || m.kind==vulpine::profiles::Shared)));
}
inline int blueStand(){return usesDamLayout()?stageIndex():vulpine::profiles::map.home[0];}
inline int bluePad(){return usesDamLayout()?(stageIndex()<0?-1:stageIndex()+3):vulpine::profiles::map.goal[0];}
inline bool specialist(const bot_t* b){
    const int c=b->pEdict->v.playerclass;
    return c==TFC_CLASS_ENGINEER || c==TFC_CLASS_SNIPER;
}
struct FlagDuty {
    unsigned level=0,graph=0;
    int home=-1,serial=0,runner=-1;
    edict_t* item=nullptr;
    Vector at{0,0,0};
    float last=-1,next=-1,since=-1,chosen=-1,progress=-1,best=1e6f;
    struct Life { edict_t* player=nullptr;int serial=0;float death=0,born=0; } life[32]{};
};
inline FlagDuty duty{};
inline bool waitingItem(const edict_t* e){
    return e && !e->free && !e->v.owner && !(e->v.effects&EF_NODRAW) &&
        !(e->v.flags&FL_KILLME) && e->v.solid!=SOLID_NOT;
}
inline bool afterOneLife(const bot_t& b,int i){
    const auto& a=duty.life[i];
    return a.player==b.pEdict && a.serial==b.pEdict->serialnumber &&
        b.f_killed_time>a.death && b.f_killed_time>=duty.since &&
        b.last_spawn_time>a.born && b.last_spawn_time>=b.f_killed_time;
}
inline void observeStand(edict_t* e,int home,float t){
    auto& d=duty;
    if(d.graph!=vulpineGraphRevision || d.level!=gateTime::level || d.home!=home ||
       t<d.last || d.item!=e || (e && (d.serial!=e->serialnumber || (d.at-e->v.origin).Length()>20))){
        d=FlagDuty{};d.graph=vulpineGraphRevision;d.level=gateTime::level;d.home=home;d.since=t;
        d.item=e;
        if(e){d.serial=e->serialnumber;d.at=e->v.origin;}
    }
    d.last=t;
    if(!e)return;
    int best=-1;float score=1e8f;
    // A loose item in water never turns a dry route into a swim.
    if(g_engfuncs.pfnPointContents && POINT_CONTENTS(d.at)<=CONTENTS_WATER){
        d.runner=-1;return;
    }
    for(int i=0;i<32;++i){
        auto& o=bots[i];auto* p=o.pEdict;
        if(!o.is_used || !p || p->free || o.current_team!=0)continue;
        auto& life=d.life[i];
        if(life.player!=p || life.serial!=p->serialnumber)
            life={p,p->serialnumber,o.f_killed_time,o.last_spawn_time};
        if(o.bot_has_flag || p->v.health<=0 || p->v.deadflag!=DEAD_NO || o.nadePrimed ||
           p->v.playerclass==TFC_CLASS_CIVILIAN || (specialist(&o) && !afterOneLife(o,i)))continue;
        const Vector delta=d.at-p->v.origin;
        float dist=delta.Length();
        if(dist>870 || (std::fabs(delta.z)>145 && dist<240) ||
           !clear(p->v.origin+p->v.view_ofs,d.at+Vector(0,0,6)))continue;
        if(spyExposed(&o,d.at))continue;
        // Renew a claim only if the retriever is getting closer.
        if(i==d.runner && dist+18<d.best){d.best=dist;d.progress=t;}
        // Favor a mobile runner when one actually has a clear pickup.
        // A lone Demoman can still recover the flag himself.
        float value=dist+(specialist(&o)?2200.f:p->v.playerclass==TFC_CLASS_SPY?1100.f:
            p->v.playerclass==TFC_CLASS_DEMOMAN?750.f:0.f);
        if(i==d.runner)value+=t-d.progress<2.2f?-165.f:950.f;
        if(value<score){best=i;score=value;}
    }
    if(d.runner!=best){
        d.runner=best;d.chosen=d.progress=t;
        d.best=best<0?1e6f:(bots[best].pEdict->v.origin-d.at).Length();
    }
}
// Stock A/D maps can leave every future flag solid and visible. Keep the
// active entity bound through a carry, death and return, even if another
// stage's flag becomes the nearest loose item. Never latch a guessed drop.
struct StandBinding {
    unsigned graph=0,level=0;
    int home=-1,serial=0;
    edict_t* item=nullptr;
    bool current(int h) const {
        return graph==vulpineGraphRevision && level==gateTime::level && h==home &&
            item && !item->free && item->serialnumber==serial && !(item->v.flags&FL_KILLME);
    }
};
inline StandBinding boundFlag{};
inline bool onStand(int home,const edict_t* item){
    if(!indexOK(home) || !waitingItem(item))return false;
    const Vector gap=item->v.origin-waypoints[home].origin;
    return gap.Length2D()<=96 && std::fabs(gap.z)<=64;
}
inline bool otherStand(int home,const edict_t* e){
    if(onStand(home,e))return false;
    for(int i=0;i<num_waypoints;i++){
        const auto flags=waypoints[i].flags;
        if(i!=home && (flags&W_FL_TFC_FLAG) && !(flags&(W_FL_DELETED|W_FL_AIMING)) &&
           onStand(i,e))return true;
    }
    return false;
}
inline void readObjective(const bot_t* b){
    if(!blueObjective(b) || !g_engfuncs.pfnFindEntityByString)return;
    const int home=blueStand();
    if(!indexOK(home)){duty=FlagDuty{};return;}
    float t=b->f_think_time;
    if(duty.home==home && duty.graph==vulpineGraphRevision && duty.level==gateTime::level &&
       t>=duty.last && t<duty.next && (!duty.item || (waitingItem(duty.item) &&
       duty.serial==duty.item->serialnumber && (duty.at-duty.item->v.origin).Length()<20)))return;
    if(t<duty.last || !boundFlag.current(home))boundFlag={};
    if(boundFlag.item){
        observeStand(waitingItem(boundFlag.item)?boundFlag.item:nullptr,home,t);
        duty.next=t+.10f;return;
    }
    edict_t *item=nullptr,*e=nullptr;
    while((e=FIND_ENTITY_BY_CLASSNAME(e,"item_tfgoal")) && !FNullEnt(e)){
        if(!waitingItem(e))continue;
        // Only the original dam graph numbers its homes by flag impulse.
        // On a relay graph the first Blue home can itself be waypoint 1.
        if(usesDamLayout() && e->v.impulse>=300 && e->v.impulse<=302 && home<3){
            if(!stageFlag(e) || e->v.impulse-300!=home)continue;
        }else if(!vulpine::profiles::objectiveItem(e,0)){
            if(usesDamLayout() || vulpine::profiles::map.kind!=vulpine::profiles::Shared ||
               !e->v.model || !gpGlobals || !gpGlobals->pStringBase ||
               !std::strstr(STRING(e->v.model),"flag"))continue;
        }
        if(otherStand(home,e))continue;
        if(!item || (e->v.origin-waypoints[home].origin).Length()<
                    (item->v.origin-waypoints[home].origin).Length())item=e;
    }
    if(onStand(home,item))boundFlag={vulpineGraphRevision,gateTime::level,home,item->serialnumber,item};
    observeStand(item,home,t);duty.next=t+.10f;
}
inline bool recoveryOwner(const bot_t* b){
    return !b->bot_has_flag && duty.runner>=0 && b==&bots[duty.runner] && duty.home==blueStand() &&
        duty.graph==vulpineGraphRevision && duty.level==gateTime::level && waitingItem(duty.item) &&
        duty.item->serialnumber==duty.serial && (duty.item->v.origin-duty.at).Length()<=20 && !spyExposed(b,duty.at);
}
inline bool unclaimedDrop(const bot_t* b){
    return blueObjective(b) && indexOK(duty.home) && duty.home==blueStand() &&
        duty.level==gateTime::level && duty.graph==vulpineGraphRevision && waitingItem(duty.item) &&
        (waypoints[duty.home].origin-duty.at).Length()>100;
}
inline bool suppressReturn(const bot_t* b){
    return b->current_team==0 && blueObjective(b) &&
           (!recoveryOwner(b) || !onStand(blueStand(),duty.item));
}
inline bool flagJobCurrent(const bot_t* b,const job_struct& j,int job){
    if(b->current_team || !blueObjective(b))return true;
    if(!recoveryOwner(b))return false;
    const int h=blueStand();
    if(job==JOB_GET_FLAG)return j.waypoint==h && onStand(h,duty.item);
    return j.object==duty.item && (j.origin-duty.item->v.origin).Length()<64 &&
           (j.waypoint!=h || onStand(h,duty.item));
}
// A committed movement action bypasses normal job reassessment. Retire
// every stale flag order before it can resume, including on the carrier.
inline void cancelOldPickups(bot_t* b){
    if(b->current_team || !blueObjective(b))return;
    const int h=blueStand();
    for(int k=0;k<JOB_BUFFER_MAX;++k){
        const int type=b->jobType[k];
        if((type!=JOB_GET_FLAG && type!=JOB_PICKUP_FLAG) || flagJobCurrent(b,b->job[k],type))continue;
        if(b->currentJob==k && b->goto_wp==b->job[k].waypoint){
            b->goto_wp=b->lastgoto_wp=b->branch_waypoint=-1;b->f_pause_time=0;
        }
        b->jobType[k]=JOB_NONE;b->job[k]={};
        b->job[k].waypoint=b->job[k].waypointTwo=-1;
    }
    if(!indexOK(h) || !suppressReturn(b))return;
    if(b->branch_waypoint==h)b->branch_waypoint=-1;
    if(!indexOK(bluePad()) || bluePad()==h)return;
    // Clear stale destinations even after the job that created one
    // has expired. Roaming and harassment can reissue a stored waypoint.
    for(int j=0;j<JOB_BUFFER_MAX;++j)
        if((b->jobType[j]==JOB_ROAM || b->jobType[j]==JOB_HARRASS_DEFENSE) &&
           b->job[j].waypoint==h)b->job[j].waypoint=bluePad();
    if(b->goto_wp==h){
        b->goto_wp=bluePad();b->lastgoto_wp=b->branch_waypoint=-1;b->f_pause_time=0;
    }
}
// Cache the initial blocking planes once for the full wave. The countdown
// identifies the relevant group. Its actual solid brushes determine release.
struct ReleaseDoor {
    edict_t* door=nullptr; int serial=0;
    Vector low{0,0,0},high{0,0,0},axis{0,0,0};
    bool blocked()const {
        if(!door || door->free || door->serialnumber!=serial || door->v.solid!=SOLID_BSP ||
           (door->v.flags&FL_KILLME))return false;
        const auto& v=door->v;
        const Vector shift=v.absmin-low;
        // Lifting doors can start well below the walkable floor.
        // Do not treat a few feet of travel as a clear crossing.
        if(v.velocity.Length2D()>1.f || std::fabs(v.velocity.z)>1.f)return true;
        if(std::fabs(axis.z)>.5f)return shift.Length()<54;
        return v.absmin.z<low.z+82 && v.absmax.z>low.z+28 &&
           std::fabs(shift.x)<std::max(40.f,(high.x-low.x)*.55f) &&
           std::fabs(shift.y)<std::max(40.f,(high.y-low.y)*.55f);
    }
};
struct GateGroup{
    unsigned level=0,graph=0;int home=-1,count=0;
    float release=-1,next=-1,last=-1;
    ReleaseDoor doors[12]{};
};
inline GateGroup assembly{};
// Include timed CTF exits when the launch side and opposing flag are
// both known. Never substitute a spawn door for a timed objective gate.
inline bool dualGate(){
    const auto& p=vulpine::profiles::map;
    return !usesDamLayout() && p.kind==vulpine::profiles::Capture &&
           indexOK(p.goal[0]) && indexOK(p.home[0]);
}
inline bool gateObjective(const bot_t* b){
    return blueObjective(b) || (vulpine::profiles::active(b) && dualGate());
}
inline int gateOrigin(){return dualGate()?vulpine::profiles::map.goal[0]:blueStand();}
inline bool activeBarrier(const bot_t* b){
    if(!gateObjective(b) || assembly.home!=gateOrigin() ||
       assembly.graph!=vulpineGraphRevision || assembly.level!=gateTime::level)return false;
    for(int i=0;i<assembly.count;i++)if(assembly.doors[i].blocked())return true;
    return false;
}
inline bool assembling(const bot_t* b){
    return !b->current_team && activeBarrier(b);
}

// All special jump paths, including legacy jobs, use this test before
// spending ammunition and again at takeoff. Test the standing player hull.
inline bool jumpRoom(const bot_t* b,const Vector& p){
    if(VulpineSpawnRoom(p))return true;
    if(!blueObjective(b))return false;
    int h=blueStand();
    if(!indexOK(h))return false;
    Vector d=p-waypoints[h].origin;
    return d.Length2D()<235 && std::fabs(d.z)<113;
}
// Select the authored map by its active objective coordinates. Other
// maps can have the same pad numbers.
inline bool spillwayPad(){
    return bluePad()==5 && indexOK(5) && (waypoints[5].origin-Vector(0,1632,4)).Length()<8 &&
           (waypoints[2].origin-Vector(3024,-1056,-1619)).Length()<9;
}
// Shared overhead clearance. Cache the entities, never their bounds or
// activation state. A moving hurt brush may be clear on the next attempt.
struct OverheadScan {
    unsigned level=0,graph=0;
    float updated=-1;
    struct Volume{edict_t* brush;int serial;};
    Volume zones[192]{};
    int count=0;
};
inline OverheadScan overheadScan{};
inline bool overheadDamage(const bot_t* b,Vector p,float rise,bool inFlight=false,Vector margin=Vector(0,0,0)){
    if(!g_engfuncs.pfnFindEntityByString || !g_engfuncs.pfnEntOffsetOfPEntity)return false;
    auto& scan=overheadScan;
    const float t=b->f_think_time;
    if(scan.graph!=vulpineGraphRevision || scan.level!=gateTime::level ||
       scan.updated<0 || t<scan.updated || t-scan.updated>.65f){
        scan.graph=vulpineGraphRevision;scan.level=gateTime::level;scan.updated=t;scan.count=0;
        for(const char* kind:{"trigger_hurt","func_rotating"}){
            edict_t* e=nullptr;
            while(scan.count<192 && (e=FIND_ENTITY_BY_CLASSNAME(e,kind)) && !FNullEnt(e)){
                if(e->free || e->v.dmg<=0)continue;
                scan.zones[scan.count++]={e,e->serialnumber};
            }
        }
    }
    for(int i=0;i<scan.count;++i){
        auto& z=scan.zones[i];auto* e=z.brush;
        if(e->free || z.serial!=e->serialnumber || e->v.dmg<=0 || e->v.solid==SOLID_NOT ||
           (e->v.flags&FL_KILLME))continue;
        const auto& a=e->v.absmin;const auto& h=e->v.absmax;
        if((inFlight?h.z<p.z-36-margin.z:a.z<=p.z+35) || a.z>p.z+37+rise+margin.z ||
           p.x<a.x-19-margin.x || p.x>h.x+19+margin.x ||
           p.y<a.y-19-margin.y || p.y>h.y+19+margin.y)continue;
        return true;
    }
    return false;
}
inline bool rotorZone(const bot_t* b,Vector p){
    // Check the complete player at an intermediate point in a jump.
    return overheadDamage(b,p,0,true);
}
// Test the full segment against hurt volumes. Even two individually
// safe endpoints can clip a blade on descent. Pad for curvature, server
// tick spacing and the drop from the nominal hull trace to the floor.
inline bool rotorSpan(const bot_t* b,Vector a,Vector z){
    const Vector d=(z-a)*.5f;
    return overheadDamage(b,a+d,0,true,Vector(std::fabs(d.x)+12.f,
        std::fabs(d.y)+12.f,std::fabs(d.z)+10.f));
}
inline bool rotorJump(const bot_t* b,Vector p){
    Vector run=b->pEdict->v.velocity*.48f;run.z=0;
    for(float f:{0.f,.33f,.67f,1.f})if(overheadDamage(b,p+run*f,78))return true;
    return false;
}
inline bool boostBlocked(const bot_t* b,const Vector& p){
    if(assembling(b) || jumpRoom(b,p) || rotorJump(b,p))return true;
    return !b->bot_has_flag && unclaimedDrop(b) && (p-duty.at).Length()<480;
}
inline bool sweepJump(const bot_t* b,const Vector& p,const Vector& q){
    if(!g_engfuncs.pfnTraceHull)return false;
    TraceResult tr{};
    g_engfuncs.pfnTraceHull(p,q,1,1,b->pEdict,&tr);
    return tr.flFraction>=1.f && !tr.fStartSolid && !tr.fAllSolid;
}
inline bool jumpHeadroom(const bot_t* b,Vector pos){
    return sweepJump(b,pos+Vector(0,0,3),pos+Vector(0,0,60));
}
// The first stride and an unobstructed aiming corridor are required
// as well as the parabolic hull trace. A high arc over a wall is not
// evidence that a player can get through a choke.
inline bool clearRunway(const bot_t* b,Vector from,Vector to){
    Vector d=to-from;d.z=0;
    if(d.Length2D()<1)return false;
    Vector approach=from+Vector(0,0,12);
    const float x=std::fabs(from.x);
    if(spillwayPad() && (to-waypoints[5].origin).Length()<4 && x>366 && x<740 &&
       std::fabs(from.y-1488)<76 && std::fabs(from.z-4+(x-368)*.62f)<18){
        // Follow the rising floor to the lip, with the same full hull
        // along both segments. The independent flight trace still runs.
        Vector crest(from.x>0?360.f:-360.f,from.y,24.f);
        return sweepJump(b,approach,crest) && sweepJump(b,crest,to+Vector(0,0,18));
    }
    if(!sweepJump(b,approach,approach+d.Normalize()*std::min(96.f,d.Length2D())))return false;
    return clear(approach,to+Vector(0,0,12));
}
inline bool legacyJump(const bot_t* b,Vector p,Vector end){
    if(!b->current_team && (!indexOK(bluePad()) || (end-waypoints[bluePad()].origin).Length()>4 ||
        !clearRunway(b,p,end)))return false;
    if(boostBlocked(b,p) || !jumpHeadroom(b,p))return false;
    float dz=end.z-p.z,peak=260.f;
    if(dz>=peak)return false;
    float k=2*peak-dz+2*std::sqrt(peak*(peak-dz));
    Vector last=p+Vector(0,0,3);
    for(int i=1;i<=24;++i){
        float t=i/24.f;
        Vector step=p+(end-p)*t+Vector(0,0,3+k*t*(1-t));
        if(rotorSpan(b,last,step) || !sweepJump(b,last,step))return false;
        last=step;
    }
    return true;
}

// Two-sided CTF does not share the attacking team's single stand.
// Preserve its normal carrier selection, but track the last-resort
// exception for each specialist independently on both sides.
inline bool lastResort(const bot_t* b,const edict_t* item){
    struct Sight{
        const edict_t *who=nullptr,*flag=nullptr;
        unsigned graph=0,level=0;
        int serial=0,team=-1;
        Vector at{0,0,0};
        float born=0,death=0,since=0;
    };
    static Sight seen[32]{};
    auto& s=seen[b-bots];
    if(!waitingItem(item) || s.who!=b->pEdict || s.graph!=vulpineGraphRevision ||
       s.level!=gateTime::level || item!=s.flag || item->serialnumber!=s.serial ||
       b->current_team!=s.team || (item->v.origin-s.at).Length()>20 || b->f_think_time<s.since){
        s={b->pEdict,item,vulpineGraphRevision,gateTime::level,item->serialnumber,b->current_team,
           item->v.origin,b->last_spawn_time,b->f_killed_time,b->f_think_time};return false;
    }
    return b->f_killed_time>s.death && b->last_spawn_time>s.born && b->last_spawn_time>=b->f_killed_time;
}
