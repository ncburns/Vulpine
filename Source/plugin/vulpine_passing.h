// SPDX-License-Identifier: GPL-2.0-or-later
// A pass changes only local movement. Keep the route, aim and current job.
struct Shoulder {
    edict_t *who=nullptr,*lead=nullptr;
    int serial=0;
    unsigned graph=0;
    float life=0,until=0,sign=0;
    Vector line{0,0,0};
};
inline Shoulder overtaking[32]{};
inline bool passingClient(const bot_t* b,const edict_t* e){
    return e && !e->free && e!=b->pEdict && e->v.solid!=SOLID_NOT &&
        (e->v.flags&(FL_CLIENT|FL_FAKECLIENT)) && e->v.team==b->current_team+1 &&
        e->v.health>0 && !e->v.deadflag && e->v.movetype!=MOVETYPE_FLY;
}
inline bool overtake(bot_t* b,edict_t* ahead,Vector axis,float speed){
    auto& m=overtaking[b-bots];
    const auto& v=b->pEdict->v;
    float t=b->f_think_time;
    const Vector at=standing(v);
    if((v.button&(IN_JUMP|IN_DUCK)) || v.flags&FL_DUCKING || b->sentryThrow.gun ||
       b->current_team<0 || b->current_team>=MAX_TEAMS || speed<140){m={};return false;}
    bool keep=m.who==b->pEdict && m.graph==vulpineGraphRevision && m.life==b->last_spawn_time &&
        m.until>=t && m.until<=t+2.51f && passingClient(b,m.lead) && m.lead->serialnumber==m.serial &&
        DotProduct(axis,m.line)>.46f;
    if(!keep)m={};
    auto* e=keep?m.lead:ahead;
    if(!passingClient(b,e))return false;
    if(keep)axis=m.line;
    const Vector right(axis.y,-axis.x,0),rel=e->v.origin-at;
    const float along=DotProduct(axis,rel),across=DotProduct(right,rel);
    float pace=std::min(b->f_max_speed,v.maxspeed>0?v.maxspeed:b->f_max_speed);
    const float other=DotProduct(axis,e->v.velocity);
    if(std::fabs(rel.z)>42 || along< -58 || along>206 || std::fabs(across)>(keep?85:40) ||
       std::fabs(DotProduct(right,e->v.velocity))>std::max(105.f,std::fabs(other)*.48f) ||
       (!keep && (along<18 || pace<other+26 || (other>50 && speed<pace*.65f))) ||
       (keep && other>pace+12)){m={};return false;}
    // Probe the shoulder and its continuation. Never start a pass onto a
    // narrow ledge, blind corner, hurt trigger, or occupied landing.
    // Mirror a head-on pass. Against a stopped crowd, prefer the open
    // side and hold it until our trailing edge clears the obstacle.
    const bool meeting=other<-35;
    const float first=keep?m.sign:meeting?1.f:across>3?-1.f:1.f;
    for(float sign:{first,-first}){
        if(keep && sign!=first)break;
        float offset=std::max(0.f,sign*across+56.f);
        Vector delta=axis*std::clamp(along-(meeting?108.f:56.f),along<46?0.f:12.f,98.f)+right*(sign*offset);
        if(offset<6)delta=axis*52;
        else if(meeting && along<100)delta=right*(sign*offset);
        const Vector side=at+delta,exit=side+axis*85;
        if(!passingRoom(b,at,side) || !passingRoom(b,side,exit) ||
           !safePickupLeg(b,at,side) || !safePickupLeg(b,side,exit))continue;
        if(!keep)m={b->pEdict,e,e->serialnumber,vulpineGraphRevision,b->last_spawn_time,t+2.5f,sign,axis};
        passing[b-bots]=Passing{};
        directSpeed(b,delta.Normalize()*pace);
        return true;
    }
    m={};
    return false;
}

