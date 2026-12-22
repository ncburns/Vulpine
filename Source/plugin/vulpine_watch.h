// SPDX-License-Identifier: GPL-2.0-or-later
// Included in namespace vulpine::ai.
struct Watch {
    unsigned key=0;
    edict_t *player=nullptr,*flag=nullptr;
    int team=-1,serial=0,anchor=-1,post=-1,entry=-1;
    float spawn=0,last=-99,until=0,check=0,travel=0,deadline=0,nearest=1e6f;
    bool live=false,ring=false;
    Placement place{};
    bool settled=false;
    float blocked=-1,aimBlocked=-1;
};
inline Watch watch[32]{};
// During a fresh drop the old random-spread jobs must not fire on a
// frame the range planner is still waiting for the flag to settle.
inline bool measuredFlagDuty(const bot_t* b){
    if(b->pEdict->v.playerclass!=TFC_CLASS_DEMOMAN || !vulpine::profiles::active(b) ||
       vulpine::profiles::map.defend(b->current_team)<0 || b->bot_has_flag)return false;
    const auto& f=vulpine::profiles::carried[1-b->current_team];
    const auto& u=watch[b-bots];
    return f.dropped() && ((f.spotted>=0 && f.spotted<=b->f_think_time && b->f_think_time-f.spotted<=4) ||
        (u.live && u.player==b->pEdict && u.key==vulpine::profiles::map.serial && u.flag==f.e && u.serial==f.serial));
}
inline bool samePost(const bot_t* b,const Watch& u){
    return u.key==vulpine::profiles::map.serial && u.player==b->pEdict && u.team==b->current_team &&
        u.spawn==b->last_spawn_time && b->f_think_time>=u.last && b->f_think_time-u.last<=1.2f;
}
inline bool guardingCorner(const bot_t* b,const Trap& r){
    if(r.intercept || r.launch || b->bot_has_flag || botdontshoot)return false;
    const auto& p=red(b)?places[b-bots]:watch[b-bots].place;
    return p.retreat && p.corner && p.player==b->pEdict &&
        (p.origin-r.base).Length()<64 && (r.full || p.count>0) &&
        (standing(b->pEdict->v)-p.hide).Length()<52;
}
inline bool watchingOther(const bot_t* b,const Trap& r){
    if(!vulpine::profiles::active(b) || b->bot_has_flag || botdontshoot)return false;
    const auto& u=watch[b-bots];
    if(!u.live || !samePost(b,u) || b->pEdict!=r.player || b->last_spawn_time!=r.spawn)return false;
    if(u.flag){
        const auto& item=vulpine::profiles::carried[1-u.team];
        if(item.e!=u.flag || item.serial!=u.serial || !item.valid())return false;
        if(!item.dropped())return b->f_think_time-u.last<.34f;
        if((item.e->v.origin-u.place.origin).Length()>40)return false;
    }
    return true;
}
