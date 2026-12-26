// SPDX-License-Identifier: GPL-2.0-or-later
// Last few steps of supply jobs. Live pickups may be displaced on
// derivative maps that reuse the original map's waypoint graph.
struct BagSearch {
    const edict_t *who=nullptr,*skip=nullptr,*goal=nullptr;
    int wp=-1,team=-1,kind=0,serial=0;
    float spawn=0,scan=0,last=0,until=0,progress=0,best=0;
    unsigned graph=0;
    Vector stand{0,0,0};
};
inline BagSearch nearbyBags[32]{};
inline bool liveSupply(const edict_t* e,int team){
    return e && !e->free && !e->v.owner && !(e->v.flags&FL_KILLME) &&
        !(e->v.effects&EF_NODRAW) && e->v.solid!=SOLID_NOT &&
        (!e->v.team || e->v.team==team+1);
}
inline bool safePickupLeg(const bot_t* b,Vector from,Vector to){
    if(!firingWalk(b,from,to))return false;
    // Some authored maps use a damage trigger over ordinary dry ground.
    edict_t* hurt=nullptr;
    while((hurt=FIND_ENTITY_BY_CLASSNAME(hurt,"trigger_hurt")) && !FNullEnt(hurt)){
        if(hurt->free || hurt->v.solid==SOLID_NOT || hurt->v.dmg<=0)continue;
        Vector low=hurt->v.absmin-Vector(16,16,36),high=hurt->v.absmax+Vector(16,16,36);
        float start=0,end=1;
        for(int k=0;k<3 && start<=end;++k){
            float d=to[k]-from[k];
            if(std::fabs(d)<.01f){if(from[k]<low[k] || from[k]>high[k])start=2;continue;}
            float a=(low[k]-from[k])/d,z=(high[k]-from[k])/d;
            if(a>z)std::swap(a,z);
            start=std::max(start,a);end=std::min(end,z);
        }
        if(start<=end)return false;
    }
    return true;
}
// Do not let a generic FoXBot health, armor or ammo job park on a
// reserved metal bag even while that pickup is recharging.
inline bool reservedStock(const bot_t* b,int wp){
    if(engineer(b) || !indexOK(wp))return false;
    for(int i=0;i<pickupInfo::used;++i){
        const auto& a=pickupInfo::records[i];
        if(!a.metal() || !a.ent || a.ent->free || a.serial!=a.ent->serialnumber)continue;
        Vector d=a.ent->v.origin-waypoints[wp].origin;
        if(std::fabs(d.z)<48 && d.Length2D()<48)return true;
    }
    return false;
}
inline bool collectNearby(bot_t* b,job_struct& job,int kind){
    using namespace pickupInfo;
    const int tm=b->current_team,id=job.waypoint;
    auto& v=b->pEdict->v;
    if(tm<0 || tm>1 || !indexOK(id) || !WaypointAvailable(id,tm) ||
       v.waterlevel>1 || !(v.flags&FL_ONGROUND) || v.movetype==MOVETYPE_FLY ||
       b->bot_has_flag || b->nadePrimed || immediateThreat(b))return false;
    auto& s=nearbyBags[b-bots];
    const Vector from=standing(v),wp=waypoints[id].origin;
    const float t=b->f_think_time;
    if(s.who!=b->pEdict || s.spawn!=b->last_spawn_time || s.graph!=vulpineGraphRevision || s.team!=tm ||
       s.wp!=id || s.kind!=kind || t<s.last || t>s.last+1){
        s={};s.who=b->pEdict;s.spawn=b->last_spawn_time;s.graph=vulpineGraphRevision;
        s.wp=id;s.kind=kind;s.team=tm;
    }
    if(!s.goal && (wp-from).Length()>126)return false;
    s.last=t;
    if(s.goal && (!liveSupply(s.goal,tm) || s.goal->serialnumber!=s.serial ||
       (s.goal->v.origin-s.stand).Length2D()>16 || t>s.progress+1.1f)){
        s.skip=s.goal;s.until=t+4;s.goal=nullptr;s.scan=0;
    }
    if(t>=s.scan){
        s.scan=t+.24f;
        if(s.goal && (!safePickupLeg(b,from,s.stand) || !clear(v.origin+v.view_ofs,s.goal->v.origin))){
            s.skip=s.goal;s.until=t+2;s.goal=nullptr;
        }
        if(!s.goal){
            float best=1e7f;
            const bool eng=kind==Ammo && engineer(b);
            int need=kind;
            if(eng){
                need=0;
                if(needsMetal(b))need|=Cells;
                auto low=[](int n,int limit){return n>=0 && n<=limit;};
                if(low(engineerShells(b),12))need|=Shells;
                if(low(engineerRounds(b,TF_WEAPON_RPG),5))need|=Rockets;
                if(low(engineerRounds(b,TF_WEAPON_NAILGUN),8))need|=Nails;
            }
            for(const char* cls:{"info_tfgoal","i_t_g","item_tfgoal","item_healthkit","item_battery"}){
                const bool kit=!std::strcmp(cls,"item_healthkit"),battery=!std::strcmp(cls,"item_battery");
                if((kit && kind!=Health) || (battery && kind!=Armor))continue;
                edict_t* e=nullptr;
                while((e=FIND_ENTITY_BY_CLASSNAME(e,cls)) && !FNullEnt(e)){
                    if(!liveSupply(e,tm) || (e==s.skip && t<s.until))continue;
                    const Vector delta=e->v.origin-wp;
                    if(delta.Length2D()>280 || std::fabs(delta.z)>78)continue;
                    const auto* meta=find(e);
                    if(meta && ((meta->team && meta->team!=tm+1) || (meta->metal() && !engineer(b))))continue;
                    const char* model=e->v.model?STRING(e->v.model):"";
                    const bool pack=std::strstr(model,"pack.mdl") || std::strstr(model,"bag.mdl");
                    if(!kit && !battery && !pack && (!meta || !meta->items || !e->v.model ||
                         std::strstr(model,"flag") || *model=='*'))continue;
                    if(meta && meta->items && !(meta->items&need))continue;
                    if(eng && upgrading(b) && meta && meta->items && !(meta->items&Cells))continue;
                    float score=(from-e->v.origin).Length()+.35f*delta.Length2D();
                    if(eng && meta && (meta->items&need)==need)score-=70;
                    if(score>=best || !clear(v.origin+v.view_ofs,e->v.origin))continue;
                    Vector stand,n;
                    if(!terrain(b,e->v.origin+Vector(0,0,18),stand,n) ||
                       std::fabs(stand.z-e->v.origin.z)>42 || !safePickupLeg(b,from,stand))continue;
                    best=score;s.stand=stand;s.goal=e;s.serial=e->serialnumber;
                    s.progress=t;s.best=1e6f;
                }
            }
        }
    }
    if(!s.goal)return false;
    float d=(s.stand-from).Length2D();
    if(d+5<s.best){s.progress=t;s.best=d;}
    if(d<12 && (wp-s.stand).Length2D()<16)return false; // normal respawn wait
    job.phase=0;job.phase_timer=0;
    walkTo(b,s.stand,true);
    if(d<9)b->f_move_speed=b->f_side_speed=0;
    supply[b-bots].steered=t;
    return true;
}