struct Stock {int hp,armor,shells,nails,cells,rockets,primary,secondary;};
inline int missingStock(const bot_t* b){
    using namespace pickupInfo;
    const auto& v=b->pEdict->v;
#define VULPINE_STOCK(C,A,B) {PC_##C##_MAXHEALTH,PC_##C##_MAXARMOR,PC_##C##_MAXAMMO_SHOT,PC_##C##_MAXAMMO_NAIL,PC_##C##_MAXAMMO_CELL,PC_##C##_MAXAMMO_ROCKET,A,B}
    static const Stock stock[]={{},VULPINE_STOCK(SCOUT,4,3),VULPINE_STOCK(SNIPER,4,0),
        VULPINE_STOCK(SOLDIER,4,2),VULPINE_STOCK(DEMOMAN,4,2),VULPINE_STOCK(MEDIC,4,3),
        VULPINE_STOCK(HVYWEAP,4,2),VULPINE_STOCK(PYRO,4,4),VULPINE_STOCK(SPY,4,4),
        VULPINE_STOCK(ENGINEER,4,4),{},VULPINE_STOCK(CIVILIAN,0,0)};
#undef VULPINE_STOCK
    const int c=v.playerclass;
    if(c<1 || c>TFC_CLASS_CIVILIAN)return 0;
    const auto& s=stock[c];
    int mask=v.health<(v.max_health>0?v.max_health:s.hp)?Health:0;
    if(v.armorvalue<s.armor)mask|=Armor;
    if(b->grenades[0]>=0 && b->grenades[0]<s.primary)mask|=Primary;
    if(b->grenades[1]>=0 && b->grenades[1]<s.secondary)mask|=Secondary;
    auto low=[](int have,int cap){return have>=0 && have<cap;};
    if(low(engineerShells(b),s.shells))mask|=Shells;
    if((c==TFC_CLASS_ENGINEER || c==TFC_CLASS_PYRO || c==TFC_CLASS_HWGUY) &&
       low(engineerRounds(b,c==TFC_CLASS_PYRO?TF_WEAPON_FLAMETHROWER:TF_WEAPON_SPANNER),s.cells))mask|=Cells;
    if((c==TFC_CLASS_SCOUT || c==TFC_CLASS_MEDIC || c==TFC_CLASS_SNIPER || c==TFC_CLASS_ENGINEER || c==TFC_CLASS_SPY) &&
       low(engineerRounds(b,TF_WEAPON_NAILGUN),s.nails))mask|=Nails;
    if((c==TFC_CLASS_SOLDIER || c==TFC_CLASS_PYRO || c==TFC_CLASS_DEMOMAN || c==TFC_CLASS_ENGINEER) &&
       low(engineerRounds(b,TF_WEAPON_RPG),s.rockets))mask|=Rockets;
    return mask;
}
inline bool onWay(Vector rel,Vector axis,Vector& offset){
    float along=DotProduct(rel,axis);
    rel.z=0;
    Vector across=rel-axis*along;
    float side=across.Length2D();
    if(along<24 || along>148 || side<16 || side>52 || side-10>along*.43f)return false;
    offset=axis*along+across*((side-10.f)/side);
    return true;
}
// Sample at walking intervals. Bias the stride just enough to touch the
// bag, giving way to passers and buildings. Never create a pickup job.
inline void scoop(bot_t* b,Vector axis,float speed){
    using namespace pickupInfo;
    auto& v=b->pEdict->v;
    if(speed<50 || (v.button&(IN_JUMP|IN_DUCK)) || b->sentryThrow.gun || !g_engfuncs.pfnFindEntityInSphere ||
       b->current_team<0 || b->current_team>=MAX_TEAMS)return;
    static float scan[32]{};
    static Vector aim[32]{};
    int slot=int(b-bots);float now=b->f_think_time;auto& next=scan[slot];
    if(now<next && next-now<.09f){
        if(DotProduct(aim[slot],axis)>.94f)directSpeed(b,aim[slot]*speed);
        return;
    }
    next=now+.075f;aim[slot]=Vector(0,0,0);
    int need=missingStock(b);
    if(!need)return;
    Vector from=standing(v),dest;float best=180;
    edict_t* e=nullptr;
    while((e=FIND_ENTITY_IN_SPHERE(e,from,165.f)) && !FNullEnt(e)){
        if(!liveSupply(e,b->current_team) || !e->v.model || !e->v.classname)continue;
        const bool drop=!std::strcmp(STRING(e->v.classname),"tf_ammobox");
        const auto* info=find(e);
        if(drop){if(!(need&Ammo))continue;}
        else if(!info || (info->metal() && !engineer(b)) || (info->team && info->team!=b->current_team+1) ||
                !(info->items&need) || (!std::strstr(STRING(e->v.model),"pack.mdl") &&
                !std::strstr(STRING(e->v.model),"bag.mdl")))continue;
        Vector rel=e->v.origin-from,delta;
        if(std::fabs(rel.z)>40 || !onWay(rel,axis,delta) || delta.Length2D()>=best)continue;
        Vector target=from+delta;
        if(!passingRoom(b,from,target) || !safePickupLeg(b,from,target) ||
           !walkway(b,target,target+axis*32))continue;
        best=delta.Length2D();dest=delta;
    }
    if(best<180){aim[slot]=dest.Normalize();directSpeed(b,aim[slot]*speed);}
}

