// SPDX-License-Identifier: GPL-2.0-or-later
// Positions are standing player centers. Keep the full width of a moving
// teammate clear through touchdown, including one short stride on either side.
// Extrapolate for one short flight at most, and never through solid scenery.
inline bool spaceAt(const bot_t* b,Vector dest,float eta,float radius=54.f){
    if(gpGlobals->maxClients<=0)return true;
    const int ours=b->current_team;
    const float when=std::clamp(eta,0.f,1.40f);
    for(int i=1;i<=gpGlobals->maxClients;++i){
        auto* e=INDEXENT(i);
        if(!e || e==b->pEdict || e->free || e->v.health<=0 || e->v.deadflag!=DEAD_NO ||
           e->v.solid==SOLID_NOT || e->v.movetype==MOVETYPE_NOCLIP)continue;
        const int tm=e->v.team-1;
        if(tm!=ours && (ours<0 || ours>=MAX_TEAMS || tm<0 || tm>=MAX_TEAMS ||
                         !(team_allies[ours]&(1<<tm))))continue;
        Vector from=e->v.origin,vel=e->v.velocity;
        if(e->v.flags&FL_DUCKING)from.z+=18;
        // Stay conservative across stairs. Do not reserve space on another floor.
        if(std::fabs(from.z-dest.z)>=72)continue;
        vel.z=0;
        const float speed2=DotProduct(vel,vel);
        if((from-dest).Length2D()>radius+(when+.17f)*vel.Length2D())continue;
        float time=speed2<1.f?0.f:std::clamp(DotProduct(dest-from,vel)/speed2,
                                              std::max(0.f,when-.17f),when+.17f);
        Vector at=from+vel*time;
        if(time>0 && !clear(from,at))at=from;
        if((at-dest).Length2D()<radius && clear(at,dest))return false;
    }
    return true;
}
inline float launchGravity(const bot_t* b){
    float g=g_engfuncs.pfnCVarGetFloat?CVAR_GET_FLOAT("sv_gravity"):800.f;
    if(g<100 || g>2000)g=800;
    return g*(b->pEdict->v.gravity>0?b->pEdict->v.gravity:1.f);
}
inline bool landingOpen(const bot_t* b,Vector start,Vector dest,float peak,float elapsed=0.f){
    if(gpGlobals->maxClients<=0)return true;
    const float g=launchGravity(b);
    const float flight=std::sqrt(2.f*std::max(0.f,peak)/g)+
                       std::sqrt(2.f*std::max(0.f,peak+start.z-dest.z)/g);
    return spaceAt(b,dest,flight-elapsed);
}
