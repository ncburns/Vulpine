// SPDX-License-Identifier: GPL-2.0-or-later
// Sightings inform the team. Only a fresh local trace authorizes fire.
struct GunReaction {
    edict_t* player=nullptr;
    unsigned graph=0;
    int stage=-1,team=-1,goal=-1,via=-1,exit=-1;
    float spawn=-1,last=-1,review=0,pick=0,swap=0,stride=0,peekAfter=0,hopAt=-1;
    edict_t* focus=nullptr;
    int serial=-1;
    Vector lateral{0,0,0};
    bool fromLoss=false;
};
inline GunReaction reactions[32]{};
inline GunReaction& reaction(bot_t* b){
    auto& r=reactions[b-bots];
    if(r.player!=b->pEdict || r.team!=b->current_team || r.graph!=vulpineGraphRevision ||
       r.spawn!=b->last_spawn_time || r.stage!=VulpineRelayStage() ||
       r.last>b->f_think_time || r.last+1.f<b->f_think_time){
        r={};r.player=b->pEdict;r.team=b->current_team;r.graph=vulpineGraphRevision;
        r.spawn=b->last_spawn_time;r.stage=VulpineRelayStage();
    }
    r.last=b->f_think_time;
    return r;
}
inline void observeGuns(bot_t* b){
    // Some job and combat paths bypass normal enemy acquisition. Keep
    // reporting independent of engagement, including for flag carriers.
    const auto& s=sweeps[b-bots];
    if(s.graph==vulpineGraphRevision && s.player==b->pEdict && s.spawn==b->last_spawn_time &&
       s.team==b->current_team && b->f_think_time>=s.at && b->f_think_time-s.at<.16f)return;
    Vector spot;
    visibleSentry(b,spot);
}
inline bool freeForGun(const bot_t* b){
    const auto& v=b->pEdict->v;const auto& m=state[b-bots];
    const float t=b->f_think_time;
    if(b->current_team<0 || b->current_team>=MAX_TEAMS || botdontshoot ||
       b->bot_has_flag || b->nadePrimed || b->sentryThrow.gun || b->tossNade ||
       v.health<=0 || v.deadflag!=DEAD_NO || v.playerclass==TFC_CLASS_CIVILIAN ||
       b->f_blinded_time>t || b->f_feigningTime>t || v.waterlevel>1 ||
       v.movetype==MOVETYPE_FLY || v.flags&FL_FROZEN || v.button&IN_USE ||
       m.mode!=Free || m.assisting || m.held || pursuingCarrier(b) ||
       gateRun(b) || gateClaim(b) || buildingHere(b) || tending(b) || requested(b) ||
       closeBuild(b) || pipeDuty(b) || spyFinish(b))return false;
    for(int j:{JOB_AVOID_AREA_DAMAGE,JOB_BIN_GRENADE,JOB_GET_UNSTUCK,JOB_ROCKET_JUMP,
               JOB_CONCUSSION_JUMP,JOB_DETPACK_WAYPOINT})
        if(BufferedJobIndex(b,j)>=0)return false;
    return true;
}
// Reuse the carrier's route comparison without using carry history or
// introducing randomness. Only replace a route when less exposed, and
// keep the original job and destination. No U-turns to chase a report.
inline bool flankGun(bot_t* b){
    const int tm=b->current_team,src=b->current_wp,goal=b->goto_wp;
    if(tm==0 && reaction(b).via>=0 && !lethalLane(b) && reaction(b).fromLoss){
        auto& prev=reaction(b);
        if(b->branch_waypoint==prev.via)b->branch_waypoint=-1;
        prev.via=prev.exit=-1;prev.fromLoss=false;
    }
    const auto& v=b->pEdict->v;
    if(tm<0 || tm>1 || botdontmove || !freeForGun(b) || !grounded(b) || v.waterlevel ||
       v.flags&FL_DUCKING || v.button&IN_JUMP || !vulpine::profiles::usable(src,tm) ||
       !vulpine::profiles::usable(goal,tm) || src==goal || (waypoints[src].flags&exactTravel))return false;
    auto& r=reaction(b);
    const float now=b->f_think_time;
    if(goal!=r.goal){r.goal=goal;r.via=r.exit=-1;}
    if(indexOK(r.via)){
        if(src==r.via || src==r.exit){r.via=src==r.exit?-1:r.exit;r.exit=-1;}
        if(!vulpine::profiles::usable(r.via,tm) || (indexOK(r.exit) && !vulpine::profiles::usable(r.exit,tm)) ||
           !route(src,r.via,tm) || pastFork(src,r.via,indexOK(r.exit)?r.exit:goal,tm)){
            r.via=r.exit=-1;
        }else{
            b->lastgoto_wp=goal;b->branch_waypoint=r.via;
            return true;
        }
    }
    if(now<r.review)return false;
    r.review=now+.42f;
    bool nearby=false;
    for(const auto& contact:contacts[tm])if(contact.current(b) &&
        (contact.point-v.origin).Length()<2180){nearby=true;break;}
    if(!nearby)return false;
    r.review=now+1.65f+.09f*int((b-bots)%6);
    Move temp{};temp.team=tm;temp.laneVia=b->branch_waypoint;
    reconsiderLane(b,temp,goal,true);
    if(!temp.routePicked || !indexOK(temp.laneVia))return false;
    r.fromLoss=lethalLane(b);r.via=temp.laneVia;r.exit=temp.laneExit;peeks[b-bots].gun=nullptr;
    return true;
}
struct GunAim {
    edict_t* gun=nullptr;
    int serial=0;
    Vector spot{0,0,0};
    bool visible=false;
};
inline bool aimAtGun(bot_t* b,GunAim& aim){
    if(!freeForGun(b))return false;
    const auto& v=b->pEdict->v;
    auto& r=reaction(b);
    const float now=b->f_think_time;
    const Vector eye=v.origin+v.view_ofs;
    const auto* chosen=gunReport(b,r.focus);
    if(!chosen || r.serial!=chosen->serial || !challengeGun(b,r.focus,chosen->point))chosen=nullptr;
    if(!chosen || now>=r.pick){
        if(!chosen && !r.focus && now<r.pick && !gunReport(b,b->enemy.ptr))return false;
        r.pick=now+.14f;
        float best=1.e9f;chosen=nullptr;
        for(const auto& g:contacts[b->current_team]){
            if(!g.current(b) || !challengeGun(b,g.gun,g.point))continue;
            const float dist=(g.point-eye).Length();
            if((dist>3100 && v.playerclass!=TFC_CLASS_SNIPER) ||
               (!g.entrenched() && now-g.seen>5 && g.gun!=b->enemy.ptr))continue;
            float score=dist-(g.lethal?1850:g.entrenched()?850:0)-g.contacts*68-(g.gun==b->enemy.ptr?245:0)-(g.gun==r.focus?130:0);
            if(score>=best || !peekClear(b,eye,g))continue;
            best=score;chosen=&g;
        }
        r.focus=chosen?chosen->gun:nullptr;
        if(!chosen)return false;
        r.serial=chosen->serial;
    }
    Vector spot;
    const bool seen=gunSpot(b,chosen->gun,spot);
    if(!seen){
        // Turn toward a teammate's call only when the lane is clear.
        // A report alone cannot aim the weapon through a corner.
        if((!chosen->lethal && now-chosen->seen>4) || !peekClear(b,eye,*chosen) || linedUp(b,chosen->point,.08f)){
            r.focus=nullptr;return false;
        }
        BotSetFacing(b,chosen->point);
        aim={chosen->gun,chosen->serial,chosen->point,false};
        return true;
    }
    reportGun(b,chosen->gun,spot);
    // The rifle has its own charge and alignment test. A Spy with
    // grenades retains the disguise and its ambush plan.
    if(v.playerclass==TFC_CLASS_SNIPER || (v.playerclass==TFC_CLASS_SPY && holdSpyFire(b)))return false;
    auto& enemy=b->enemy;
    if(enemy.ptr!=chosen->gun)enemy.f_firstSeen=now;
    enemy.ptr=chosen->gun;enemy.seenWithFlag=false;enemy.f_lastSeen=now;
    enemy.f_seenDistance=(spot-v.origin).Length();enemy.lastLocation=spot;
    if(v.playerclass==TFC_CLASS_SOLDIER && b->current_weapon.iId==TF_WEAPON_RPG)
        gunRocketAim(b,enemy.ptr,eye,spot);
    aim={enemy.ptr,chosen->serial,spot,true};
    BotSetFacing(b,spot);
    return true;
}
// Keep explosives away from the shooter and nearby allies. Do not
// interrupt a reload for an empty weapon when a better option is ready.
inline int gunWeapon(bot_t* b,Vector spot,const char*& name){
    const auto& v=b->pEdict->v;
    const auto& w=b->current_weapon;
    const float d=(spot-v.origin).Length();
    const bool blast=(v.playerclass==TFC_CLASS_SOLDIER || v.playerclass==TFC_CLASS_PYRO) &&
                     d>238.f && cleanLaunch(b,spot,165);
    struct Choice {int id;const char* command;int clip;};
    const Choice options[]={
        {TF_WEAPON_RPG,"tf_weapon_rpg",1},{TF_WEAPON_IC,"tf_weapon_ic",0},
        {TF_WEAPON_SUPERNAILGUN,"tf_weapon_superng",0},{TF_WEAPON_NAILGUN,"tf_weapon_ng",0},
        {TF_WEAPON_RAILGUN,"tf_weapon_railgun",0},{TF_WEAPON_SUPERSHOTGUN,"tf_weapon_supershotgun",2},
        {TF_WEAPON_SHOTGUN,"tf_weapon_shotgun",1}};
    for(const auto& opt:options){
        const int gun=opt.id;
        if((gun==TF_WEAPON_RPG || gun==TF_WEAPON_IC) && !blast)continue;
        if(gun!=w.iId && !((b->bot_weapons|v.weapons)&(1u<<gun)))continue;
        if(gun==TF_WEAPON_RAILGUN && d<440 && (w.iId==TF_WEAPON_SUPERSHOTGUN && w.iClip>=2))continue;
        const int slot=weapon_defs[gun].iAmmo1;
        bool ammo=slot>=0 && slot<MAX_AMMO_SLOTS && b->m_rgAmmo[slot]>0;
        if(w.iId==gun)ammo|=w.iAmmo1>0 || (opt.clip && w.iClip>=opt.clip && w.iClip<255);
        if(!ammo)continue;
        name=opt.command;return gun;
    }
    return 0;
}
// Test a normal standing jump only when the obstruction actually
// clears at jump height. The projected line never authorizes a shot.
inline bool riseForGun(bot_t* b,edict_t* gun){
    auto& v=b->pEdict->v;auto& r=reaction(b);
    const auto here=standing(v);
    if(botdontmove || b->f_think_time<r.peekAfter || !grounded(b) ||
       v.flags&FL_DUCKING || v.waterlevel || v.velocity.Length2D()>80 ||
       v.button&(IN_USE|IN_RELOAD) || (indexOK(b->current_wp) &&
       (waypoints[b->current_wp].flags&exactTravel)) ||
       boostBlocked(b,here) || !jumpHeadroom(b,here))return false;
    Vector drift=v.velocity;drift.z=0;
    const Vector land=here+drift*.7f;
    if(!walkway(b,here,land) && drift.Length2D()>5)return false;
    if(rotorJump(b,land) || !jumpHeadroom(b,land))return false;
    Vector temp;
    if(gunRocketAim(b,gun,v.origin+v.view_ofs,temp) ||
       !gunRocketAim(b,gun,v.origin+v.view_ofs+drift*.31f+Vector(0,0,38),temp))return false;
    r.hopAt=b->f_think_time;r.peekAfter=r.hopAt+1.35f;
    v.button|=IN_JUMP;
    return true;
}
inline bool fireAtGun(bot_t* b,const GunAim& aim){
    auto& v=b->pEdict->v;
    if(!aim.gun || !freeForGun(b))return false;
    v.button&=~IN_ATTACK;
    if(!aim.visible || b->enemy.ptr!=aim.gun || aim.gun->serialnumber!=aim.serial ||
       !hostileGun(b,aim.gun) || holdSpyFire(b))return false;
    // Use actual view angles after turning and check the first hit.
    // A player crossing the line, a wall, or a destroyed SG vetoes fire.
    const bool clearShot=alignedGun(b,aim.spot);
    if(heavyClass(b))return heavyAttack(b,clearShot);
    const char* name=nullptr;
    int gun=gunWeapon(b,aim.spot,name);
    if(!gun)return false;
    if(gun!=b->current_weapon.iId){
        auto& r=reaction(b);
        if(b->f_think_time>=r.swap){UTIL_SelectItem(b->pEdict,name);r.swap=b->f_think_time+.24f;}
        return true;
    }
    if((gun==TF_WEAPON_SUPERSHOTGUN || gun==TF_WEAPON_SHOTGUN || gun==TF_WEAPON_RPG) &&
       (b->current_weapon.iClip<(gun==TF_WEAPON_SUPERSHOTGUN?2:1) || b->current_weapon.iClip>=255)){
        v.button|=IN_RELOAD;return true;
    }
    if(gun==TF_WEAPON_RPG && v.playerclass==TFC_CLASS_SOLDIER){
        if(liveRpgHit(b,aim.gun)){v.button&=~IN_RELOAD;v.button|=IN_ATTACK;}
        else if(grounded(b) && linedUp(b,aim.spot,.96f))riseForGun(b,aim.gun);
    }else if(clearShot){v.button&=~IN_RELOAD;v.button|=IN_ATTACK;}
    return true;
}
// Aiming across the path must not turn a forward command into a rush
// at the gun. Walk the next safe part of the chosen detour in world space.
inline bool followGunFlank(bot_t* b){
    int at=b->current_wp,via=b->branch_waypoint;
    const auto& v=b->pEdict->v;
    if(!indexOK(at) || !indexOK(via) || !grounded(b) || v.waterlevel ||
       v.movetype==MOVETYPE_FLY || v.button&(IN_JUMP|IN_USE))return false;
    Vector here=standing(v);
    if((wp(at)-here).Length2D()<45)at=WaypointRouteFromTo(at,via,b->current_team);
    if(!vulpine::profiles::usable(at,b->current_team) || waypoints[at].flags&exactTravel)return false;
    Vector delta=wp(at)-here;
    if(delta.Length2D()<1 || !walkway(b,here,here+delta*std::min(1.f,80.f/delta.Length2D())))return false;
    delta.z=0;
    directSpeed(b,delta.Normalize()*runningSpeed(b));
    return true;
}
// One teammate covers the fuse from a different bearing. Pick the point
// once, then keep it while the thrower aims or moves away. If the helper
// leaves, another shooter can take over without waiting for the full fuse.
inline bool crossfire(bot_t* b,const GunAim& aim,Vector here,Vector dir){
    auto* q=pendingThrow(b,aim.gun);
    if(!q || !aim.visible || q->owner==b->pEdict || b->bot_has_flag ||
       b->nadePrimed || !freeForGun(b))return false;
    const int index=int(b-bots);
    const auto& v=b->pEdict->v;
    const float now=b->f_think_time;
    const Vector left(-dir.y,dir.x,0);
    if(q->partner!=index || q->renewed+.32f<now){
        if(q->partner>=0 && q->renewed+.32f>now)return false;
        const float separation=DotProduct(here-q->from,left);
        float bias=separation<0?-1.f:1.f;
        bool found=false;
        if(std::fabs(separation)>143){
            q->angle=here;
            found=true;
        }else for(float step:{118.f,-118.f,82.f,-82.f}){
            Vector pad,normal,exposed;
            if(std::fabs(separation+step*bias)<std::fabs(separation)+52.f ||
               !terrain(b,here+left*(step*bias),pad,normal) ||
               !walkway(b,here,pad) || !walkway(b,pad,here) ||
               !spaceAt(b,pad,std::fabs(step)/155.f,43.f) ||
               !gunFromEye(b,aim.gun,pad+v.view_ofs,exposed,false))continue;
            q->angle=pad;found=true;break;
        }
        if(!found)return false;
        q->partner=index;
    }
    auto move=q->angle-here;move.z=0;
    const float dist=move.Length2D();
    if(dist>145 || (dist>13 && (!walkway(b,here,q->angle) ||
                                  !spaceAt(b,q->angle,dist/155.f,43.f)))){
        q->partner=-1;return false;
    }
    q->renewed=now;b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
    if(dist<=13)b->f_move_speed=b->f_side_speed=0;
    else directSpeed(b,move.Normalize()*std::min({b->f_max_speed,dist*5.f,heavyClass(b)?76.f:155.f}));
    return true;
}
// Stay at firing range instead of following a pursuit job into the
// turret. Only use short, supported steps with a clear return.
inline bool keepGunRange(bot_t* b,const GunAim& aim){
    auto& v=b->pEdict->v;
    if(botdontmove || !grounded(b) || v.waterlevel || v.flags&FL_DUCKING ||
       v.button&(IN_USE|IN_JUMP) || (indexOK(b->current_wp) &&
       (waypoints[b->current_wp].flags&exactTravel)))return false;
    auto& r=reaction(b);
    Vector here=standing(v),dir=aim.spot-here;dir.z=0;
    const float d=dir.Length2D();
    if(d<1 || d>1500)return false;
    dir=dir.Normalize();
    if(crossfire(b,aim,here,dir))return true;
    if(b->f_think_time>=r.stride){
        r.stride=b->f_think_time+.42f;
        r.lateral=Vector(0,0,0);
        const Vector left(-dir.y,dir.x,0);
        const float bias=(int((b-bots)+int(b->f_think_time*1.15f))&1)?1.f:-1.f;
        for(float sign:{bias,-bias}){
            const auto step=(left*sign-dir*(d<350?1.f:0.f)).Normalize();
            const Vector to=here+step*68.f;
            Vector point;
            if(!walkway(b,here,to) || !walkway(b,to,here) ||
               !gunFromEye(b,aim.gun,to+v.view_ofs,point,false))continue;
            if(v.playerclass==TFC_CLASS_SOLDIER && b->current_weapon.iId==TF_WEAPON_RPG &&
               !gunRocketAim(b,aim.gun,to+v.view_ofs,point))continue;
            r.lateral=step;break;
        }
    }
    b->f_current_wp_deadline=b->f_think_time+BOT_WP_DEADLINE;
    if(r.lateral.Length2D()>.5f && walkway(b,here,here+r.lateral*45.f))
        directSpeed(b,r.lateral*std::min(b->f_max_speed,heavyClass(b)?65.f:116.f));
    else b->f_move_speed=b->f_side_speed=0;
    return true;
}
