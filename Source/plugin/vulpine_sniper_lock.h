// SPDX-License-Identifier: GPL-2.0-or-later
// Included in namespace vulpine::ai.
// Live sentries are independent of the waypoint set and of the builder's
// identity. Only use a client owner as a last resort for team recognition.
inline bool hostileGun(const bot_t* b,const edict_t* e){
    if(!e || e->free || !e->v.classname || std::strcmp(STRING(e->v.classname),"building_sentrygun") ||
       e->v.health<=0 || e->v.flags&FL_KILLME || e->v.effects&EF_NODRAW ||
       b->current_team<0 || b->current_team>=MAX_TEAMS)return false;
    int tm=BotTeamColorCheck(e);
    if(tm<0)tm=e->v.team-1;
    if(tm<0 || tm>=MAX_TEAMS){
        auto* owner=e->v.owner;
        if(!owner || owner->free || !(owner->v.flags&(FL_CLIENT|FL_FAKECLIENT)))return false;
        tm=owner->v.team-1;
    }
    return tm>=0 && tm<MAX_TEAMS && tm!=b->current_team &&
           !(team_allies[b->current_team]&(1<<tm));
}
inline bool rifleAmmo(const bot_t* b){
    const int slot=weapon_defs[TF_WEAPON_SNIPERRIFLE].iAmmo1;
    if(slot>=0 && slot<MAX_AMMO_SLOTS && b->m_rgAmmo[slot]>0)return true;
    if(b->current_weapon.iId==TF_WEAPON_SNIPERRIFLE && b->current_weapon.iAmmo1>0)return true;
    if(weapon_defs[TF_WEAPON_SNIPERRIFLE].iId==TF_WEAPON_SNIPERRIFLE &&
       slot>=0 && slot<MAX_AMMO_SLOTS)return false;
    const auto& alt=weapon_defs[TF_WEAPON_AUTORIFLE];
    return alt.iId==TF_WEAPON_AUTORIFLE && alt.iAmmo1>=0 && alt.iAmmo1<MAX_AMMO_SLOTS &&
           b->m_rgAmmo[alt.iAmmo1]>0;
}
struct GunLock {
    edict_t *player=nullptr,*gun=nullptr;
    unsigned graph=0;int serial=0;
    float spawn=0,seen=-1;
    Vector point{0,0,0},from{0,0,0};
    bool valid(const bot_t* b) const {
        return gun && player==b->pEdict && graph==vulpineGraphRevision && spawn==b->last_spawn_time &&
               seen<=b->f_think_time && b->f_think_time-seen<.65f &&
               gun->serialnumber==serial && hostileGun(b,gun);
    }
    void observe(bot_t* b,edict_t* e,Vector spot){
        *this={b->pEdict,e,vulpineGraphRevision,e->serialnumber,b->last_spawn_time,b->f_think_time,
               spot,b->pEdict->v.origin};
    }
};
inline GunLock gunLocks[32]{};
#include "vulpine_sentry_reports.h"
// Also used to evaluate a prospective peek at an already reported gun.
// A hypothetical eye must never create a sighting, a lock, or a shot.
inline bool gunFromEye(const bot_t* b,const edict_t* e,Vector eye,Vector& spot,bool observing){
    if(!hostileGun(b,e))return false;
    const Vector size=e->v.absmax-e->v.absmin;
    const bool box=size.x>0 && size.y>0 && size.z>0;
    const Vector center=box?(e->v.absmin+e->v.absmax)*.5f:e->v.origin;
    // Include peripheral glimpses during a turn or a run. Still require
    // a forward sightline. Do not acquire a gun behind the sniper.
    if(observing && !linedUp(b,center,.08f))return false;
    Vector line=center-eye;
    Vector side=Vector(-line.y,line.x,0).Normalize();
    const float half=box?std::min(size.x,size.y)*.5f:0;
    const float height=box?size.z*.5f:0;
    bool fallback=false;
    for(float dz:{0.f,.61f,.88f,-.44f,-.83f}){
        for(float dx:{0.f,.68f,-.68f,.91f,-.91f}){
            Vector sample=center+side*(dx*half)+Vector(0,0,dz*height);
            TraceResult tr{};
            UTIL_TraceLine(eye,sample,dont_ignore_monsters,b->pEdict,&tr);
            if(tr.fStartSolid || tr.fAllSolid)continue;
            if(tr.pHit==e){spot=sample;return true;}
            // Expanded bounds can be slightly wider than the actual gun.
            // Prefer an actual contact on another sample over empty space.
            if(!fallback && !tr.pHit && tr.flFraction>=1.f){
                spot=sample;fallback=true;
            }
            if(!box)break;
        }
        if(!box)break;
    }
    // A mid-plane grid misses the silhouette at an oblique angle. Test
    // the inset edges of the real box. A clear ray into the expanded
    // bounding box alone is insufficient for these very thin strips.
    if(box){
        Vector extent(std::max(0.f,size.x*.5f-1.15f),std::max(0.f,size.y*.5f-1.15f),
                      std::max(0.f,height-1.15f));
        for(float h:{0.f,1.f,-1.f})for(float x:{1.f,-1.f})for(float y:{1.f,-1.f}){
            Vector p=center+Vector(x*extent.x,y*extent.y,h*extent.z);
            TraceResult tr{};
            UTIL_TraceLine(eye,p,dont_ignore_monsters,b->pEdict,&tr);
            if(!tr.fStartSolid && !tr.fAllSolid && tr.pHit==e){spot=p;return true;}
        }
    }
    return fallback;
}
inline bool exposedGun(const bot_t* b,const edict_t* e,Vector& spot){
    return gunFromEye(b,e,b->pEdict->v.origin+b->pEdict->v.view_ofs,spot,true);
}
inline edict_t* scanSentries(bot_t* b,Vector& aim){
    if(b->bot_has_flag || b->pEdict->v.playerclass!=TFC_CLASS_SNIPER)return nullptr;
    edict_t* pick=nullptr;
    float best=1e9f;
    edict_t* e=nullptr;
    while((e=FIND_ENTITY_BY_CLASSNAME(e,"building_sentrygun")) && !FNullEnt(e)){
        Vector spot;
        if(!exposedGun(b,e,spot))continue;
        float score=(spot-b->pEdict->v.origin).Length()-(e==b->enemy.ptr?175.f:0.f);
        if(score<best){best=score;pick=e;aim=spot;}
    }
    return pick;
}
