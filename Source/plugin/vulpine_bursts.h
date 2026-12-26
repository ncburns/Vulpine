// SPDX-License-Identifier: GPL-2.0-or-later
// The stock TFC turret emits a firing sound with a muzzle flash. The
// spotting chirp and the rotating barrel alone are not evidence of fire.
struct SentryBurst {
    edict_t* gun=nullptr;
    edict_t* victim=nullptr;
    int serial=0,person=0;
    unsigned level=0;
    float at=-1;
};
inline SentryBurst bursts[32]{};
inline void sentrySound(edict_t* gun,const char* sample,float volume){
    if(!gun || gun->free || !sample || volume<=0 || !gun->v.classname ||
       !(gun->v.effects&EF_MUZZLEFLASH) || std::strcmp(STRING(gun->v.classname),"building_sentrygun") ||
       std::strncmp(sample,"weapons/",8) || !std::strcmp(sample,"weapons/turrspot.wav") ||
       !std::strcmp(sample,"weapons/turridle.wav") || !std::strcmp(sample,"weapons/turrset.wav"))return;
    auto* entry=&bursts[0];
    for(auto& a:bursts){
        if(a.gun==gun){entry=&a;break;}
        if(a.at<entry->at || a.level!=gateTime::level)entry=&a;
    }
    *entry={gun,nullptr,gun->serialnumber,0,gateTime::level,gpGlobals->time};
    const auto& v=gun->v;
    // TFC often leaves pev->enemy empty. The first model controller
    // gives the turret yaw relative to the pedestal, in 256 steps.
    float yaw=(v.angles.y+float(v.controller[0])*(360.f/256.f))*.01745329252f;
    const Vector dir(std::cos(yaw),std::sin(yaw),0);
    float best=.982f;
    const Vector muzzle=v.origin+Vector(0,0,24);
    for(int i=1;i<=gpGlobals->maxClients;i++){
        auto* e=INDEXENT(i);
        if(!e || e->free || e->v.health<=0 || e->v.deadflag!=DEAD_NO || e->v.team!=1 ||
           e->v.solid==SOLID_NOT || (v.enemy && e!=v.enemy))continue;
        Vector line=e->v.origin-muzzle;
        if(line.Length()>1250)continue;
        line.z=0;
        const float score=v.enemy==e?2.f:DotProduct(line.Normalize(),dir);
        if(score<=best)continue;
        TraceResult tr{};
        UTIL_TraceLine(muzzle,e->v.origin,dont_ignore_monsters,gun,&tr);
        if(tr.fAllSolid || tr.fStartSolid || (tr.flFraction<1 && tr.pHit!=e))continue;
        entry->victim=e;entry->person=e->serialnumber;best=score;
    }
}
inline bool busyGun(const bot_t* b,const edict_t* gun){
    for(const auto& hit:bursts)if(hit.gun==gun && hit.level==gateTime::level &&
        hit.serial==gun->serialnumber && b->f_think_time>=hit.at-.04f && b->f_think_time-hit.at<.32f){
        auto* mate=hit.victim;
        return mate && !mate->free && mate!=b->pEdict && mate->v.team==1 && mate->v.health>0 &&
            mate->v.deadflag==DEAD_NO && hit.person==mate->serialnumber &&
            (!gun->v.enemy || gun->v.enemy==mate);
    }
    return false;
}
inline bool spyExposed(const bot_t* b,const Vector& flag){
    if(!b->pEdict || b->pEdict->v.playerclass!=TFC_CLASS_SPY || b->current_team ||
       b->bot_has_flag || !g_engfuncs.pfnFindEntityByString || !g_engfuncs.pfnTraceLine)return false;
    edict_t* e=nullptr;
    while((e=FIND_ENTITY_BY_CLASSNAME(e,"building_sentrygun")) && !FNullEnt(e)){
        if(!hostileGun(b,e) || (flag-e->v.origin).Length()>1170.f)continue;
        Vector point;
        if(!gunReport(b,e) && !exposedGun(b,e,point))continue;
        TraceResult line{};
        UTIL_TraceLine(e->v.origin+Vector(0,0,24),flag+Vector(0,0,16),ignore_monsters,e,&line);
        if(!line.fAllSolid && !line.fStartSolid && line.flFraction>=1 && !busyGun(b,e))return true;
    }
    return false;
}
