// Modified for Vulpine on 2026-12-19.
// SPDX-License-Identifier: GPL-2.0-or-later
// Included in namespace vulpine::ai by vulpine_tactics.h.
// Use the normal build and detdispenser commands. Only the owning bot can
// fire its dispenser. Track the serial as edict slots can be reused.
struct PadWatch {
    edict_t *eng=nullptr,*unit=nullptr;
    int serial=0,cap=-1,attempt=0;
    float next=0,retry=0,born=0;
    Vector stand{0,0,0};
    float sent=0;
    int stock=0;
    bool repeated=false;
    float best=1e6f,progress=0;
    bool confirmed=false,replace=false;
    float alignedAt=-1;int choice=-1;
    float leaveUntil=0,life=0;
    Vector clearance{0,0,0};
};
inline PadWatch pads[32]{};
inline int approachPad(int cap){
    // Goals 3..5 are Blue only. Finish from the adjacent shared node.
    switch(cap){case 3:return 132;case 4:return 418;case 5:return 516;}
    return -1;
}
// The two known A/D maps have different goal brushes. Validate the
// active waypoint against the measured pad before enabling this behavior.
inline int padIndex(int cap){
    if(!indexOK(cap))return -1;
    if(usesDamLayout())return cap>=3 && cap<=5?cap-3:-1;
    if(!vulpine::profiles::available() || vulpine::profiles::map.kind!=vulpine::profiles::Assault || vulpine::profiles::map.attacker!=0 ||
       std::strcmp(STRING(gpGlobals->mapname),"dustbowl"))return -1;
    const Vector locations[]={Vector(2368,1696,-146),Vector(-1632,-1864,-82),Vector(544,768,36)};
    for(int k=0;k<3;k++)if((waypoints[cap].origin-locations[k]).Length()<42)return k;
    return -1;
}
inline int defendedPad(const bot_t* b){
    if(red(b))return active(W_FL_TFC_FLAG_GOAL);
    if(!vulpine::profiles::active(b) || (vulpine::profiles::map.kind!=vulpine::profiles::Assault && vulpine::profiles::map.kind!=vulpine::profiles::Shared))return -1;
    return vulpine::profiles::map.defend(b->current_team);
}
// Keep the gate post on every stage. Later objectives also keep
// ordinary guns until destroyed, except for a lost trap replacement.
inline bool latePad(const bot_t* b){
    return b->current_team==1 && padIndex(defendedPad(b))>=1;
}
// A replacement is due only after a *confirmed* cap device is lost.
 // A failed build, new stage or different engineer cannot inherit the job.
