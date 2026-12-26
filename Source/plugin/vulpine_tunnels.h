// SPDX-License-Identifier: GPL-2.0-or-later
// Learn shutter crossings from authored links, independently of map
// names and round clocks. A doorway is usable only when it clears.
struct Shutter { int a=-1,z=-1;bool open=false;const edict_t* barrier=nullptr;int serial=0; };
struct TunnelMap {
    unsigned graph=0,level=0,change=0;
    int cursor=0,count=0;
    float next=0;
    Shutter links[64]{};
};
inline TunnelMap tunnels{};
inline void observeTunnels(float now){
    auto& db=tunnels;
    if(db.graph!=vulpineGraphRevision || db.level!=gateTime::level || db.next>now+.65f){
        db=TunnelMap{};db.graph=vulpineGraphRevision;db.level=gateTime::level;
    }
    if(!g_engfuncs.pfnTraceLine || now<db.next)return;
    // Bound setup cost even on dense graphs. Check the full graph once
    // so an unmarked edge through a toggle wall is also discovered.
    const int stop=std::min(num_waypoints,db.cursor+20);
    for(;db.cursor<stop;db.cursor++){
        const int i=db.cursor;
        if(waypoints[i].flags&(W_FL_DELETED|W_FL_AIMING))continue;
        for(auto* path=paths[i];path;path=path->next)for(int j:path->index){
            if(!indexOK(j) || j==i || db.count>=64)continue;
            TraceResult tr{};
            UTIL_TraceLine(wp(i),wp(j),ignore_monsters,nullptr,&tr);
            auto* hit=tr.pHit;
            if(!hit || tr.flFraction>=1 || hit->free || !hit->v.classname || !hit->v.targetname)continue;
            const char* cls=STRING(hit->v.classname);
            if(std::strcmp(cls,"func_wall_toggle") && std::strcmp(cls,"func_breakable") &&
               std::strcmp(cls,"func_door") && std::strcmp(cls,"func_door_rotating"))continue;
            // A compulsory starting gate is never an alternate timed tunnel.
            // In particular a lift must not erase an already chosen lane.
            const char* name=STRING(hit->v.targetname);
            if((intakeGraph() && (!std::strcmp(name,"gate_1") ||
                 !std::strcmp(name,"gate2") || !std::strcmp(name,"gate_5"))) ||
               (gateTime::clock.map==gateTime::Dust && (!std::strcmp(name,"gate_1") ||
                 !std::strcmp(name,"gate_3") || !std::strcmp(name,"gate_5"))))continue;
            // Ordinary proximity doors belong to their existing navigation job.
            if(!std::strncmp(cls,"func_door",9) &&
               !((waypoints[i].flags|waypoints[j].flags)&W_FL_PATHCHECK))continue;
            db.links[db.count++]={i,j,false,hit,hit->serialnumber};
        }
    }
    if(db.cursor<num_waypoints){db.next=now+.035f;return;}
    db.next=now+.48f;
    for(int i=0;i<db.count;i++){
        auto& s=db.links[i];
        bool startGate=false;
        if(s.barrier && assembly.level==gateTime::level)
            for(int j=0;j<assembly.count;++j)
                if(assembly.doors[j].door==s.barrier && assembly.doors[j].serial==s.serial)
                    startGate=true;
        const bool free=!startGate && clear(wp(s.a),wp(s.z));
        if(s.open!=free){s.open=free;++db.change;}
    }
}
struct Passage {
    const edict_t* client=nullptr;
    unsigned graph=0,level=0,change=0;
    float life=0,until=0;
    int team=-1,cap=-1,via=-1,door=-1;
    bool carrying=false;
};
inline Passage trips[32]{};
inline int tunnelDetour(const bot_t* b,int cap){
    const int tm=b->current_team,src=b->current_wp;
    if(!vulpine::profiles::usable(src,tm) || !vulpine::profiles::usable(cap,tm) || src==cap)return -1;
    const int direct=WaypointDistanceFromTo(src,cap,tm);
    if(direct<440 || direct>19000)return -1;
    int best=direct+std::min(2050,360+direct/3);
    int result=-1;
    const auto& db=tunnels;
    for(int k=0;k<db.count;k++){
        const auto& s=db.links[k];
        if(!s.open || !vulpine::profiles::usable(s.a,tm) || !vulpine::profiles::usable(s.z,tm) ||
           !clear(wp(s.a),wp(s.z)))continue;
        auto test=[&](int via){
            if(!vulpine::profiles::usable(via,tm) || via==src || via==s.a || via==cap)return;
            int leg=WaypointDistanceFromTo(src,via,tm),left=WaypointDistanceFromTo(via,cap,tm);
            if(leg<=0 || left<=0 || left>=direct || leg+left>=best)return;
            CarryPath path;
            if(!path.make(src,via,cap,tm))return;
            bool crossed=false;
            for(int n=1;n<path.n;n++){
                if(path.id[n-1]==s.a && path.id[n]==s.z)crossed=true;
                if(path.id[n]==via)break;
            }
            if(!crossed)return;
            if(!tm && capGun(b,cap) && !quietLeg(b,src,via,false))return;
            best=leg+left;result=k;
            trips[b-bots].via=via;
        };
        test(s.z);
        // A shortest path at the threshold may lead straight back out.
        // Commit past the first bend only if that gives a loop-free run.
        for(auto* p=paths[s.z];p;p=p->next)for(int via:p->index)if(indexOK(via))test(via);
    }
    return result;
}
inline int timedPassage(bot_t* b,int cap){
    const auto& db=tunnels;
    if(!db.change || !indexOK(cap) || !indexOK(b->current_wp))return -1;
    auto& t=trips[b-bots];const float now=b->f_think_time;
    if(t.client!=b->pEdict || t.life!=b->last_spawn_time || t.graph!=db.graph ||
       t.level!=db.level || t.team!=b->current_team || t.cap!=cap ||
       t.carrying!=b->bot_has_flag || (t.change!=db.change && t.via<0)){
        t={b->pEdict,db.graph,db.level,db.change,b->last_spawn_time,now+23.f,
           b->current_team,cap,-1,-1,bool(b->bot_has_flag)};
        // Roll once per trip. Rerolling each think would force every bot
        // into the same tunnel regardless of the intended proportion.
        if(random_long(0,99)<(t.carrying?55:28))t.door=tunnelDetour(b,cap);
    }
    if(t.via<0)return -1;
    if(t.door<0 || t.door>=db.count || !db.links[t.door].open ||
       now>=t.until || now+24<t.until || b->current_wp==t.via ||
       !vulpine::profiles::usable(t.via,t.team) || (wp(t.via)-b->pEdict->v.origin).Length()<56 ||
       !route(b->current_wp,t.via,t.team)){
        if(b->branch_waypoint==t.via)b->branch_waypoint=-1;
        t.via=-1;
    }
    return t.via;
}
