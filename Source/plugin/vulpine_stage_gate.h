// SPDX-License-Identifier: GPL-2.0-or-later
// Vulpine 1.0.1. Temporary Engineer assignments. Do not change the graph,
// its sniper markers, or its authored rotation flags.
inline bool dustOpenings(const bot_t* b){
    if(opening.team!=1 || std::strcmp(STRING(gpGlobals->mapname),"dustbowl"))return false;
    const Vector caps[]={{2368,1696,-146},{-1632,-1864,-82},{544,768,36}};
    int stage=-1;
    for(int i=0;i<3;i++)if((waypoints[opening.cap].origin-caps[i]).Length()<54)stage=i;
    if(stage<0)return false;
    auto add=[&](Vector base,Vector target,Vector anchor){
        // Find the intended room by geometry, even in a renumbered FWP.
        int id=-1;float shortest=145;
        Vector d=target-base;d.z=0;
        Vector stand=base-d.Normalize()*64.f;
        for(int i=0;i<num_waypoints;i++){
            if(!vulpine::profiles::usable(i,1) || !VulpinePost(i,1) || (waypoints[i].flags&(W_FL_CROUCH|W_FL_LADDER)))continue;
            Vector pt=waypoints[i].origin;
            float r=(pt-anchor).Length();
            if(r>=shortest || std::fabs(pt.z-base.z)>16 || !route(b->current_wp,i,1))continue;
            Vector corner;
            if(!siteLeg(b,pt,stand,corner))continue;
            id=i;shortest=r;
        }
        if(id>=0 && floorAt(b,base) && floorAt(b,stand) && clear(base+Vector(0,0,7),target))
            opening.slots[opening.count++]={id,base,target};
    };
    // Aim at the first exposed stretch of each exit. The closed door
    // itself is below the ramp on stage two and behind a lintel on three.
    if(stage==0)add({-1866,2211,-219.875f},{-2175,2368,-380},{-1843,2208,-220});
    if(stage==1)add({2341,-684,-91.875f},{2060,0,-179},{2344,-760,-92});
    if(stage==2){
        // Looking south, the western booth is on the right. The left
        // booth needs its own approach around the dividing wall.
        add({-2164,-466,92.125f},{-2048,-1044,-8},{-2159,-434,92});
        add({-1935,-466,92.125f},{-2048,-1044,-8},{-1924,-397,92});
    }
    return opening.count>0;
}
// Sample the active attacking route only once per objective. Prefer the
// first gate on it. If there is no named gate, cover the early approach.
inline void findForwardPost(const bot_t* b){
    const int tm=b->current_team,enemy=1-tm;
    // A pair of deliberate walk-up sentry stances plus rear sites
    // identifies reserved window jobs on an authored A/D graph. Use
    // the mapper's aim and build projection instead of an inferred ray.
    if(!VulpineAutomatic() && indexOK(opening.cap)){
        int rear=0;
        StageDefence marked=opening;marked.count=0;
        for(int i=0;i<num_waypoints;i++){
            const auto f=waypoints[i].flags;
            if(!(f&W_FL_TFC_SENTRY) || !vulpine::profiles::usable(i,tm))continue;
            const Vector pos=waypoints[i].origin;
            if(!(f&W_FL_WALK) || (pos-waypoints[opening.cap].origin).Length2D()<1000){
                ++rear;continue;
            }
            const int aim=WaypointFindNearestAiming(pos);
            if(!indexOK(aim) || marked.count>=8)continue;
            Vector line=waypoints[aim].origin-pos;line.z=0;
            if(line.Length2D()<1)continue;
            const Vector base=pos+line.Normalize()*64;
            if(!floorAt(b,pos) || !floorAt(b,base) || !clear(pos,base))continue;
            marked.slots[marked.count++]={i,base,base+line.Normalize()*520};
        }
        if(rear && marked.count>=2){
            marked.authored=true;opening=marked;return;
        }
    }
    Vector lane[96];int count=0;
    int node=opening.home;
    float length=0;
    while(count<96 && length<2300 && node!=opening.cap){
        int next=WaypointRouteFromTo(node,opening.cap,enemy);
        if(!vulpine::profiles::usable(next,enemy) || node==next)break;
        length+=(waypoints[next].origin-waypoints[node].origin).Length();
        lane[count++]=waypoints[next].origin;
        node=next;
    }
    if(count<2)return;
    int gate=-1;
    for(const char* cls:{"func_door","func_wall_toggle"}){
        edict_t* e=nullptr;
        while((e=FIND_ENTITY_BY_CLASSNAME(e,cls)) && !FNullEnt(e)){
            if(e->free || !e->v.targetname)continue;
            const char* name=STRING(e->v.targetname);
            if(!std::strstr(name,"gate") && !std::strstr(name,"Gate") && !std::strstr(name,"GATE") &&
               !std::strstr(name,"barrier") && !std::strstr(name,"Barrier"))continue;
            Vector p=(e->v.absmin+e->v.absmax)*.5f;
            int nearest=-1;float dist=225;
            for(int i=0;i<count;i++){
                Vector delta=p-lane[i];
                if(std::fabs(delta.z)<190 && delta.Length2D()<dist){nearest=i;dist=delta.Length2D();}
            }
            if(nearest>=0 && (gate<0 || nearest<gate))gate=nearest;
        }
    }
    const int exit=std::min(count-1,gate<0?count/3:gate+1);
    // Without a real gate the first bend in a generated route can be
    // thousands of units away from the defended objective.
    if(VulpineAutomatic() && gate<0)return;
    // On other maps collect separated alternatives for additional
    // builders, leaving defensive positions close to the cap in reserve.
    for(int pass=0;pass<4;pass++){
    float best=1e7f;
    for(int i=0;i<num_waypoints;i++){
        if(!vulpine::profiles::usable(i,tm) || !VulpinePost(i,tm) || VulpineRefill(i,tm)>=0 ||
           (!(waypoints[i].flags&W_FL_TFC_SENTRY) && !normal(i)))continue;
        const Vector p=waypoints[i].origin;
        bool overlap=false;
        for(int k=0;k<pass;k++)if((opening.slots[k].base-p).Length()<(VulpineAutomatic()?320.f:246.f))overlap=true;
        if(overlap || (pass && (p-waypoints[opening.cap].origin).Length()<850))continue;
        if((p-lane[exit]).Length()>1300 || !route(b->current_wp,i,tm))continue;
        for(int j=exit;j<std::min(count,exit+4);j++){
            const Vector target=lane[j]+Vector(0,0,7);
            Vector v=target-p;v.z=0;float dist=v.Length2D();
            if(dist<235 || dist>1240)continue;
            // A post must sit on the defending side and see the approach.
            Vector flow=lane[j]-waypoints[opening.home].origin;flow.z=0;
            Vector dir=v.Normalize();
            if(flow.Length2D()<1 || DotProduct(dir,flow.Normalize())>-.05f)continue;
            float score=std::fabs(dist-520)+120*(j-exit)+
                ((waypoints[i].flags&W_FL_TFC_SENTRY)?0:175)+std::max(0.f,target.z-p.z)*.3f;
            if(score>=best || !clear(p+Vector(0,0,7),target))continue;
            Vector base,n,stand;
            if(!terrain(b,p,stand,n) || std::fabs(stand.z-p.z)>10 ||
               !terrain(b,stand+dir*64,base,n) || std::fabs(base.z-stand.z)>5 ||
               !firingWalk(b,stand,base) || !clear(base+Vector(0,0,7),target))continue;
            opening.slots[pass]={i,base,target};opening.count=pass+1;best=score;
        }
    }
    if(opening.count<=pass)break;
    }
}
inline edict_t* nearBuild(const bot_t*,const char*,Vector,bool);
inline bool postTaken(const bot_t* b,const StagePost& p){
    if(VulpineAutomatic()?gunSpaceTaken(b,p.base):reserved(b,p.id))return true;
    // A human, a Sniper, or another builder can be occupying the sill
    // without having a build job. Ignore people simply running through.
    for(int i=1;i<=gpGlobals->maxClients;i++){
        auto* pl=INDEXENT(i);
        if(!pl || pl->free || pl==b->pEdict || pl->v.team!=b->current_team+1 ||
           pl->v.health<=0 || pl->v.deadflag!=DEAD_NO || pl->v.velocity.Length2D()>35)continue;
        Vector d=pl->v.origin-p.base;
        if(std::fabs(d.z)<43 && d.Length2D()<40)return true;
    }
    for(const char* name:{"building_sentrygun","building_sentrygun_base","building_dispenser","building_teleporter"})
        if(nearBuild(b,name,p.base,false))return true;
    return false;
}
inline bool retiredWorkshop(const bot_t*,int);
inline int stagedGateSite(const bot_t* b){
    if(!indexOK(b->current_wp) || b->has_sentry || b->bot_has_flag || !stagedDefender(b) || completedSites(b))return -1;
    if(VulpineAutomatic() && gateTime::clock.opening<=b->f_think_time+5.f)return -1;
    if(!currentDefence(b) || (!opening.count && (opening.retry<=b->f_think_time || opening.retry>b->f_think_time+2))){
        opening=StageDefence{};
        opening.graph=vulpineGraphRevision;opening.cap=vulpine::profiles::map.defend(b->current_team);
        opening.home=vulpine::profiles::map.home[vulpine::profiles::map.attacker];opening.team=b->current_team;
        if(!dustOpenings(b))findForwardPost(b);
        opening.retry=b->f_think_time+2;
    }
    const auto& skip=reviews[b-bots];
    for(int i=0;i<opening.count;i++){
        const auto& p=opening.slots[i];
        if(p.spent || retiredWorkshop(b,p.id) || (skip.avoid==p.id && skip.until>b->f_think_time && skip.until<=b->f_think_time+22) ||
           !vulpine::profiles::usable(p.id,b->current_team) || !route(b->current_wp,p.id,b->current_team) || postTaken(b,p))continue;
        if(VulpineAutomatic() && gateTime::clock.opening-b->f_think_time <
           5.f+WaypointDistanceFromTo(b->current_wp,p.id,b->current_team)/std::max(100.f,b->f_max_speed))continue;
        return p.id;
    }
    return -1;
}