inline bool replacePad(const bot_t* b){
    if(!engineer(b) || b->has_dispenser)return false;
    const auto& a=pads[b-bots];
    return a.replace && a.eng==b->pEdict && b->f_think_time>=a.born &&
           a.cap>=0 && a.cap==defendedPad(b);
}
// A cap trap may briefly take a healthy gun owner away from the
// nest. Repair or a gate assignment preempts that trip. Leave far
// posts on guard duty on Dustbowl's later stages.
inline bool validPad(int cap);
inline bool capOwner(const bot_t* b){
    if(!liveGun(b) || upgrading(b) || damaged(b) || gateDuty(b))return false;
    const int cap=defendedPad(b);
    if(!validPad(cap))return false;
    return !latePad(b) || replacePad(b) ||
           (b->sentry_edict->v.origin-waypoints[cap].origin).Length()<950.f;
}
inline bool guardGun(const bot_t* b){
    if(gateDuty(b))return true;
    if(!liveGun(b) || !latePad(b))return false;
    if(!b->has_dispenser && capOwner(b) &&
       (BufferedJobIndex(b,JOB_BUILD_DISPENSER)>=0 || savingForPad(b)))return false;
    return !replacePad(b) || upgrading(b) || damaged(b) ||
        waves[b-bots].quietAt>b->f_think_time;
}
inline bool afterLoss(const bot_t* b){
    if(b->has_sentry || !engineer(b))return false;
    const auto* h=completedSites(b);
    return h && h->lost && (h->gate || latePad(b));
}
inline bool canPad(const bot_t* b){
    return capOwner(b);
}
inline bool onPadTask(const bot_t* b,const job_struct& j){
    return red(b) || (j.waypointTwo>=0 && j.waypointTwo==defendedPad(b) &&
           pads[b-bots].eng==b->pEdict && pads[b-bots].cap==j.waypointTwo);
}
inline Vector padCenter(int k){
    const Vector damPads[]={Vector(-1188,2416,-1832),Vector(1810,-832,-1480),Vector(0,1632,-12)};
    const Vector db[]={Vector(2368,1696,-180),Vector(-1632,-1864,-116),Vector(544,768,8)};
    return usesDamLayout()?damPads[k]:db[k];
}
// Preserve the measured layouts on the two authored maps. Other A/D
// goals use their active cap point, a dry stance and an accessible approach.
inline Vector deviceCenter(int cap) {
    int k=padIndex(cap);
    return k>=0?padCenter(k):waypoints[cap].origin-Vector(0,0,32);
}
inline bool validPad(int cap) {
    if(!indexOK(cap))return false;
    if(padIndex(cap)>=0)return true;
    return vulpine::profiles::available() && (vulpine::profiles::map.kind==vulpine::profiles::Assault || vulpine::profiles::map.kind==vulpine::profiles::Shared) &&
        vulpine::profiles::map.attacker>=0 && vulpine::profiles::map.destination(vulpine::profiles::map.attacker)==cap;
}
inline Vector inboundLane(int cap) {
    int t=vulpine::profiles::map.attacker;
    Vector fallback(1,0,0);
    if(t<0 || t>1 || !indexOK(cap) || !indexOK(vulpine::profiles::map.home[t]))return fallback;
    const auto center=waypoints[cap].origin;
    int i=vulpine::profiles::map.home[t];
    for(int n=0;n<num_waypoints && indexOK(i) && i!=cap;n++){
        auto delta=waypoints[i].origin-center;delta.z=0;
        if(delta.Length2D()>116)fallback=delta.Normalize();
        int j=WaypointRouteFromTo(i,cap,t);if(j==i)break;i=j;
    }
    return fallback;
}
inline Vector padCenterB4(int cap){
    const Vector centers[]={Vector(-1188,2416,0),Vector(1810,-832,0),Vector(0,1632,0)};
    return centers[cap-3];
}
// The three B4 plates have parallel sides. Intake faces the short
// bridge, while Turbines and Spillway face the stairs and ramp.
// Identify the issued graph and the footprint, independent of step height.
inline bool floodgatePlate(int cap){
    if(cap<3 || cap>5 || !intakeGraph())return false;
    return (waypoints[cap].origin-padCenterB4(cap)).Length2D()<=8;
}
// Dustbowl's last goal covers x=480..608 and y=704..832. Build on
// the flat runway immediately south of that trigger. Keep carrier
// timing and flag pickups referenced to the real goal, not the device.
inline bool onApproach(int cap,Vector delta){
    if(usesDamLayout() || floodgatePlate(cap) || delta.Length2D()<75 || delta.Length2D()>124)return false;
    int k=padIndex(cap);
    if(k==2)return std::fabs(delta.x)<=44 && delta.y<=-76 && delta.y>=-115;
    if(k>=0 || !validPad(cap))return false;
    const auto out=inboundLane(cap);
    const float dist=DotProduct(delta,out);
    return dist>=76 && dist<=115 && std::fabs(DotProduct(delta,Vector(-out.y,out.x,0)))<=44;
}
inline bool padDevice(const edict_t* e,int cap){
    if(!e || e->free || (e->v.flags&FL_KILLME) || !e->v.classname ||
       std::strcmp(STRING(e->v.classname),"building_dispenser") || !validPad(cap))return false;
    Vector d=e->v.origin-deviceCenter(cap);
    return (d.Length2D()<=73 || onApproach(cap,d)) && std::fabs(d.z)<62;
}
inline edict_t* dispenserAt(int cap){
    edict_t* e=nullptr;
    while((e=FIND_ENTITY_BY_CLASSNAME(e,"building_dispenser")) && !FNullEnt(e))
        if(padDevice(e,cap))return e;
    return nullptr;
}
inline bool watchingPad(const bot_t* b){
    const auto& a=pads[b-bots];
    return a.unit && b->pEdict==a.eng && a.unit==b->dispenser_edict &&
           a.unit->serialnumber==a.serial && padDevice(a.unit,a.cap);
}
// Sweep an incoming player's hull against the B3 live_pad brushes.
// Model bounds (including one unit of padding) are 160 x 160 x 30.
// A near miss must not cause a detonation just because it is close.
inline bool entersPad(int cap,const entvars_t& v,float& eta){
    const int kPad=padIndex(cap);
    if(!validPad(cap))return false;
    Vector off=v.origin-deviceCenter(cap);
    float end=.21f;eta=0;
    for(int k=0;k<3;k++){
        float half=k==2?(usesDamLayout()?15.f:(kPad==2?8.f:12.f))+((v.flags&FL_DUCKING)?18.f:36.f):
                   (usesDamLayout()?96.f:80.f);
        float x=off[k],speed=v.velocity[k];
        if(std::fabs(speed)<1.f){
            if(std::fabs(x)>half)return false;
            continue;
        }
        float a=(-half-x)/speed,z=(half-x)/speed;
        if(a>z)std::swap(a,z);
        eta=std::max(eta,a);end=std::min(end,z);
        if(eta>end)return false;
    }
    return true;
}
inline void watchPad(bot_t* b){
    if(!engineer(b))return;
    auto& a=pads[b-bots];
    const float t=b->f_think_time;
    if(!a.unit || (!a.confirmed && !b->has_dispenser && BufferedJobIndex(b,JOB_BUILD_DISPENSER)>=0))return;
    const bool same=a.eng==b->pEdict && t>=a.born;
    const bool alive=same && a.unit->serialnumber==a.serial &&
        padDevice(a.unit,a.cap) && a.unit->v.health>0;
    if(!alive){
        const int old=a.cap;
        const bool replace=same && a.confirmed && old>=0 && old==defendedPad(b);
        if(a.eng==b->pEdict && (b->dispenser_edict==a.unit ||
           (replace && !b->dispenser_edict))){
            b->has_dispenser=false;b->dispenser_edict=nullptr;b->f_dispenserDetTime=0;
        }
        a=PadWatch{};
        if(replace){
            a.eng=b->pEdict;a.cap=old;a.born=t;a.retry=t+.22f;a.replace=true;
        }
        return;
    }
    if(a.confirmed && !b->dispenser_edict){
        b->dispenser_edict=a.unit;b->has_dispenser=true;
    }
    if(!watchingPad(b))return;
    // Ignore the delayed "enemy used dispenser" response. Firing is
    // independent of the current job, including during remote repairs.
    b->f_dispenserDetTime=0;
    if(t<a.next || b->pEdict->v.health<=0)return;
    a.next=t+.012f;
    if(!WaypointAvailable(a.cap,1-b->current_team)){
        if(active(W_FL_TFC_FLAG_GOAL)<0)return;
        a.next=t+1;
        FakeClientCommand(b->pEdict,"detdispenser",nullptr,nullptr);
        return;
    }
    if(botdontshoot || a.unit->v.health<=0)return;
    edict_t *f=nullptr;
    while((f=FIND_ENTITY_BY_CLASSNAME(f,"item_tfgoal")) && !FNullEnt(f)){
        if(f->free || (usesDamLayout() && !stageFlag(f)))continue;
        const int known=padIndex(a.cap);
        if(known>=0 && f->v.impulse-300!=known)continue;
        if(known<0 && !f->v.owner && !vulpine::profiles::objectiveItem(f,1-b->current_team))continue;
        if(f->v.flags&FL_KILLME)continue;
        // The owner can be outside the defence area. Test from the actual
        // building so a wall or a player on the floor below cannot set it off.
        auto threat=[&](edict_t* blue,bool pickup){
            if(!blue || blue->free || blue->v.team!=2-b->current_team || blue->v.health<=0 ||
               blue->v.deadflag!=DEAD_NO || blue->v.solid==SOLID_NOT)return false;
            const auto& p=blue->v;
            const Vector source=a.unit->v.origin+Vector(0,0,14);
            if((source-p.origin).Length()>172)return false;
            if(!pickup){
                float eta=0;
                if(!entersPad(a.cap,p,eta))return false;
            }else{
                Vector d=f->v.origin-p.origin;
                const float speed2=DotProduct(p.velocity,p.velocity);
                const float approach=DotProduct(d,p.velocity);
                if(approach<0 && d.Length2D()>32)return false;
                float lead=speed2>1?std::clamp(approach/speed2,0.f,.22f):0.f;
                Vector closest=d-p.velocity*lead;
                if(closest.Length2D()>46 || std::fabs(closest.z)>48 ||
                   !clear(p.origin,f->v.origin+Vector(0,0,8)))return false;
            }
            TraceResult tr{};
            UTIL_TraceLine(source,p.origin,ignore_monsters,a.unit,&tr);
            return !tr.fStartSolid && !tr.fAllSolid && tr.flFraction>=1;
        };
        bool fire=false;
        if(f->v.owner)fire=threat(f->v.owner,false);
        else if(!(f->v.effects&EF_NODRAW) && f->v.solid!=SOLID_NOT){
            Vector off=f->v.origin-deviceCenter(a.cap);
            const float half=usesDamLayout()?80.f:64.f;
            if(std::fabs(off.x)<=half && std::fabs(off.y)<=half && std::fabs(off.z)<=48){
                for(int i=1;i<=gpGlobals->maxClients && !fire;++i)
                    fire=threat(INDEXENT(i),true);
            }
        }
        if(!fire)continue;
        a.next=t+.32f;
        FakeClientCommand(b->pEdict,"detdispenser",nullptr,nullptr);
        return;
    }
}