// Posts already have a return controller. Borrow it only for the trip
// out to a visible supply. Teammates alternate on a shared respawn.
struct PostTrip {
    const edict_t *who=nullptr,*bag=nullptr;
    unsigned graph=0;
    int serial=0,need=0;
    float life=0,last=-1,scan=0,until=0;
    Vector at{},dest{},bend{};
    bool via=false,returning=false;
};
inline PostTrip tripsForStock[32]{};
inline bool stockClaimed(const bot_t* b,const edict_t* bag){
    for(int k=0;k<32;k++){
        const auto& other=bots[k];const auto& trip=tripsForStock[k];
        if(&other==b || !other.is_used || other.current_team!=b->current_team ||
           trip.graph!=vulpineGraphRevision || trip.bag!=bag || other.pEdict!=trip.who ||
           trip.life!=other.last_spawn_time || trip.serial!=bag->serialnumber)continue;
        if(b->f_think_time-trip.last<.25f && trip.until>b->f_think_time)return true;
    }
    return false;
}
inline bool postRefill(bot_t* b,Vector post,float radius){
    using namespace pickupInfo;
    auto& v=b->pEdict->v;
    if(!used || !groundTraffic(b) || b->bot_has_flag || specialist(b) || b->enemy.ptr ||
       b->nadePrimed || b->sentryThrow.gun || state[b-bots].mode!=Free ||
       BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0 || BufferedJobIndex(b,JOB_GET_UNSTUCK)>=0)return false;
    const float t=b->f_think_time;
    const Vector from=standing(v);
    auto& trip=tripsForStock[b-bots];
    if(trip.who!=b->pEdict || trip.life!=b->last_spawn_time || trip.graph!=vulpineGraphRevision ||
       t<trip.last || t>trip.last+.5f || (post-trip.at).Length()>45)
        trip={b->pEdict,nullptr,vulpineGraphRevision,0,0,b->last_spawn_time,t,0,0,post,{}};
    trip.last=t;
    if(!trip.bag && !trip.returning){
        if(t<trip.scan || (post-from).Length()>96)return false;
        trip.scan=t+.3f;
        const int need=missingStock(b);
        if(!need)return false;
        float best=radius>200?radius+86:radius;
        for(int i=0;i<used;i++){
            const auto& a=records[i];const auto* bag=a.ent;
            if(!(a.items&need) || a.metal() || (a.team && a.team!=b->current_team+1) ||
               !liveSupply(bag,b->current_team) || bag->serialnumber!=a.serial || !bag->v.model)continue;
            const char* name=STRING(bag->v.model);
            if(!std::strstr(name,"pack.mdl") && !std::strstr(name,"bag.mdl"))continue;
            Vector p=bag->v.origin;
            if(std::fabs(p.z-post.z)>45 || (p-post).Length2D()>radius ||
               (p-from).Length2D()>=best || stockClaimed(b,bag))continue;
            Vector stand,n;
            if(!terrain(b,p+Vector(0,0,18),stand,n) || std::fabs(stand.z-p.z)>42)continue;
            // A short corner around a pillar is acceptable at a fixed
            // guard post. Validate the return leg before borrowing the bot.
            Vector bend=stand;
            bool via=!safePickupLeg(b,from,stand) || !safePickupLeg(b,stand,post);
            float length=(stand-from).Length2D();
            if(via){
                if(radius<200)continue;
                float shortest=best+1;
                auto corner=[&](Vector q){
                    float cost=(q-from).Length2D()+(stand-q).Length2D();
                    if(cost>=shortest || std::fabs(q.z-stand.z)>38)return;
                    Vector floor,n;
                    if(!terrain(b,q,floor,n) || !safePickupLeg(b,from,floor) ||
                       !safePickupLeg(b,floor,stand) || !safePickupLeg(b,stand,floor) ||
                       !safePickupLeg(b,floor,post))return;
                    bend=floor;shortest=cost;
                };
                corner(Vector(stand.x,post.y,post.z));
                corner(Vector(post.x,stand.y,post.z));
                if(shortest>best)for(int k=0;k<num_waypoints;k++)
                    if(normal(k) && (wp(k)-stand).Length2D()<best)corner(wp(k));
                if(shortest>best)continue;
                length=shortest;
            }
            trip.bag=bag;trip.serial=a.serial;trip.need=need&a.items;trip.dest=stand;
            trip.bend=bend;trip.via=via;
            best=length;trip.until=t+1.25f+best/std::max(120.f,b->f_max_speed*.68f);
        }
    }
    if(trip.bag && (t>trip.until || !liveSupply(trip.bag,b->current_team) ||
       trip.serial!=trip.bag->serialnumber || !(missingStock(b)&trip.need) ||
       (trip.bag->v.origin-trip.dest).Length2D()>18 || (from-trip.dest).Length2D()<10)){
        trip.bag=nullptr;trip.scan=t+4.f;trip.returning=true;
        trip.until=t+3.6f;
    }
    if(!trip.returning && !trip.bag)return false;
    Vector goal=trip.returning?post:trip.dest;
    if(trip.returning && (t>trip.until || (goal-from).Length2D()<20)){
        trip.returning=false;return false;
    }
    if(!safePickupLeg(b,from,goal)){
        if(!trip.via || (trip.bend-from).Length2D()<9 || !safePickupLeg(b,from,trip.bend)){
            trip.bag=nullptr;trip.returning=false;trip.scan=t+1;return false;
        }
        goal=trip.bend;
    }
    b->branch_waypoint=-1;b->f_pause_time=0;b->f_bunnyHopTime=t+.2f;
    b->f_current_wp_deadline=t+BOT_WP_DEADLINE;
    v.button&=~(IN_DUCK|IN_JUMP);
    steer(b,goal,std::min(b->f_max_speed,(goal-from).Length2D()*6.f),false);
    return true;
}
