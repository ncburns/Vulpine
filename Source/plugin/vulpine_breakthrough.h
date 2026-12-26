// SPDX-License-Identifier: GPL-2.0-or-later
// An observed cap defence changes both the runner's approach and the
// supporting fire. No target acquisition from an unobserved building.
inline bool behindCover(const bot_t* b,Vector p){
    for(const auto& g:contacts[0]){
        if(!g.current(b) || (g.point-p).Length()>1280)continue;
        if(clear(g.point,p+Vector(0,0,16)) || clear(g.point,p-Vector(0,0,12)))return false;
    }
    return true;
}
inline bool quietLeg(const bot_t* b,int from,int to,bool firing){
    int prev=from;
    // Don't spend a protected jump by first walking past the gun.
    for(int i=0;i<32 && prev!=to;i++){
        const int next=WaypointRouteFromTo(prev,to,0);
        if(!vulpine::profiles::usable(next,0) || next==prev)return false;
        const auto start=wp(prev),delta=wp(next)-start;
        const int checks=1+int(delta.Length()/98);
        for(int k=1;k<=checks;k++){
            Vector p=start+delta*(float(k)/checks);
            if(firing && next==to && (p-wp(to)).Length()<95)continue;
            if(!behindCover(b,p))return false;
        }
        prev=next;
    }
    return prev==to;
}
struct ReliefTarget {
    const edict_t *who=nullptr,*gun=nullptr;
    int serial=0,goal=-1,stage=-1,via=-1;
    unsigned graph=0;
    float life=0,review=0,until=0;
    bool carrying=false;
};
inline ReliefTarget relief[32]{};
inline bool hasLaunch(const bot_t* b,Boost& method){
    const auto& v=b->pEdict->v;
    if(v.playerclass==TFC_CLASS_SOLDIER){
        method=Rocket;
        return durable(b,Rocket) && (b->current_weapon.iId==TF_WEAPON_RPG ?
            b->current_weapon.iClip>0 : (v.weapons&(1<<TF_WEAPON_RPG))!=0);
    }
    const bool conc=(v.playerclass==TFC_CLASS_MEDIC || v.playerclass==TFC_CLASS_SCOUT) &&
        b->grenades[SecondaryGrenade]>0;
    method=conc?HandConc:HandFrag;
    return bot_use_grenades && durable(b,method) && (conc ||
        (v.playerclass!=TFC_CLASS_SCOUT && v.playerclass!=TFC_CLASS_CIVILIAN && b->grenades[PrimaryGrenade]>0));
}
inline int reliefPost(bot_t* b,int cap,const GunReport& g,bool run,Boost method){
    const int from=b->current_wp;
    const int total=WaypointDistanceFromTo(from,cap,0);
    const auto here=standing(b->pEdict->v);
    float cost=1e9f;
    int id=-1,tries=0;
    for(int i=0;i<num_waypoints;i++){
        if(i==from || !normal(i) || !vulpine::profiles::usable(i,0) ||
           (waypoints[i].flags&(W_FL_WALK|W_FL_PATHCHECK|W_FL_LADDER|W_FL_LIFT)))continue;
        Vector p=wp(i);
        const float distance=(p-(run?wp(cap):g.point)).Length2D();
        if(distance<(run?375:440) || distance>(run?(method==Rocket?finalRocketRange:898):1460) ||
           (here-p).Length()>1600 || std::fabs(p.z-wp(cap).z)>315)continue;
        int walk=WaypointDistanceFromTo(from,i,0);
        if(walk<40 || walk>1950 || (run && total>=0 && walk>total+160))continue;
        const float score=walk+std::fabs(distance-(run?710.f:1320.f))*.52f;
        if(score>=cost || !floorAt(b,p) || VulpineHazard(p-Vector(0,0,36)) ||
           !route(from,i,0))continue;
        if(run){
            if(!behindCover(b,p) || boostBlocked(b,p) || !jumpHeadroom(b,p) ||
               !clearRunway(b,p,wp(cap)))continue;
            if(++tries>22)break;
            float peak=capArc(b,p,wp(cap),method);
            if(peak<0 || !arcClear(b,p,wp(cap),peak))continue;
        }else{
            if(!clear(p+Vector(0,0,24),g.point) ||
               (distance<1200 && !behindCover(b,p)))continue;
        }
        if(!quietLeg(b,from,i,!run))continue;
        id=i;cost=score;
    }
    return id;
}
// A short-lived waypoint order, never a forced jump or shot. The real
// takeoff and weapon controllers recheck timing, allies, geometry and aim.
inline bool relieveCap(bot_t* b,int cap){
    auto& v=b->pEdict->v;const bool run=b->bot_has_flag;
    int src=b->current_wp;float t=b->f_think_time;
    if(b->current_team || !indexOK(cap) || botdontshoot || botdontmove ||
       !vulpine::profiles::usable(src,0) || !grounded(b) || v.waterlevel ||
       b->nadePrimed || b->sentryThrow.gun || v.movetype==MOVETYPE_FLY ||
       (wp(cap)-v.origin).Length2D()<(run?390:230) || assembling(b))return false;
    const auto* g=capGun(b,cap);
    if(!g || (g->point-v.origin).Length()>2550)return false;
    Boost method=Rocket;
    if(run){
        if(!hasLaunch(b,method))return false;
    }else if(specialist(b) || recoveryOwner(b) || pursuingCarrier(b) || pipeDuty(b) ||
             v.playerclass==TFC_CLASS_CIVILIAN || b->enemy.ptr || b->f_blinded_time>t ||
             clear(v.origin+v.view_ofs,g->point))return false;
    auto& a=relief[b-bots];
    if(a.who!=b->pEdict || a.life!=b->last_spawn_time || a.stage!=VulpineRelayStage() ||
       a.goal!=cap || a.graph!=vulpineGraphRevision || a.gun!=g->gun ||
       a.serial!=g->serial || a.carrying!=run || a.review>t+3.f)
        a={b->pEdict,g->gun,g->serial,cap,VulpineRelayStage(),-1,vulpineGraphRevision,b->last_spawn_time,0,0,run};
    if(indexOK(a.via)){
        if(t>=a.until || !vulpine::profiles::usable(a.via,0) || !route(src,a.via,0) ||
           (wp(a.via)-v.origin).Length()<52 || (run && !behindCover(b,wp(a.via)))){
            a.via=-1;a.review=t+1.f;return false;
        }
    }else{
        if(t<a.review)return false;
        a.review=t+1.35f+.06f*((b-bots)%6);
        a.via=reliefPost(b,cap,*g,run,method);
        if(!indexOK(a.via))return false;
        a.until=t+7.5f;
    }
    b->f_pause_time=0;
    return go(b,a.via);
}
