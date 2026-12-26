// SPDX-License-Identifier: GPL-2.0-or-later
// Save the bot's working position separately from its current travel node.
// A supply node is only an approach. Only the ammo message ends the trip.
struct AmmoTrip {
    const edict_t *who=nullptr,*bag=nullptr,*miss=nullptr;
    unsigned level=0,graph=0;
    int role=0,items=0;
    float switchAfter=0;
    int team=-1,post=-1,via=-1,missVia=-1,serial=0,stage=-1,client=0;
    float life=0,scan=0,last=0,progress=0,best=1e8f,retry=0,touch=-1;
    bool active=false,back=false,local=false;
    Vector home{},goal{};
};
inline AmmoTrip ammoTrips[32]{};
inline bool ammoBag(const bot_t* b,const pickupInfo::Bag& a,int items){
    if(!(a.items&items) || a.metal() || (a.team && a.team!=b->current_team+1) ||
       !liveSupply(a.ent,b->current_team) || a.ent->serialnumber!=a.serial || !a.ent->v.model)return false;
    const char* model=STRING(a.ent->v.model);
    return model && (std::strstr(model,"pack.mdl") || std::strstr(model,"bag.mdl"));
}
inline bool supplySide(const bot_t* b,Vector to){
    if(assembly.level!=gateTime::level || assembly.home!=gateOrigin())return true;
    // Never set out for a pack beyond a solid timed gate.
    for(int i=0;i<assembly.count;i++){
        const auto& d=assembly.doors[i];if(!d.blocked())continue;
        auto center=(d.low+d.high)*.5f;
        float a=DotProduct(b->pEdict->v.origin-center,d.axis),z=DotProduct(to-center,d.axis);
        if((a<0 && z>0) || (a>0 && z<0))return false;
    }
    return true;
}
inline bool findAmmo(bot_t* b,AmmoTrip& r){
    const int tm=b->current_team,here=b->current_wp;
    const Vector from=standing(b->pEdict->v);
    float best=1e8f;
    auto offer=[&](const edict_t* e,Vector stand,int via,float cost){
        if(cost>=best)return;
        r.goal=stand;r.via=via;r.bag=e;r.serial=e?e->serialnumber:0;best=cost;
    };
    bool data=false;
    for(int i=0;i<pickupInfo::used;++i){
        const auto& a=pickupInfo::records[i];
        if(!(a.items&r.items) || a.metal() || !a.ent || a.ent->free ||
           a.serial!=a.ent->serialnumber || !a.ent->v.model)continue;
        const char* name=STRING(a.ent->v.model);
        if(!name || (!std::strstr(name,"pack.mdl") && !std::strstr(name,"bag.mdl")))continue;
        data=true;
        const auto* e=a.ent;
        if(!ammoBag(b,a,r.items) || (r.miss==e && r.retry>b->f_think_time) ||
           stockClaimed(b,e) || !supplySide(b,e->v.origin))continue;
        bool taken=false;
        for(const auto& mate:ammoTrips)
            if(&mate!=&r && mate.active && !mate.back && mate.bag==e && mate.serial==a.serial &&
               mate.team==tm && mate.level==gateTime::level && b->f_think_time-mate.last<.4f)taken=true;
        if(taken)continue;
        Vector stand,n;
        if(!terrain(b,e->v.origin+Vector(0,0,18),stand,n) || std::fabs(stand.z-e->v.origin.z)>44)continue;
        const float direct=(from-stand).Length();
        if(direct<350 && direct<best && (stand-r.home).Length()<360 &&
           safePickupLeg(b,from,stand) && safePickupLeg(b,stand,r.home)){
            offer(e,stand,-1,direct);continue;
        }
        if(!indexOK(here) || !indexOK(r.post))continue;
        for(int k=0;k<num_waypoints;k++){
            float last=(wp(k)-stand).Length();
            if(last>185 || !vulpine::profiles::usable(k,tm) ||
               (waypoints[k].flags&(W_FL_LADDER|W_FL_LIFT|W_FL_TFC_FLAG)))continue;
            int cost=WaypointDistanceFromTo(here,k,tm);
            if(cost<0 || cost+last>=best || !route(here,k,tm) || !route(k,r.post,tm) ||
               !safePickupLeg(b,wp(k),stand) || !safePickupLeg(b,stand,wp(k)))continue;
            offer(e,stand,k,cost+last);
        }
    }
    // Legacy maps without bag metadata may only advertise ammo waypoints.
    if(!data && indexOK(here) && indexOK(r.post))for(int i=0;i<num_waypoints;i++){
        if(!(waypoints[i].flags&W_FL_AMMO) || reservedStock(b,i) || !vulpine::profiles::usable(i,tm) ||
           !supplySide(b,wp(i)) || (i==r.missVia && r.retry>b->f_think_time))continue;
        int cost=WaypointDistanceFromTo(here,i,tm);
        if(cost>=0 && cost<best && route(here,i,tm) && route(i,r.post,tm))offer(nullptr,wp(i),i,cost);
    }
    return best<1e8f;
}
// Weapons share ammo slots in TFC. Use WeaponList to resolve them,
// including when an empty weapon has already been put away.
struct SupplyKit {int preferred,items,backup,other;};
inline SupplyKit supplyKit(int role){
    using namespace pickupInfo;
    switch(role){
        case TFC_CLASS_SCOUT: return {TF_WEAPON_NAILGUN,Nails,TF_WEAPON_SHOTGUN,0};
        case TFC_CLASS_SNIPER:return {TF_WEAPON_SNIPERRIFLE,Shells,TF_WEAPON_NAILGUN,0};
        case TFC_CLASS_SOLDIER:return {TF_WEAPON_RPG,Rockets,TF_WEAPON_SUPERSHOTGUN,TF_WEAPON_SHOTGUN};
        case TFC_CLASS_DEMOMAN:return {TF_WEAPON_GL,Rockets,TF_WEAPON_PL,TF_WEAPON_SHOTGUN};
        case TFC_CLASS_MEDIC:return {TF_WEAPON_SUPERNAILGUN,Nails,TF_WEAPON_SUPERSHOTGUN,TF_WEAPON_SHOTGUN};
        case TFC_CLASS_HWGUY:return {TF_WEAPON_AC,Shells,TF_WEAPON_SUPERSHOTGUN,TF_WEAPON_SHOTGUN};
        case TFC_CLASS_PYRO:return {TF_WEAPON_FLAMETHROWER,Cells,TF_WEAPON_IC,TF_WEAPON_SHOTGUN};
        case TFC_CLASS_SPY:return {TF_WEAPON_SUPERSHOTGUN,Shells,TF_WEAPON_NAILGUN,TF_WEAPON_TRANQ};
        case TFC_CLASS_ENGINEER:return {TF_WEAPON_SUPERSHOTGUN,Shells,TF_WEAPON_RAILGUN,0};
        default:return {}; // Civilians have no ranged weapon.
    }
}
inline bool meleeInHand(const bot_t* b){
    int id=b->current_weapon.iId;
    return id==TF_WEAPON_AXE || id==VALVE_WEAPON_CROWBAR || id==TF_WEAPON_KNIFE ||
           id==TF_WEAPON_SPANNER || id==TF_WEAPON_MEDIKIT;
}
inline int loadedRounds(const bot_t* b,int id){
    if(id<=0 || id>=int(b->combatClips.size()))return 0;
    const int n=b->current_weapon.iId==id?b->current_weapon.iClip:b->combatClips[id];
    return n>0 && n<255?n:0;
}
inline int supplyRounds(const bot_t* b,const SupplyKit& kit){
    int rounds=engineerRounds(b,kit.preferred);
    if(rounds<0 && kit.preferred==TF_WEAPON_SNIPERRIFLE)rounds=engineerRounds(b,TF_WEAPON_AUTORIFLE);
    if(rounds<0 && kit.items==pickupInfo::Shells)rounds=engineerShells(b);
    if(rounds<0 && kit.items==pickupInfo::Nails)rounds=engineerRounds(b,TF_WEAPON_NAILGUN);
    if(rounds<0 && kit.preferred==TF_WEAPON_GL)rounds=engineerRounds(b,TF_WEAPON_PL);
    if(rounds<0 && kit.items==pickupInfo::Rockets)rounds=engineerRounds(b,TF_WEAPON_RPG);
    if(loadedRounds(b,kit.preferred)>0)return std::max(1,rounds);
    return rounds;
}
inline void equipSupplyGun(bot_t* b,AmmoTrip& r,int weapon){
    if(weapon<=0 || weapon>=MAX_WEAPONS || weapon==b->current_weapon.iId ||
       b->f_think_time<r.switchAfter)return;
    const char* name=weapon==TF_WEAPON_SNIPERRIFLE?"tf_weapon_sniperrifle":weapon_defs[weapon].szClassname;
    if(!name[0])return;
    UTIL_SelectItem(b->pEdict,name);
    r.switchAfter=b->f_think_time+.4f;
}
inline int supplyBackup(const bot_t* b,const SupplyKit& kit){
    for(int id:{kit.backup,kit.other}){
        if(!id || !((b->bot_weapons|b->pEdict->v.weapons)&(1<<id)))continue;
        if(loadedRounds(b,id)>0 || engineerRounds(b,id)>0)return id;
    }
    return 0;
}
inline bool ammoRefill(bot_t* b){
    auto& r=ammoTrips[b-bots];auto& v=b->pEdict->v;
    const float now=b->f_think_time;
    const auto kit=supplyKit(v.playerclass);
    if(!kit.preferred || b->bot_has_flag || v.health<=0 || v.deadflag ||
       b->current_team<0 || b->current_team>=MAX_TEAMS){r={};return false;}
    const int stage=blueObjective(b)?bluePad():-1;
    if(r.role!=v.playerclass || r.who!=b->pEdict || r.client!=b->pEdict->serialnumber || r.life!=b->last_spawn_time ||
       r.team!=b->current_team || r.level!=gateTime::level || r.stage!=stage || now<r.last){
        r={};r.who=b->pEdict;r.client=b->pEdict->serialnumber;r.level=gateTime::level;
        r.team=b->current_team;r.life=b->last_spawn_time;r.stage=stage;r.role=v.playerclass;r.items=kit.items;
    }
    r.last=now;r.local=false;
    if(b->nadePrimed || b->sentryThrow.gun || v.waterlevel>1 || state[b-bots].mode!=Free ||
       BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0 || BufferedJobIndex(b,JOB_BIN_GRENADE)>=0)return false;
    if(now-b->last_spawn_time<.9f || state[b-bots].assisting || buildingHere(b) ||
       urgentRepair(b) || b->tossNade || requested(b) || (v.playerclass==TFC_CLASS_DEMOMAN &&
       b->currentJob>=0 && b->currentJob<JOB_BUFFER_MAX &&
       b->jobType[b->currentJob]==JOB_DETPACK_WAYPOINT && b->job[b->currentJob].phase>0))return false;
    const int rounds=supplyRounds(b,kit);
    if(rounds<0)return false; // WeaponList has not arrived yet.
    if(!rounds){
        // A loaded backup can be selected while moving. Don't take away
        // a working wrench, a healing kit, or a Demoman's prepared launch.
        if(!r.active && b->current_weapon.iId==TF_WEAPON_SPANNER && tending(b))return false;
        if(meleeInHand(b) || b->current_weapon.iId==kit.preferred)
            equipSupplyGun(b,r,supplyBackup(b,kit));
        if(r.back){r.back=false;r.bag=nullptr;r.via=-1;r.progress=now;r.best=1e8f;}
    }
    const Vector from=standing(v);
    if(!r.active){
        if(rounds || now<r.scan || !grounded(b) || v.movetype==MOVETYPE_FLY)return false;
        r.home=from;r.post=b->current_wp;
        int j=v.playerclass==TFC_CLASS_SNIPER?BufferedJobIndex(b,JOB_SNIPE):-1;
        if(j>=0 && vulpine::profiles::usable(b->job[j].waypoint,r.team) &&
           (wp(b->job[j].waypoint)-from).Length()<110)r.post=b->job[j].waypoint;
        r.active=true;r.back=false;r.bag=nullptr;r.graph=vulpineGraphRevision;
        r.via=-1;r.best=1e8f;r.progress=now;r.touch=-1;
        b->f_duck_time=0;
    }
    if(r.graph!=vulpineGraphRevision){
        r.graph=vulpineGraphRevision;r.scan=0;r.best=1e8f;r.progress=now;
        if(indexOK(r.post) && !vulpine::profiles::usable(r.post,r.team)){r={};return false;}
        if(!r.back){r.bag=nullptr;r.via=-1;}
    }
    if(!r.back && rounds>0){
        r.back=true;r.bag=nullptr;r.progress=now;r.best=1e8f;
        b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
        r.switchAfter=0;equipSupplyGun(b,r,kit.preferred);
    }
    if(!r.back){
        bool lost=r.bag && (r.bag->serialnumber!=r.serial || !liveSupply(r.bag,r.team));
        if(lost || now-r.progress>4.f || (r.touch>=0 && now-r.touch>.65f)){
            r.miss=r.bag;r.missVia=r.via;r.retry=now+3;r.bag=nullptr;r.via=-1;
            r.progress=now;r.best=1e8f;r.scan=now+.23f;r.touch=-1;
            b->goto_wp=b->branch_waypoint=-1;
        }
        if(!r.bag && r.via<0){
            if(now<r.scan){v.button&=~IN_ATTACK;return true;}
            if(!findAmmo(b,r)){
                r.scan=now+.55f;r.active=false;return false;
            }
            r.scan=0;r.progress=now;r.best=1e8f;
            b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
        }
    }
    const Vector target=r.back?r.home:r.goal,delta=target-from;
    int via=r.back?r.post:r.via;
    float distance=delta.Length();
    if(r.back && (distance<28 || now-r.progress>6.f)){
        equipSupplyGun(b,r,kit.preferred);
        if(distance<28 && indexOK(r.post) && (wp(r.post)-from).Length()<90)b->current_wp=r.post;
        b->goto_wp=b->lastgoto_wp=b->branch_waypoint=-1;
        b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
        int j=v.playerclass==TFC_CLASS_SNIPER?BufferedJobIndex(b,JOB_SNIPE):-1;
        if(j>=0){b->job[j].phase=0;b->job[j].f_bufferedTime=now;}
        r={};return false;
    }
    charges[b-bots]={};gunLocks[b-bots]={};
    b->f_snipe_time=b->f_pause_time=0;b->branch_waypoint=-1;
    v.button&=~IN_ATTACK;
    const bool direct=grounded(b) && v.movetype!=MOVETYPE_FLY && distance<352 &&
        (distance<16 || safePickupLeg(b,from,target));
    float left=distance;
    if(!direct && indexOK(via) && indexOK(b->current_wp)){
        int cost=WaypointDistanceFromTo(b->current_wp,via,r.team);
        if(cost>=0)left=cost+(wp(b->current_wp)-from).Length()+(wp(via)-target).Length();
    }
    if(left+10<r.best){r.progress=now;r.best=left;}
    if(direct){
        r.local=true;
        b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
        if(!r.back && distance<25 && r.touch<0)r.touch=now;
        steer(b,target,std::min(b->f_max_speed,delta.Length2D()*5.f));return true;
    }
    if(!grounded(b) && v.movetype!=MOVETYPE_FLY && distance<352 && !indexOK(via)){
        r.local=true;steer(b,target,std::min(b->f_max_speed,delta.Length2D()*4.f));return true;
    }
    if(indexOK(via) && indexOK(b->current_wp))return go(b,via);
    return false;
}
