// SPDX-License-Identifier: GPL-2.0-or-later
// Included in namespace vulpine::ai.
// Applies to both teams, including carriers and ordinary waypoint maps.
// All weapon changes still go through TFC and its CurWeapon acknowledgement.
inline bool heavyClass(const bot_t* b) {
    return b->pEdict->v.playerclass == TFC_CLASS_HWGUY;
}

inline bool heavyOwns(const bot_t* b, int id) {
    return b->current_weapon.iId == id ||
           ((b->bot_weapons | b->pEdict->v.weapons) & (1 << id)) != 0;
}

// The cannon feeds directly from shells. Its no-clip value may be -1 or
// 255. While the weapon list arrives the shotgun definitions can identify
// the shared shell slot. Do not mistake an uninitialized slot for ammo.
inline int heavyShells(const bot_t* b) {
    for (int gun : {TF_WEAPON_AC, TF_WEAPON_SHOTGUN, TF_WEAPON_SUPERSHOTGUN}) {
        const auto& def = weapon_defs[gun];
        if (def.iId == gun && def.iAmmo1 >= 0 && def.iAmmo1 < MAX_AMMO_SLOTS)
            return b->m_rgAmmo[def.iAmmo1];
    }
    return -1;
}

// A shotgun can still have shells in its magazine after the cannon
// has exhausted the shared reserve. CurWeapon also reports holstered guns.
inline int heavyGun(const bot_t* b) {
    const int shells = heavyShells(b);
    const int current = b->current_weapon.iId;
    if (heavyOwns(b, TF_WEAPON_AC) && shells != 0)
        return TF_WEAPON_AC; // keep it selected while the ammo slot is unknown
    if ((current == TF_WEAPON_SUPERSHOTGUN || current == TF_WEAPON_SHOTGUN) &&
        b->current_weapon.iClip > 0 && b->current_weapon.iClip < 255)
        return current;
    if (heavyOwns(b, TF_WEAPON_SUPERSHOTGUN) && (b->hw.superClip > 0 || shells >= 2))
        return TF_WEAPON_SUPERSHOTGUN;
    if (heavyOwns(b, TF_WEAPON_SHOTGUN) && (b->hw.singleClip > 0 || shells > 0))
        return TF_WEAPON_SHOTGUN;
    // Some servers report clips only after a weapon is drawn. Try each
    // unreported magazine once, never alternate two confirmed empty guns.
    if (heavyOwns(b, TF_WEAPON_SUPERSHOTGUN) && b->hw.superClip < 0)
        return TF_WEAPON_SUPERSHOTGUN;
    if (heavyOwns(b, TF_WEAPON_SHOTGUN) && b->hw.singleClip < 0)
        return TF_WEAPON_SHOTGUN;
    return 0;
}

inline bool heavyEquip(bot_t* b, int gun) {
    auto& hw = b->hw;
    if (gun == b->current_weapon.iId) {
        hw.pending = 0;
        return true;
    }
    if (hw.pending != gun || b->f_think_time >= hw.retry) {
        hw.pending = gun;
        hw.retry = b->f_think_time + .40f;
        const char* name = gun == TF_WEAPON_AC ? "tf_weapon_ac" :
                           gun == TF_WEAPON_SUPERSHOTGUN ? "tf_weapon_supershotgun" :
                           gun == TF_WEAPON_SHOTGUN ? "tf_weapon_shotgun" : "tf_weapon_axe";
        UTIL_SelectItem(b->pEdict, name);
    }
    return false;
}

// Get the main gun back out after resupply, even without an enemy.
// Drawing the cannon does not start firing or take over movement.
inline void readyCannon(bot_t* b) {
    if (!heavyClass(b) || b->nadePrimed || b->tossNade || !heavyOwns(b, TF_WEAPON_AC) ||
        heavyShells(b) <= 0) return;
    heavyEquip(b, TF_WEAPON_AC);
}

