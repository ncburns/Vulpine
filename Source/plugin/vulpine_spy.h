// SPDX-License-Identifier: GPL-2.0-or-later
// Included in namespace vulpine::ai.
// Use actual team membership and class, never apparent model or color.
// A player waiting to respawn remains on the roster. Recompute before
// each command so switches and disconnects have no stale cache.
inline unsigned enemyUniforms(const bot_t* b){
    const int own=b->current_team;
    if(own<0 || own>=MAX_TEAMS || !gpGlobals || !g_engfuncs.pfnPEntityOfEntIndex)return 0;
    unsigned choices=0;
    for(int k=1;k<=gpGlobals->maxClients;++k){
        const auto* p=INDEXENT(k);
        if(!p || p==b->pEdict || p->free || !(p->v.flags&(FL_CLIENT|FL_FAKECLIENT)) ||
           (p->v.flags&(FL_SPECTATOR|FL_KILLME)))continue;
        const int t=p->v.team-1,c=p->v.playerclass;
        if(t<0 || t>=MAX_TEAMS || t==own || (team_allies[own]&(1<<t)))continue;
        if(c>=TFC_CLASS_SCOUT && c<=TFC_CLASS_ENGINEER)choices|=1u<<c;
    }
    return choices;
}
inline int disguiseChoice(const bot_t* b){
    const unsigned roster=enemyUniforms(b);
    int pool[TFC_CLASS_ENGINEER]{},n=0;
    for(int cls=TFC_CLASS_SCOUT;cls<=TFC_CLASS_ENGINEER;++cls)
        if(roster&(1u<<cls))pool[n++]=cls;
    return n?pool[n==1?0:random_long(0,n-1)]:0;
}
// Only use flags the stock bot has seen or been told about. An ordinary
// map must also have identified which team can actually carry this item.
inline bool spyPickup(const bot_t* b,const job_struct& j){
    if(!b->pEdict || b->pEdict->v.playerclass!=TFC_CLASS_SPY || b->bot_has_flag ||
       !tactics(b) || !indexOK(b->current_wp) || !indexOK(j.waypoint))return false;
    auto* f=j.object;int tm=b->current_team;
    if(!f || f->free || (f->v.flags&FL_KILLME) || f->v.owner ||
       (f->v.effects&EF_NODRAW) || (f->v.origin-j.origin).Length()>48 ||
       j.f_bufferedTime+300<b->f_think_time || tm<0 || tm>1)return false;
    if(spyYields(b,f->v.origin))return false;
    int cap=-1;
    if(usesDamLayout()){
        if(tm || !stageFlag(f))return false;
        cap=f->v.impulse-300+3;
    }else{
        auto& known=vulpine::profiles::carried[tm];
        if(known.e!=f || !known.dropped())return false;
        cap=vulpine::profiles::map.destination(tm);
    }
    if(!vulpine::profiles::usable(cap,tm) || !vulpine::profiles::usable(j.waypoint,tm))return false;
    auto rem=waypoints[cap].origin-j.origin;
    if(rem.Length2D()>720 || std::fabs(rem.z)>225 ||
       (j.origin-b->pEdict->v.origin).Length()>1750)return false;
    return route(b->current_wp,j.waypoint,tm) && route(j.waypoint,cap,tm);
}
inline bool spyFinish(const bot_t* b){
    if(!b->pEdict || b->pEdict->v.playerclass!=TFC_CLASS_SPY || !tactics(b))return false;
    if(b->bot_has_flag){
        int cap=usesDamLayout()?active(W_FL_TFC_FLAG_GOAL):vulpine::profiles::map.destination(b->current_team);
        return indexOK(cap) && (waypoints[cap].origin-b->pEdict->v.origin).Length()<800;
    }
    int job=BufferedJobIndex(b,JOB_PICKUP_FLAG);
    return job>=0 && spyPickup(b,b->job[job]);
}
// Grenades use separate commands. The attack button can also come from
// a carrier's close shot, a stock job, or a teleporter attack.
inline bool holdSpyFire(const bot_t* b){
    if(!b->pEdict || b->pEdict->v.playerclass!=TFC_CLASS_SPY || !tactics(b))return false;
    if(botdontshoot || b->nadePrimed || b->grenades[PrimaryGrenade]>0 ||
       b->grenades[SecondaryGrenade]>0 || spyFinish(b))return true;
    auto* e=b->enemy.ptr;
    if(!e || e->free || (e->v.flags&FL_KILLME) || e->v.health<=0 ||
       e->v.effects&EF_NODRAW || b->enemy.f_lastSeen+.28f<b->f_think_time)return true;
    const bool gun=e->v.classname && !std::strcmp(STRING(e->v.classname),"building_sentrygun");
    if(gun?!hostileGun(b,e):e->v.team!=2-b->current_team)return true;
    auto& v=b->pEdict->v;
    Vector p=e->v.origin+e->v.view_ofs*.42f;
    float d=(p-v.origin).Length();
    bool danger=b->f_injured_time>0 && b->f_think_time-b->f_injured_time<1.f;
    // Preserve a convincing disguise except for a close knife strike
    // or a point-blank threat that has already hurt this Spy.
    if(b->disguise_state!=DISGUISE_NONE && !(danger && d<155) &&
       !(d<72 && !gun && b->current_weapon.iId==TF_WEAPON_KNIFE))return true;
    if(d>(gun?485.f:danger?450.f:230.f) || !linedUp(b,p,d<95?.68f:.91f))return true;
    TraceResult tr{};
    UTIL_TraceLine(v.origin+v.view_ofs,p,dont_ignore_monsters,b->pEdict,&tr);
    return tr.fStartSolid || tr.fAllSolid || (tr.flFraction<1 && tr.pHit!=e);
}
inline void guardSpyInput(bot_t* b){
    auto& v=b->pEdict->v;
    if(v.playerclass==TFC_CLASS_SPY && v.button&(IN_ATTACK|IN_ATTACK2) && holdSpyFire(b))
        v.button&=~(IN_ATTACK|IN_ATTACK2);
}
