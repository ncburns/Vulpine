// Modified for Vulpine on 2026-12-25.
// Modified for Vulpine on 2026-12-19.
// SPDX-License-Identifier: GPL-2.0-or-later
// Included in namespace vulpine::ai.
// Brief fire into the forward sector. The route, destination and both
// movement axes belong to navigation, even when aiming off centre.
inline bool closeShot(bot_t* b,Vector dir,bool contact=false){
    auto& v=b->pEdict->v;
    if(!b->bot_has_flag || botdontshoot || b->nadePrimed || (!contact && !grounded(b)) || v.waterlevel ||
       v.movetype==MOVETYPE_FLY || v.button&IN_USE || (!contact && (v.button&IN_JUMP)) || b->current_team<0 || b->current_team>1)
        return false;
    dir.z=0;
    if(dir.Length2D()<1)return false;
    dir=dir.Normalize();
    const Vector eye=v.origin+v.view_ofs;
    float best=1e5f;Vector spot;edict_t* target=nullptr;
    for(int i=1;i<=gpGlobals->maxClients;i++){
        auto* e=INDEXENT(i);
        if(!e || e->free || e==b->pEdict || e->v.team!=2-b->current_team ||
           e->v.deadflag!=DEAD_NO || e->v.health<=0 || e->v.solid==SOLID_NOT ||
           e->v.effects&EF_NODRAW || e->v.flags&FL_NOTARGET)continue;
        Vector aim=e->v.origin+e->v.view_ofs*.34f;
        Vector diff=aim-v.origin;
        float dist=diff.Length();
        if(dist<1 || dist>375 || std::fabs(diff.z)>112)continue;
        diff.z=0;
        float alignment=DotProduct(diff.Normalize(),dir);
        if(alignment<.50f || !linedUp(b,aim,.49f))continue;
        if(contact && (dist>205 || alignment<.80f || std::fabs(diff.x*dir.y-diff.y*dir.x)>52))continue;
        float score=dist+(1.f-alignment)*180.f;
        if(alignment>.90f && std::fabs(diff.x*dir.y-diff.y*dir.x)<38)score-=500;
        if(score>=best)continue;
        TraceResult tr{};UTIL_TraceLine(eye,aim,dont_ignore_monsters,b->pEdict,&tr);
        if(tr.pHit!=e && (tr.flFraction<1 || tr.fStartSolid || tr.fAllSolid))continue;
        best=score;spot=aim;target=e;
    }
    if(best>=1e5f)return false;
    // The carrier fires without entering BotFight. Use the same feet
    // solution here, retaining the last rocket for a movement jump.
    if(b->current_weapon.iId==TF_WEAPON_RPG && soldierOpponent(b,target)){
        if(b->current_weapon.iClip>1 && (target->v.origin-v.origin).Length2D()>226){
            const auto shot=soldierShot(b,target,b->aimDrift);
            if(shot.clear){
                BotSetFacing(b,shot.aim);
                if(rocketAligned(b,shot.aim)){v.button&=~IN_RELOAD;v.button|=IN_ATTACK;}
                return true;
            }
        }
    }else if(shootStructure(b,spot,true))return true;
    if(heavyClass(b))return false; // dry, no loaded shotgun either
    // Leave a loaded RPG available for the boost. For close quarters
    // select a non-explosive weapon without starting an attack job.
    for(auto gun:{TF_WEAPON_SUPERSHOTGUN,TF_WEAPON_SHOTGUN,TF_WEAPON_SUPERNAILGUN,
                  TF_WEAPON_NAILGUN,TF_WEAPON_AUTORIFLE,TF_WEAPON_RAILGUN}){
        if(!((v.weapons|b->bot_weapons)&(1<<gun)) || gun==b->current_weapon.iId)continue;
        int ammo=weapon_defs[gun].iAmmo1;
        if(ammo>=0 && ammo<MAX_AMMO_SLOTS && !b->m_rgAmmo[ammo])continue;
        const char* name=gun==TF_WEAPON_SUPERSHOTGUN?"tf_weapon_supershotgun":
            gun==TF_WEAPON_SHOTGUN?"tf_weapon_shotgun":gun==TF_WEAPON_SUPERNAILGUN?"tf_weapon_superng":
            gun==TF_WEAPON_NAILGUN?"tf_weapon_ng":gun==TF_WEAPON_AUTORIFLE?"tf_weapon_autorifle":"tf_weapon_railgun";
        UTIL_SelectItem(b->pEdict,name);return true;
    }
    return false;
}

