// SPDX-License-Identifier: GPL-2.0-or-later
// Continuous capture maps. A leg is defined by its two live endpoints
// and attacking side, independent of names, message text, or script timing.
struct RelayOrder {
    const edict_t* player=nullptr;
    int serial=0,team=-1,attack=-1,home=-1,cap=-1;
    float last=0;
    bool arrived=false;
    int sniper=-1,view=-1;
    float survey=0;
    float spawn=0;
    int role=-1;
    int exitTop=-1,exitBase=-1;
    float exitSurvey=0;
};
inline RelayOrder orders[32]{};
inline bool areaJob(int job){
    switch(job){
        case JOB_ROAM:case JOB_PICKUP_ITEM:case JOB_PICKUP_FLAG:
        case JOB_MAINTAIN_OBJECT:case JOB_BUILD_SENTRY:case JOB_BUILD_DISPENSER:
        case JOB_BUILD_TELEPORT:case JOB_ESCORT_ALLY:case JOB_GET_AMMO:
        case JOB_FEIGN_AMBUSH:case JOB_SNIPE:case JOB_GUARD_WAYPOINT:
        case JOB_DEFEND_FLAG:case JOB_GET_FLAG:case JOB_CAPTURE_FLAG:
        case JOB_HARRASS_DEFENSE:case JOB_PIPETRAP:case JOB_INVESTIGATE_AREA:
        case JOB_PATROL_HOME:case JOB_PURSUE_ENEMY:case JOB_ATTACK_TELEPORT:
        case JOB_ROCKET_JUMP:return true;
        default:return false;
    }
}
inline bool obsoleteGun(const bot_t* b){
    return b->has_sentry && (!vulpine::profiles::usable(b->sentryWaypoint,b->current_team) ||
           !VulpinePost(b->sentryWaypoint,b->current_team));
}
inline void refreshOrders(bot_t* b){
    const int n=int(b-bots),tm=b->current_team;
    auto& o=orders[n];
    if(!vulpine::profiles::active(b) || !vulpine::profiles::relay()){o={};return;}
    const int a=vulpine::profiles::map.attacker,home=vulpine::profiles::map.home[a],cap=vulpine::profiles::map.goal[a];
    const bool known=o.player==b->pEdict && o.serial==b->pEdict->serialnumber &&
                     b->f_think_time>=o.last;
    o.last=b->f_think_time;
    if(known && o.team==tm && o.attack==a && o.home==home && o.cap==cap &&
       o.spawn==b->last_spawn_time && o.role==b->pEdict->v.playerclass)return;
    const int old=known?o.cap:-1;
    o={b->pEdict,b->pEdict->serialnumber,tm,a,home,cap,b->f_think_time};
    o.spawn=b->last_spawn_time;o.role=b->pEdict->v.playerclass;
    if(!known && !vulpine::profiles::map.advanced)return;
    // A bot can survive several captures. Drop the orders tied to its old
    // area once, but do not interrupt escaping damage or a primed grenade.
    for(int i=0;i<JOB_BUFFER_MAX;i++){
        if(!areaJob(b->jobType[i]))continue;
        if(b->jobType[i]==JOB_ROCKET_JUMP && b->job[i].phase>=3)continue;
        b->jobType[i]=JOB_NONE;b->job[i]={};
        b->job[i].waypoint=b->job[i].waypointTwo=-1;
    }
    for(auto& j:b->jobBlacklist)if(areaJob(j.type))j.type=JOB_NONE;
    b->branch_waypoint=b->goto_wp=b->lastgoto_wp=-1;
    b->f_pause_time=b->f_snipe_time=b->f_view_change_time=0;
    b->f_periodicAlert1=b->f_think_time;
    b->curr_wp_diff=-1;b->routeFailureTally=0;b->f_navProblemStartTime=0;
    b->f_current_wp_deadline=b->f_think_time+BOT_WP_DEADLINE;
    if(b->pEdict->v.playerclass!=TFC_CLASS_ENGINEER)return;
    // Unavailable buildings can still have maintenance jobs or hold a
    // build slot. Use owner commands and let the game confirm removal.
    const auto stale=[&](const edict_t* e){
        if(!indexOK(old) || !e || e->free || old==cap)return false;
        const Vector p=e->v.origin;
        return (p-waypoints[old].origin).Length()<570 &&
            (p-waypoints[cap].origin).Length()>850 &&
            (tm!=a || (p-waypoints[home].origin).Length()>520);
    };
    if(b->has_sentry && (obsoleteGun(b) || stale(b->sentry_edict)))
        FakeClientCommand(b->pEdict,"detsentry",nullptr,nullptr);
    if(b->has_dispenser && stale(b->dispenser_edict))
        FakeClientCommand(b->pEdict,"detdispenser",nullptr,nullptr);
    retireUnavailablePads(b);
}

