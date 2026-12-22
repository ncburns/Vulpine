// SPDX-License-Identifier: GPL-2.0-or-later
// One final check also covers carriers and other jobs that bypass combat.
// Use the active weapon only. The server controls the actual magazine.
struct Reload {
    edict_t *player=nullptr;
    float life=-1,last=-1,next=0,quiet=0;
    int weapon=0,clip=-1;
};
inline Reload reloads[32]{};
inline void topOff(bot_t* b){
    auto& v=b->pEdict->v;
    auto& r=reloads[b-bots];
    const auto& w=b->current_weapon;
    const float now=b->f_think_time;
    if(r.player!=b->pEdict || r.life!=b->last_spawn_time || now<r.last || now>r.last+1){
        r={};r.player=b->pEdict;r.life=b->last_spawn_time;
    }
    r.last=now;
    if(r.weapon!=w.iId || r.clip!=w.iClip){
        if(r.weapon==w.iId && w.iClip<r.clip)r.quiet=now+.28f;
        r.next=now;r.weapon=w.iId;r.clip=w.iClip;
    }
    int full=0;
    switch(w.iId){
        case TF_WEAPON_RPG: full=4;break;
        case TF_WEAPON_PL:case TF_WEAPON_GL: full=6;break;
        case TF_WEAPON_SHOTGUN: full=8;break;
        case TF_WEAPON_SUPERSHOTGUN: full=16;break;
        default:return;
    }
    const auto& m=state[b-bots];
    bool occupied=b->nadePrimed || b->sentryThrow.gun || closeBuild(b) ||
        (m.player==b->pEdict && m.spawn==b->last_spawn_time && m.last+.8f>=now &&
         (m.held || m.mode==RunUp || m.mode==Air || m.mode==Plant || m.mode==SpyPickupJump));
    const bool firing=v.button&(IN_ATTACK|IN_ATTACK2);
    if(firing)r.quiet=now+.32f;
    if(occupied || (v.button&IN_USE) || (firing && w.iClip>0)){
        v.button&=~IN_RELOAD;return;
    }
    const int slot=weapon_defs[w.iId].iAmmo1;
    if(w.iClip<0 || w.iClip>=full ||
       (w.iAmmo1<=0 && !(slot>=0 && slot<MAX_AMMO_SLOTS && b->m_rgAmmo[slot]>0)))return;
    const bool empty=w.iClip<(w.iId==TF_WEAPON_SUPERSHOTGUN?2:1);
    // A volley owns its reload schedule until the clip runs out.
    if(!empty && w.iId==TF_WEAPON_PL && (m.assisting || pipeDuty(b)))return;
    if(!empty && (now<r.quiet || now<b->enemy.f_lastSeen+.42f ||
       now<b->f_injured_time+.30f || (b->enemy.ptr && now<b->enemy.f_lastSeen+.95f)))return;
    if(now<r.next || (v.oldbuttons&IN_RELOAD))return;
    v.button|=IN_RELOAD;
    r.next=now+(empty?.18f:.38f);
}