// The normal Spy firing restraint applies until a flag is actually in hand.
// Only authorize a verified shot in the travel lane. A hop and a weapon
// switch must not cause the carrier to stop, turn around, or chase anyone.
inline bool spyCarrierShot(bot_t* b){
    auto& v=b->pEdict->v;
    const auto& m=state[b-bots];
    if(v.playerclass!=TFC_CLASS_SPY || !b->bot_has_flag || !tactics(b) ||
       m.held || m.mode!=Free || b->nadePrimed || botdontshoot ||
       b->f_blinded_time>b->f_think_time || v.movetype==MOVETYPE_FLY ||
       (v.button&IN_USE))return false;
    const float yaw=v.v_angle.y*.01745329252f;
    Vector dir(std::cos(yaw)*b->f_move_speed+std::sin(yaw)*b->f_side_speed,
               std::sin(yaw)*b->f_move_speed-std::cos(yaw)*b->f_side_speed,0);
    if(dir.Length2D()<38)dir=v.velocity;
    if(dir.Length2D()<38 && indexOK(b->current_wp))dir=wp(b->current_wp)-v.origin;
    if(dir.Length2D()<1)return false;
    v.button&=~(IN_ATTACK|IN_ATTACK2);
    return closeShot(b,dir,true) && (v.button&IN_ATTACK);
}

// A confirmed flag thief has given away his disguise. Challenge only a
// nearby visible carrier. Keep the launcher off at point-blank range so
// the Demoman cannot dislodge his remaining trap or splash himself.
inline bool stopFlagTheft(bot_t* b){
    auto& v=b->pEdict->v;
    const auto& m=state[b-bots];
    if(v.playerclass!=TFC_CLASS_DEMOMAN || b->bot_has_flag || m.held || m.mode!=Free ||
       botdontshoot || b->nadePrimed || b->f_blinded_time>b->f_think_time ||
       v.movetype==MOVETYPE_FLY || v.waterlevel>1)return false;
    auto* thief=flagThief(b);
    if(!thief || thief->v.solid==SOLID_NOT || (thief->v.effects&EF_NODRAW))return false;
    Vector aim=thief->v.origin+thief->v.view_ofs*.35f;
    float range=(aim-v.origin).Length();
    if(range>370 || (range>150 && !linedUp(b,aim,.08f)))return false;
    TraceResult tr{};
    UTIL_TraceLine(v.origin+v.view_ofs,aim,dont_ignore_monsters,b->pEdict,&tr);
    if(tr.fStartSolid || tr.fAllSolid || (tr.flFraction<1 && tr.pHit!=thief))return false;
    if(b->enemy.ptr!=thief)b->enemy.f_firstSeen=b->f_think_time;
    b->enemy.ptr=thief;b->enemy.seenWithFlag=true;b->enemy.f_seenDistance=range;
    b->enemy.f_lastSeen=b->f_think_time;b->enemy.lastLocation=thief->v.origin;
    v.button&=~(IN_ATTACK|IN_ATTACK2|IN_JUMP);
    b->f_bunnyHopTime=b->f_think_time+.25f;
    BotSetFacing(b,aim);
    if(b->current_weapon.iId==TF_WEAPON_SHOTGUN){
        if(b->current_weapon.iClip<1 && b->current_weapon.iAmmo1<=0)return false;
        return shootStructure(b,aim,false);
    }
    if(!((v.weapons|b->bot_weapons)&(1<<TF_WEAPON_SHOTGUN)))return false;
    const int slot=weapon_defs[TF_WEAPON_SHOTGUN].iAmmo1;
    if(slot>=0 && slot<MAX_AMMO_SLOTS && !b->m_rgAmmo[slot] && b->current_weapon.iId==TF_WEAPON_GL)
        return false;
    UTIL_SelectItem(b->pEdict,"tf_weapon_shotgun");
    return true;
}