// Keep a compact sample of the actual path through bends. Looking at the
// next goal in a straight line often points a scope into the wall behind it.
struct RelayLane {
    unsigned key=0;
    int side=-1,home=-1,goal=-1,count=0;
    int point[48]{};
    Vector at(int k)const{return waypoints[point[k]].origin;}
    int closest(Vector p)const{
        int k=0;float best=1e20f;
        for(int j=0;j<count;j++){
            float d=(p-at(j)).Length();
            if(d<best){best=d;k=j;}
        }
        return k;
    }
};
inline const RelayLane& activeLane(){
    static RelayLane lane{};
    const auto& m=vulpine::profiles::map;
    const int a=m.attacker,home=m.home[a],goal=m.goal[a];
    if(lane.key==m.serial && lane.side==a && lane.home==home && lane.goal==goal)return lane;
    lane={m.serial,a,home,goal};
    int path[MAX_WAYPOINTS],n=0,i=home;
    while(n<num_waypoints && (vulpine::profiles::usable(i,a) || VulpinePastPost(i,a))){
        path[n++]=i;
        if(i==goal)break;
        int next=WaypointRouteFromTo(i,goal,a);
        if(next==i)break;
        i=next;
    }
    if(n<2 || path[n-1]!=goal)return lane;
    lane.count=std::min(48,n);
    for(int k=0;k<lane.count;k++)lane.point[k]=path[k*(n-1)/(lane.count-1)];
    return lane;
}
inline bool sniperNode(int id,int tm){
    return vulpine::profiles::usable(id,tm) && VulpinePost(id,tm) &&
           ((waypoints[id].flags&W_FL_SNIPER) || normal(id));
}
inline Vector laneAim(int id){return waypoints[id].origin+Vector(0,0,9);}
inline int relayPerch(const bot_t* b){
    if(!indexOK(b->current_wp) || !vulpine::profiles::onward())return -1;
    const auto& lane=activeLane();
    if(lane.count<2)return -1;
    const int tm=b->current_team;
    const bool attack=tm==lane.side;
    auto& o=orders[b-bots];
    const bool enRoute=!o.arrived && o.sniper>=0 && b->goto_wp==o.sniper;
    if((enRoute || (o.survey>b->f_think_time && o.survey<=b->f_think_time+4)) &&
       o.home==lane.home && o.cap==lane.goal && o.team==tm &&
       (o.sniper<0 || (sniperNode(o.sniper,tm) && route(b->current_wp,o.sniper,tm))))return o.sniper;
    o.sniper=o.view=-1;
    const int last=lane.count-1;
    // Rank reachable posts first. Ordinary dry side positions are eligible
    // when the file has no usable Sniper marker for this team and leg.
    struct Candidate {int id,closestStep;float rank;};
    Candidate candidates[24];int count=0;
    for(int i=0;i<num_waypoints;++i){
        if(!sniperNode(i,tm))continue;
        const Vector p=waypoints[i].origin;
        const int closestStep=lane.closest(p);
        const float progress=float(closestStep)/last;
        if((p-lane.at(closestStep)).Length()>940 || (last>=4 && progress<(attack?.15f:.55f)))continue;
        int cost=WaypointDistanceFromTo(b->current_wp,i,tm);
        if(cost<0)continue;
        float rank=(waypoints[i].flags&W_FL_SNIPER?530.f:0.f)-
            850.f*std::fabs(progress-(attack?.60f:.90f))-.017f*cost-
            .32f*(p-lane.at(closestStep)).Length()+std::clamp(p.z-lane.at(closestStep).z,-96.f,110.f);
        // Break close ties per player and life. Keep the same preference
        // between scans and retain the sightline and overlap tests below.
        unsigned mix=unsigned(i+1)*2654435761u+unsigned(b-bots+1)*1597334677u+
                     unsigned(std::max(0.f,b->last_spawn_time)*37.f);
        mix=(mix^(mix>>16))*2246822519u;
        rank+=float(int((mix^(mix>>13))%121u)-60);
        for(const auto& other:orders)
            if(&other!=&o && other.team==tm && other.cap==lane.goal && other.sniper==i &&
               other.last>=b->f_think_time-1 && other.last<=b->f_think_time)rank-=950;
        int k=count;
        while(k && rank>candidates[k-1].rank){
            if(k<24)candidates[k]=candidates[k-1];
            --k;
        }
        if(k<24){candidates[k]={i,closestStep,rank};count=std::min(24,count+1);}
    }
    float high=-1e8f;
    for(int k=0;k<count;k++){
        const auto& c=candidates[k];
        if(c.rank+460<high)break;
        if(!route(b->current_wp,c.id,tm))continue;
        Vector p=waypoints[c.id].origin;
        if(VulpineHazard(p-Vector(0,0,34)) ||
           (!(waypoints[c.id].flags&W_FL_SNIPER) && !floorAt(b,p)))continue;
        const Vector eye=p+Vector(0,0,(waypoints[c.id].flags&W_FL_CROUCH)?-6.f:27.f);
        int rays=0;
        for(int j=attack?last:0;attack?j>c.closestStep:j<c.closestStep;j+=attack?-1:1){
            const Vector target=laneAim(lane.point[j]);
            const float range=(target-eye).Length2D();
            if(range<150 || range>2450 || std::fabs(eye.z-target.z)>range*.68f)continue;
            // On a long winding route the far end may be behind several
            // walls. Reserve checks for the visible, nearer corners too.
            if(std::abs(j-c.closestStep)>12 && (++rays%3)!=1)continue;
            float score=c.rank+.30f*std::min(1200.f,range)+100.f*std::abs(j-c.closestStep)/last;
            if(score<=high || !clear(eye,target))continue;
            high=score;o.sniper=c.id;o.view=lane.point[j];
        }
    }
    o.survey=b->f_think_time+(o.sniper<0?.85f:4.f);
    return o.sniper;
}
