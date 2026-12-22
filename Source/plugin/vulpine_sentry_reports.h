// SPDX-License-Identifier: GPL-2.0-or-later
// A team can act on a recent sighting without needing a chat job.
// Never look through a wall for a new target or carry a reused edict forward.
struct GunReport{
    edict_t* gun=nullptr;
    int serial=0,leg=-1;
    unsigned graph=0;
    Vector point{0,0,0},origin{0,0,0};
    float seen=-1,first=0;
    int contacts=0;
    bool current(const bot_t* b)const{
        const float age=b->f_think_time-seen;
        return gun && graph==vulpineGraphRevision && leg==VulpineRelayStage() && age>=0 && age<18.f &&
            gun->serialnumber==serial && hostileGun(b,gun) && (origin-gun->v.origin).Length()<22;
    }
};
inline GunReport contacts[MAX_TEAMS][8]{};
// Keep the ordinary enemy check and supplemental scan on one clock.
struct GunSweep {
    edict_t* player=nullptr;
    unsigned graph=0;
    float spawn=-1,at=-1;
    int team=-1;
};
inline GunSweep sweeps[32]{};
inline const GunReport* gunReport(const bot_t* b,const edict_t* gun){
    if(!gun || b->current_team<0 || b->current_team>=MAX_TEAMS)return nullptr;
    for(auto& r:contacts[b->current_team])if(r.gun==gun && r.current(b))return &r;
    return nullptr;
}
inline void reportGun(const bot_t* b,edict_t* gun,Vector spot){
    if(!hostileGun(b,gun) || botdontshoot || b->f_blinded_time>b->f_think_time)return;
    auto& board=contacts[b->current_team];
    auto* slot=&board[0];
    const float now=b->f_think_time;
    for(auto& r:board){
        if(r.gun==gun){slot=&r;break;}
        if(r.graph!=vulpineGraphRevision || !r.gun || r.seen<slot->seen)slot=&r;
    }
    auto& r=*slot;
    if(r.gun!=gun || !r.current(b)){
        r={gun,gun->serialnumber,VulpineRelayStage(),vulpineGraphRevision,spot,gun->v.origin,now,now,1};
    }else{
        r.point=spot;r.seen=now;
        // Persistent obstacles deserve attention even when another gun is closer.
        r.contacts=std::min(6,1+int((now-r.first)/1.25f));
    }
}

// One live grenade per team per gun. A report alone never reserves a throw.
// The fuse continues through death after release. An unthrown grenade does
// not tie up the team if the thrower dies, disconnects, or changes teams.
struct GunVolley {
    edict_t *gun=nullptr,*owner=nullptr;
    int serial=0,team=-1,stage=-1,ownerSerial=0;
    unsigned graph=0;
    float start=0,until=0,spawn=0;
    Vector from{0,0,0},base{0,0,0};
    bool airborne=false;
    int partner=-1;
    float renewed=0;
    Vector angle{0,0,0};
};
inline GunVolley volleys[32]{};
inline GunVolley* pendingThrow(const bot_t* b,const edict_t* gun){
    if(!gun)return nullptr;
    const float now=b->f_think_time;
    for(auto& q:volleys){
        if(q.gun!=gun || q.team!=b->current_team || now+.04f<q.start || now>=q.until ||
           q.graph!=vulpineGraphRevision || q.stage!=VulpineRelayStage() || q.serial!=gun->serialnumber ||
           (q.base-gun->v.origin).Length()>22 || !hostileGun(b,gun))continue;
        if(!q.airborne){
            const auto& owner=bots[&q-volleys];
            if(!owner.is_used || owner.pEdict!=q.owner || owner.last_spawn_time!=q.spawn ||
               owner.current_team!=q.team || q.owner->free || q.owner->serialnumber!=q.ownerSerial ||
               q.owner->v.deadflag!=DEAD_NO || q.owner->v.health<=0)continue;
        }
        return &q;
    }
    return nullptr;
}
inline void startVolley(bot_t* b,edict_t* gun){
    auto& q=volleys[b-bots];
    q={};q.gun=gun;q.serial=gun->serialnumber;q.base=gun->v.origin;
    q.team=b->current_team;q.stage=VulpineRelayStage();q.graph=vulpineGraphRevision;
    q.owner=b->pEdict;q.ownerSerial=q.owner->serialnumber;q.spawn=b->last_spawn_time;
    q.from=q.owner->v.origin;q.start=b->f_think_time;q.until=q.start+4.12f;
}
inline void throwReleased(bot_t* b,bool valid){
    auto& q=volleys[b-bots];
    if(!q.gun || q.airborne || q.owner!=b->pEdict || q.spawn!=b->last_spawn_time)return;
    if(!valid){q={};return;}
    q.airborne=true;
}