// Caller decides whether the target is safe and in range. A pending
// switch consumes the shot so the old shotgun cannot fire in that frame.
inline bool heavyAttack(bot_t* b, bool aligned, bool allowMelee = false) {
    // Give each unreported backup a full response interval before trying
    // another one. Any later CurWeapon message replaces the estimate.
    auto& hw = b->hw;
    if (b->f_think_time >= hw.retry) {
        if (hw.pending == TF_WEAPON_SUPERSHOTGUN && hw.superClip < 0) hw.superClip = 0;
        if (hw.pending == TF_WEAPON_SHOTGUN && hw.singleClip < 0) hw.singleClip = 0;
    }
    int gun = heavyGun(b);
    if (!gun && allowMelee && heavyOwns(b, TF_WEAPON_AXE)) gun = TF_WEAPON_AXE;
    if (!gun) return false;
    auto& buttons = b->pEdict->v.button;
    if (!heavyEquip(b, gun)) {
        buttons &= ~(IN_ATTACK | IN_RELOAD);
        return true;
    }
    if (!aligned) return true;
    if (gun == TF_WEAPON_AC && heavyShells(b) <= 0) return true;
    if ((gun == TF_WEAPON_SHOTGUN || gun == TF_WEAPON_SUPERSHOTGUN) &&
        (b->current_weapon.iClip <= 0 || b->current_weapon.iClip >= 255)) {
        if (heavyShells(b) > 0) buttons |= IN_RELOAD;
        return true;
    }
    buttons &= ~(IN_RELOAD | IN_ATTACK2);
    buttons |= IN_ATTACK;
    b->f_shoot_time = b->f_think_time + (gun == TF_WEAPON_AC ? 0.f : .3f);
    return true;
}

// Keep a short hysteresis band around an already engaged opponent.
// It never substitutes for a clear trace or an actual sighting.
inline bool cannonHeld(const bot_t* b) {
    const auto& hw=b->hw;
    return heavyClass(b) && !b->bot_has_flag && b->current_weapon.iId==TF_WEAPON_AC &&
        b->enemy.ptr && !b->enemy.ptr->free && hw.firingAt==b->enemy.ptr &&
        hw.firingSerial==b->enemy.ptr->serialnumber && b->f_think_time>=hw.lastFire &&
        b->f_think_time-hw.lastFire<.24f && heavyShells(b)>0;
}
inline bool usesDamLayout();
inline bool forwardRole(const bot_t* b) {
    if(usesDamLayout())return b->current_team==0;
    if((vulpine::profiles::map.kind==vulpine::profiles::Assault || vulpine::profiles::map.kind==vulpine::profiles::Shared) && vulpine::profiles::map.attacker>=0)
        return vulpine::profiles::map.attacker==b->current_team;
    return b->mission==ROLE_ATTACKER;
}
inline float cannonReach(const bot_t* b,bool underFire) {
    if(cannonHeld(b))return underFire?1030.f:895.f;
    return underFire?945.f:(forwardRole(b)?780.f:740.f);
}
inline bool cannonRayTo(const bot_t* b,const edict_t* target,Vector point) {
    TraceResult tr{};
    auto& v=b->pEdict->v;
    UTIL_TraceLine(v.origin+v.view_ofs,point,dont_ignore_monsters,b->pEdict,&tr);
    return !tr.fStartSolid && !tr.fAllSolid &&
           ((target && tr.pHit==target) || (!tr.pHit && tr.flFraction>=1.f));
}
inline bool cannonRay(const bot_t* b,Vector point) {
    return cannonRayTo(b,b->enemy.ptr,point);
}
inline bool cannonBodyVisible(const bot_t* b,const edict_t* e) {
    return heavyClass(b) && !b->bot_has_flag && e && e->v.playerclass>0 &&
        !(e->v.effects&EF_NODRAW) && b->pEdict->v.waterlevel<3 &&
        (e->v.origin-b->pEdict->v.origin).Length()<=cannonReach(b,b->f_injured_time+.68f>b->f_think_time) &&
        cannonRayTo(b,e,e->v.origin+e->v.view_ofs*.47f);
}