// Keep the job on a Red-accessible path. For Dustbowl the attacker's
// first goal node can only be entered from a Blue-only link. Walk the
// last short stretch from a connected node and require a route back.
inline int padAccess(const bot_t* b,int cap,Vector at){
    if(usesDamLayout()){
        const int via=approachPad(cap);
        return route(b->current_wp,via,1) && (!liveGun(b) || route(via,b->sentryWaypoint,1))?via:-1;
    }
    const int team=b->current_team;
    const bool needBack=liveGun(b) && !VulpineAutomatic();
    const int back=needBack?approachSite(b,b->sentryWaypoint):-1;
    if(needBack && !indexOK(back))return -1;
    int best=-1;float cost=1e9f;
    for(int i=0;i<num_waypoints;++i){
        if(!normal(i)||!vulpine::profiles::usable(i,team))continue;
        Vector a=waypoints[i].origin;
        float delta=(a-at).Length();
        if(delta>374 || std::fabs(a.z-at.z)>38)continue;
        int d=WaypointDistanceFromTo(b->current_wp,i,team);
        float score=delta*2.f+d;
        if(d<0 || score>=cost || !route(b->current_wp,i,team) || (needBack && !route(i,back,team)))continue;
        if(!firingWalk(b,a,at) || !firingWalk(b,at,a))continue;
        best=i;cost=score;
    }
    return best;
}
// Place the device near the actual pad center. Both the Engineer and the
// projected build point have to be supported, including on raised pads.
// Reserve a player-width way off the build stance before occupying the pad.
// Stay outside the future dispenser (24) plus the player's half-width (16).
inline bool padExit(const bot_t* b,Vector stand,Vector base,Vector& exit){
    Vector back=stand-base;back.z=0;
    if(back.Length2D()<55)return false;
    back=back.Normalize();
    Vector side(-back.y,back.x,0);
    Vector toward=liveGun(b)?b->sentry_edict->v.origin-stand:back;
    toward.z=0;
    if(DotProduct(side,toward)<0)side=side*(-1);
    for(float angle:{0.f,.7854f,-.7854f,1.5708f,-1.5708f}){
        Vector dir=back*std::cos(angle)+side*std::sin(angle);
        Vector dst,n;
        if(!terrain(b,stand+dir*92,dst,n) || std::fabs(dst.z-stand.z)>17 ||
           (dst-base).Length2D()<100)continue;
        bool room=true;
        for(int i=0;i<=6;++i){
            Vector diff=stand+(dst-stand)*(float(i)/6)-base;
            if(std::max(std::fabs(diff.x),std::fabs(diff.y))<42){room=false;break;}
        }
        if(!room)continue;
        TraceResult tr{};Vector lift(0,0,4);
        g_engfuncs.pfnTraceHull(stand+lift,dst+lift,0,1,b->pEdict,&tr);
        if(tr.fAllSolid || tr.fStartSolid || tr.flFraction<1 || !safePickupLeg(b,stand,dst))continue;
        exit=dst;return true;
    }
    return false;
}
inline bool padRoom(const bot_t* b,Vector stand,Vector base){
    Vector exit;return b->current_team!=1 || padExit(b,stand,base,exit);
}
inline bool padSpot(const bot_t* b,job_struct& j,PadWatch& a,bool newRoute){
    int k=padIndex(a.cap);
    if(!validPad(a.cap))return false;
    Vector origin=deviceCenter(a.cap);origin.z=waypoints[a.cap].origin.z;
    if(b->current_team==1 && floodgatePlate(a.cap)){
        // The middle of the footing can be a few units off the goal node.
        // Start 64 units behind it and keep all retries behind the target.
        const Vector front(0,a.cap==3?1.f:-1.f,0);
        const Vector center=padCenterB4(a.cap)+Vector(0,0,origin.z);
        constexpr float shift[]={0,24,-24,12,-12,0};
        for(int n=0;n<6;++n){
            const int i=(a.attempt+n)%6;
            const Vector base=center+Vector(shift[i],0,0)-front*(i>=3?8.f:0.f);
            Vector foot,stand,norm;
            if(!terrain(b,base,foot,norm) || norm.z<.97f || std::fabs(foot.z-origin.z)>10 ||
               !terrain(b,base-front*64,stand,norm) || norm.z<.97f || std::fabs(stand.z-foot.z)>2 ||
               !floorAt(b,stand) || !floorAt(b,foot) || !firingWalk(b,stand,foot) ||
               !padRoom(b,stand,foot))continue;
            if(!newRoute && ((stand-a.stand).Length2D()<12 ||
               !firingWalk(b,standing(b->pEdict->v),stand)))continue;
            TraceResult tr{};
            g_engfuncs.pfnTraceHull(foot+Vector(0,0,3),foot+Vector(0,0,2),0,1,b->pEdict,&tr);
            if(tr.fStartSolid || tr.fAllSolid || tr.flFraction<1)continue;
            const int via=newRoute?padAccess(b,a.cap,stand):j.waypoint;
            if(!indexOK(via))continue;
            a.attempt+=n;a.stand=stand;a.best=1e6f;a.progress=0;
            j.waypoint=via;j.waypointTwo=a.cap;j.origin=foot;
            return true;
        }
        return false;
    }
    const Vector stock[]={Vector(0,1,0),Vector(1,0,0),Vector(0,-1,0)};
    const Vector out=k<0?inboundLane(a.cap):usesDamLayout()?frontOfCap(k):stock[k];
    const Vector side(-out.y,out.x,0);
    if(!usesDamLayout() && (k==2 || (k<0 && a.attempt>0))){
        // Approach from the incoming lane on Dustbowl's last point
        // or after a rejected placement on another A/D objective.
        // Shift across the lane first. A player blocking the near side
        // of the last cap must not block every fallback stance too.
        constexpr float lateral[]={0,33,-33,-17,17,0};
        constexpr float depth[]={104,104,104,102,102,102};
        for(int n=0;n<6;n++){
            int i=(a.attempt+n-(k<0?1:0))%6;
            Vector base=origin+out*depth[i]+side*lateral[i];
            if(k==2 && i==1 && !newRoute && onApproach(a.cap,j.origin-origin)){
                // Offset from the actual rejected footprint, which can be
                // several units off the nominal center after braking.
                base=j.origin+side*(j.origin.x-origin.x>5.f?-33.f:33.f);
            }
            const Vector back=k==2 && i>=3 ? side*(i==4?1.f:-1.f) : out;
            if(k==2 && !newRoute && (base-j.origin).Length2D()<24)continue;
            Vector foot,stand,normal;
            if(!terrain(b,base,foot,normal) || normal.z<.97f ||
               !terrain(b,base+back*64.f,stand,normal) || normal.z<.97f ||
               std::fabs(stand.z-foot.z)>6 || !firingWalk(b,stand,foot))continue;
            if(k<0 && (std::fabs(foot.z-origin.z)>25 || !floorAt(b,foot) || !floorAt(b,stand) ||
               VulpineHazard(foot-Vector(0,0,36)) || VulpineHazard(stand-Vector(0,0,36)) ||
               !clear(foot,origin)))continue;
            TraceResult tr{};
            g_engfuncs.pfnTraceHull(foot+Vector(0,0,3),foot+Vector(0,0,2),0,1,b->pEdict,&tr);
            if(tr.fStartSolid || tr.fAllSolid || tr.flFraction<1)continue;
            if(!padRoom(b,stand,foot))continue;
            int via=newRoute?padAccess(b,a.cap,stand):j.waypoint;
            if(!indexOK(via) || (!newRoute && ((stand-a.stand).Length2D()<12 ||
                !firingWalk(b,standing(b->pEdict->v),stand))))continue;
            a.attempt+=n;a.stand=stand;a.best=1e6f;a.progress=0;
            j.waypoint=via;j.waypointTwo=a.cap;j.origin=foot;
            return true;
        }
        if(k==2)return false;
    }
    if(!usesDamLayout() && k>=0){
        // Dustbowl 1 and 2 slope down the approach. A centered base sits above
        // the build trace. Work from level ground on the low side, with
        // the 64-unit projection still inside the 128-unit goal square.
        constexpr float offsets[]={0,24,-24,12,-12,0};
        for(int n=0;n<6;++n){
            const int i=(a.attempt+n)%6;
            const Vector base=origin+out*(i<3?48.f:54.f)+side*offsets[i];
            Vector point,feet,norm;
            if(!terrain(b,base,point,norm) || norm.z<.95f ||
               !terrain(b,base+out*64,feet,norm) || norm.z<.98f ||
               std::fabs(feet.z-point.z)>8 || !firingWalk(b,feet,point) ||
               !padRoom(b,feet,point))continue;
            TraceResult tr{};
            g_engfuncs.pfnTraceHull(point+Vector(0,0,3),point+Vector(0,0,2),0,1,b->pEdict,&tr);
            if(tr.fStartSolid || tr.fAllSolid || tr.flFraction<1)continue;
            int via=newRoute?padAccess(b,a.cap,feet):j.waypoint;
            if(!indexOK(via) || (!newRoute && !firingWalk(b,standing(b->pEdict->v),feet)))continue;
            a.attempt+=n;a.stand=feet;a.best=1e6f;a.progress=0;
            j.waypoint=via;j.waypointTwo=a.cap;j.origin=point;
            return true;
        }
        return false;
    }
    if(VulpineAutomatic()){
        // Compute both ends of the build before committing to the walk.
        // Prefer the closest reachable stance that puts the base near
        // the center. Dry compact islands need shorter stance radii.
        const Vector from=standing(b->pEdict->v);
        float best=1e8f;int selected=-1,access=-1;Vector aim,at;
        const int team=b->current_team;
        for(int k=0;k<8;k++){
            float angle=k*.78539816f;
            const Vector radial=side*std::sin(angle)-out*std::cos(angle);
            for(float reach:{64.f,50.f,36.f}){
                Vector point,feet,n;
                if(!terrain(b,origin+radial*(reach-64.f),point,n) || n.z<.97f ||
                   std::fabs(point.z-origin.z)>14 ||
                   !terrain(b,origin+radial*reach,feet,n) || n.z<.95f ||
                   std::fabs(feet.z-point.z)>12 || !firingWalk(b,feet,point))continue;
                if(a.attempt && k==a.choice && (feet-a.stand).Length2D()<17)continue;
                TraceResult tr{};
                g_engfuncs.pfnTraceHull(point+Vector(0,0,3),point+Vector(0,0,2),0,1,b->pEdict,&tr);
                if(tr.fStartSolid || tr.fAllSolid || tr.flFraction<1)continue;
                if(!padRoom(b,feet,point))continue;
                const float gap=(feet-from).Length();
                bool local=gap<378 && firingWalk(b,from,feet);
                if(!newRoute && !local)continue;
                int via=newRoute?padAccess(b,a.cap,feet):j.waypoint;
                if(!indexOK(via))continue;
                int path=WaypointDistanceFromTo(b->current_wp,via,team);
                if(!local && path<0)continue;
                float cost=(local?gap:path+60.f+(waypoints[via].origin-feet).Length())+
                    (64.f-reach)*1.4f+(1+DotProduct(radial,out))*11.f;
                if(cost<best){best=cost;selected=k;access=via;at=feet;aim=point;}
                break;
            }
        }
        if(selected<0)return false;
        a.choice=selected;a.stand=at;a.best=1e6f;a.progress=0;
        j.waypoint=access;j.waypointTwo=a.cap;j.origin=aim;
        return true;
    }
    for(int n=0;n<6;n++){
        const int i=(a.attempt+n)%6;
        const Vector back=i<3?-out:i==3?side:i==4?-side:out;
        const float rear=k<0?36.f:usesDamLayout()?68.f:43.f;
        const float distance=i<3?rear:(k<0?38.f:usesDamLayout()?55.f:90.f);
        const float shift=(i==1?1.f:i==2?-1.f:0.f)*(usesDamLayout()?24.f:21.f);
        const Vector target=origin+back*(distance-64.f)+side*shift;
        Vector floor,stand,normal;
        if(!terrain(b,target,floor,normal) || std::fabs(floor.z-origin.z)>14 ||
           !terrain(b,target+back*64,stand,normal) || std::fabs(stand.z-floor.z)>15 ||
           VulpineHazard(floor-Vector(0,0,36)) || VulpineHazard(stand-Vector(0,0,36)) ||
           !firingWalk(b,stand,floor) || !padRoom(b,stand,floor))continue;
        int via=newRoute?padAccess(b,a.cap,stand):j.waypoint;
        if(!indexOK(via) || (!newRoute && !firingWalk(b,standing(b->pEdict->v),stand)))continue;
        if(!newRoute && (stand-a.stand).Length2D()<12.f)continue;
        a.attempt+=n;a.stand=stand;a.best=1e6f;a.progress=0;
        j.waypoint=via;j.waypointTwo=a.cap;j.origin=floor;
        return true;
    }
    return false;
}
inline int padPriority(const bot_t* b,const job_struct& j){
    const int cap=j.waypointTwo;
    if(!engineer(b) || !onPadTask(b,j) || !indexOK(cap) || !indexOK(j.waypoint) ||
       (usesDamLayout()?approachPad(cap)!=j.waypoint:defendedPad(b)!=cap) ||
       !WaypointAvailable(cap,1-b->current_team) || !WaypointAvailable(j.waypoint,b->current_team) ||
       j.f_bufferedTime<=b->f_killed_time || b->has_dispenser)return INT_MIN;
    if(j.phase>0)return INT_MAX;
    if(cap!=defendedPad(b) || !canPad(b) || upgrading(b) || metal(b)<100 || urgentRepair(b) ||
       b->f_think_time>j.f_bufferedTime+48 || !indexOK(b->current_wp))return INT_MIN;
    if(BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0 || b->nadePrimed)return 410;
    return 797;
}
inline bool queuePad(bot_t* b){
    if(!canPad(b) || upgrading(b) || b->has_dispenser || metal(b)<100 ||
       urgentRepair(b) || b->nadePrimed || !indexOK(b->current_wp) ||
       BufferedJobIndex(b,JOB_BUILD_DISPENSER)>=0)return false;
    const int sentry=BufferedJobIndex(b,JOB_BUILD_SENTRY);
    if(sentry>=0 && ((!replacePad(b) && !afterLoss(b)) || b->job[sentry].phase))return false;
    const int tele=BufferedJobIndex(b,JOB_BUILD_TELEPORT);
    if(tele>=0 && b->job[tele].phase>0)return false;
    float now=b->f_think_time;
    auto& a=pads[b-bots];
    const int cap=defendedPad(b);
    if(cap<0)return false;
    if(a.eng!=b->pEdict || a.cap!=cap || a.born>now)a={b->pEdict,nullptr,0,cap,0,0,0,now};
    if(a.unit || now<a.retry)return false;
    const auto& w=waves[b-bots];
    if(liveGun(b) && w.gun==b->sentry_edict && w.quietAt>now &&
       ((immediateThreat(b) && b->enemy.f_lastSeen+.55f>now) || b->f_injured_time+.6f>now ||
        damaged(b)))return false;
    for(auto& mate:bots){
        if(&mate==b || !mate.is_used || mate.current_team!=b->current_team || !engineer(&mate) ||
           mate.pEdict->v.health<=0)continue;
        int h=BufferedJobIndex(&mate,JOB_BUILD_DISPENSER);
        if(h>=0 && mate.job[h].waypointTwo==cap)return false;
        if(usesDamLayout() && !replacePad(b) && !latePad(b) && window(b->sentryWaypoint) && !mate.has_dispenser && !urgentRepair(&mate) &&
           liveGun(&mate) && !upgrading(&mate) && !window(mate.sentryWaypoint) && metal(&mate)>=100 &&
           route(mate.current_wp,approachPad(cap),1) && pads[&mate-bots].retry<=now &&
           waves[&mate-bots].quietAt<=now)return false;
    }
    if(dispenserAt(cap))return false;
    auto* j=InitialiseNewJob(b,JOB_BUILD_DISPENSER);
    if(!j)return false;
    if(!padSpot(b,*j,a,true)){a.retry=now+.36f;return false;}
    return SubmitNewJob(b,JOB_BUILD_DISPENSER,j);
}
inline bool serviceCrossing(bot_t* b,int access);
// Dustbowl's final capture trigger is surrounded by a flat approach.
// A dispenser projects 64 units from the Engineer. As soon as that
// arc intersects a clear patch in the lane, brake and use it. Keep
// the chosen facing while turning, and check the actual projection
// again after braking. A rejected build uses a different fixed site.
inline bool catchFinalLane(const bot_t* b,const Vector& from,job_struct& j,PadWatch& a){
    if(a.choice>=0 || usesDamLayout() || padIndex(a.cap)!=2 || !onApproach(a.cap,j.origin-deviceCenter(a.cap)) ||
       !(b->pEdict->v.flags&FL_ONGROUND) || std::fabs(from.z-j.origin.z)>10 ||
       (from-a.stand).Length2D()<=14)return false;
    Vector toward=j.origin-from;toward.z=0;
    if(toward.Length2D()>124)return false;
    const auto center=deviceCenter(a.cap);
    const Vector tries[]={toward.Normalize(),Vector(0,1,0),Vector(0,-1,0),
                          Vector(1,0,0),Vector(-1,0,0)};
    for(const auto& dir:tries){
        Vector base=from+dir*64,foot,normal;
        const auto gap=base-center;
        if(dir.Length2D()<.99f || !onApproach(a.cap,gap) || std::fabs(gap.x)>39 ||
           gap.y< -111 || gap.y> -100 || !terrain(b,base,foot,normal) || normal.z<.97f ||
           std::fabs(foot.z-from.z)>6 || !floorAt(b,foot) || !floorAt(b,from) ||
           !firingWalk(b,from,foot))continue;
        TraceResult tr{};
        g_engfuncs.pfnTraceHull(foot+Vector(0,0,3),foot+Vector(0,0,2),0,1,b->pEdict,&tr);
        if(tr.fStartSolid || tr.fAllSolid || tr.flFraction<1)continue;
        if(b->pEdict->v.velocity.Length2D()<=17){
            a.stand=from;a.choice=0;j.origin=foot;
        }
        return true;
    }
    return false;
}
inline int placePad(bot_t* b,job_struct& j){
    const int cap=j.waypointTwo;
    auto& a=pads[b-bots];
    if(padPriority(b,j)==INT_MIN || a.eng!=b->pEdict || a.cap!=cap)return JOB_TERMINATED;
    auto& v=b->pEdict->v;
    float t=b->f_think_time;
    auto retry=[&]()->int{
        a.unit=nullptr;a.serial=0;++a.attempt;
        j.phase=0;j.phase_timer=0;
        if(a.attempt%6 && metal(b)>=100 && !dispenserAt(cap)){
            if(padSpot(b,j,a,false))return JOB_UNDERWAY;
            if(!usesDamLayout() && padSpot(b,j,a,true))return JOB_UNDERWAY;
        }
        a.retry=t+.28f;
        return JOB_TERMINATED;
    };
    const Vector from=standing(v);
    bool braking=false;
    if(!j.phase){
        if(b->nadePrimed || urgentRepair(b))return JOB_TERMINATED;
        if(dispenserAt(cap))return JOB_TERMINATED;
        // An island can be within local steering range before it is
        // walkable. Finish the marked jump before aligning the build.
        if(serviceCrossing(b,j.waypoint)){
            j.phase_timer=0;a.best=1e6f;a.progress=t;return JOB_UNDERWAY;
        }
        braking=catchFinalLane(b,from,j,a);
        Vector delta=a.stand-from;
        const float distance=braking?0:delta.Length2D();
        const bool lastLeg=distance<(usesDamLayout()?222.f:382.f) && std::fabs(delta.z)<43 &&
                v.movetype!=MOVETYPE_FLY && (braking || firingWalk(b,from,a.stand));
        if(!lastLeg){
            if((from-waypoints[j.waypoint].origin).Length()<56 &&
               v.movetype!=MOVETYPE_FLY && (v.flags&FL_ONGROUND)){
                // A post can block the last diagonal. Step to the known
                // clear waypoint first instead of reselecting it in place.
                auto access=waypoints[j.waypoint].origin;
                if((from-access).Length2D()>5 && firingWalk(b,from,access)){
                    if(j.phase_timer<=0)j.phase_timer=t+2.f;
                    if(t>j.phase_timer)return retry();
                    walkTo(b,access,true);return JOB_UNDERWAY;
                }
                return retry();
            }
            b->goto_wp=j.waypoint;b->branch_waypoint=-1;b->f_side_route_time=t+1.f;b->f_pause_time=0;
            if(!BotNavigateWaypoints(b,false)){
                b->f_move_speed=b->f_side_speed=0;a.retry=t+.6f;return JOB_TERMINATED;
            }
            return JOB_UNDERWAY;
        }
        a.alignedAt=t;
        if(j.phase_timer<=0)j.phase_timer=t+4+distance/90.f;
        if(t>j.phase_timer)return retry();
        if(distance+4<a.best){a.best=distance;a.progress=t;}
        if(distance>7 && t>a.progress+1.05f)return retry();
        // Use one continuous approach facing out. Do not turn around on
        // crossing the centre or switch to a random path on the last leg.
        b->branch_waypoint=-1;b->f_side_route_time=t+1.f;
    }
    v.button&=~(IN_JUMP|IN_DUCK|IN_ATTACK|IN_ATTACK2|IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT);
    b->f_move_speed=b->f_side_speed=b->f_duck_time=b->f_pause_time=0;
    b->f_current_wp_deadline=t+BOT_WP_DEADLINE;
    b->f_bunnyHopTime=b->f_dontEvadeTime=t+.35f;
    if(braking && v.velocity.Length2D()>17)return JOB_UNDERWAY;
    const Vector at=a.stand;
    Vector delta=at-from;
    // Turn toward the approach while closing on the rear edge. When
    // crossing the center the target itself would cause a 180-degree turn.
    Vector line=j.origin-at;line.z=0;
    Vector aim=v.origin+v.view_ofs+line;
    BotSetFacing(b,aim);
    if(!j.phase){
        delta.z=0;float dist=delta.Length2D();
        const bool autoPad=VulpineAutomatic();
        const bool apron=onApproach(cap,j.origin-deviceCenter(cap));
        if(dist>((autoPad || apron)?7.f:usesDamLayout()?5.f:4.f)){
            // Begin braking with the actual inbound speed. This avoids
            // walking repeatedly past the small rear-stance tolerance.
            Vector lead=v.velocity;lead.z=0;
            float inbound=std::max(0.f,DotProduct(delta.Normalize(),lead));
            float rate=std::clamp(dist*9.f,32.f,287.f);
            if(dist<49)rate=std::clamp((dist-inbound*.043f)*9.f,0.f,244.f);
            Vector wish=delta.Normalize()*rate;
            float yaw=v.v_angle.y*.01745329252f;
            b->f_move_speed=wish.x*std::cos(yaw)+wish.y*std::sin(yaw);
            b->f_side_speed=wish.x*std::sin(yaw)-wish.y*std::cos(yaw);
            return JOB_UNDERWAY;
        }
        if(!(v.flags&FL_ONGROUND) || v.flags&FL_DUCKING || v.velocity.Length2D()>(floodgatePlate(cap)?.5f:17.f) ||
           !linedUp(b,aim,apron?.995f:autoPad?.9965f:.9986f))return JOB_UNDERWAY;
        if(!floorAt(b,j.origin) || !floorAt(b,at) || !firingWalk(b,at,j.origin))return retry();
        Vector expected=j.origin;
        {
            Vector ray;UTIL_MakeVectorsPrivate(v.v_angle,ray,nullptr,nullptr);ray.z=0;
            expected=from+ray.Normalize()*64;expected.z=j.origin.z;
            const Vector center=deviceCenter(cap);
            Vector foot,n;
            const bool lowSide=!usesDamLayout() && padIndex(cap)>=0 && !apron;
            const Vector offset=expected-center;
            const bool inside=lowSide ? (padIndex(cap)==1 ? (offset.x>=41 && offset.x<=60 && std::fabs(offset.y)<=34) : (std::fabs(offset.y)>=41 && std::fabs(offset.y)<=60 && std::fabs(offset.x)<=34)) :
                ((!apron && offset.Length2D()<=39) || onApproach(cap,offset));
            if(!inside || (expected-j.origin).Length2D()>((autoPad || apron)?13.f:8.f) ||
               !terrain(b,expected,foot,n) || n.z<.95f || std::fabs(foot.z-from.z)>15 ||
               !floorAt(b,foot) || !firingWalk(b,from,foot))return retry();
            expected=foot;
        }
        TraceResult tr{};
        g_engfuncs.pfnTraceHull(expected+Vector(0,0,3),expected+Vector(0,0,2),0,1,b->pEdict,&tr);
        if(tr.fStartSolid||tr.fAllSolid||tr.flFraction<1)return retry();
        if(b->current_team==1 && !padExit(b,from,expected,a.clearance))return retry();
        a.life=b->last_spawn_time;
        if(apron){a.stand=from;j.origin=expected;}
        a.stock=metal(b);a.sent=t;a.repeated=false;
        j.phase=1;j.phase_timer=t+1.16f;
        expectBuild(b,1);
        FakeClientCommand(b->pEdict,"build","1",nullptr);
        return JOB_UNDERWAY;
    }
    auto* e=dispenserAt(cap);
    if(e && ((e->v.owner && e->v.owner!=b->pEdict) || (e->v.team && e->v.team!=b->current_team+1) ||
             (e->v.origin-j.origin).Length2D()>42)){
        a.unit=nullptr;return JOB_TERMINATED;
    }
    if(j.phase==1){
        const auto reply=buildReply(b,1,a.sent);
        if(e || a.stock-metal(b)>=100 || reply==Reply::Started){
            j.phase=2;j.phase_timer=a.sent+6;
        }else if(reply==Reply::Rejected)return retry();
    }
    if(j.phase==1 && !a.repeated && t-a.sent>.52f && t-a.sent<.95f &&
       metal(b)==a.stock && (v.flags&FL_ONGROUND) && !(v.flags&FL_DUCKING) &&
       v.velocity.Length2D()<10 && delta.Length2D()<5 && linedUp(b,aim,.9986f)){
        FakeClientCommand(b->pEdict,"build","1",nullptr);a.repeated=true;
    }
    if(e){
        if(!a.unit){a.unit=e;a.serial=e->serialnumber;}
        if(e!=a.unit || e->serialnumber!=a.serial)return retry();
        if(t>=a.sent+2.1f && e->v.health>0){
            b->has_dispenser=true;b->dispenser_edict=e;b->f_dispenserDetTime=0;
            a.confirmed=true;a.replace=false;a.choice=-1;a.leaveUntil=t+1.35f;
            a.next=0;a.attempt=0;return JOB_TERMINATED;
        }
    }
    if(t>=j.phase_timer)return retry();
    return JOB_UNDERWAY;
}
