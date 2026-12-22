// Modified for FoXBot FG5.7 Universal on 2026-12-19. See the accompanying change notes.
// Modified for FoXBot FG5.4 Universal on 2026-12-19. See the accompanying change notes.
// Modified for FoXBot FG5.3 Universal on 2026-12-19. See the accompanying change notes.
// SPDX-License-Identifier: GPL-2.0-or-later
// FG5 Universal, 2026-12-19. Included within namespace fg.
// Rank tagged sites for normal selection and fallback. Visibility
// samples are static viewpoints, never locations of unseen enemy players.
struct Rank {
    unsigned profile=0;
    float expires=0,value=0;
};
inline Rank ranks[2][2][MAX_WAYPOINTS]{};
inline float scoreSite(const bot_t* b,int id,bool exit){
    const int tm=b->current_team;
    auto& cache=ranks[tm][exit?1:0][id];
    float t=b->f_think_time;
    if(cache.profile==fg5::map.serial && cache.expires>t && cache.expires<=t+5)return cache.value;
    auto store=[&](float value){cache={fg5::map.serial,t+4.f,value};return value;};
    const Vector p=waypoints[id].origin;
    const int a=WaypointFindNearestAiming(p);
    if(!indexOK(a))return store(-500);
    Vector line=waypoints[a].origin-p;line.z=0;
    if(line.Length2D()<1)return store(-500);
    const Vector dir=line.Normalize();
    Vector site=p;
    if(!exit && !VulpineAutomatic() && !enabled()){
        bool fits=false;
        for(int trial=0;trial<5 && !fits;trial++){
            Vector foot,n;
            fits=terrain(b,station(id,trial,dir),foot,n) && std::fabs(foot.z-p.z)<=23 &&
                 fieldFootprint(b,foot,dir);
            if(fits)site=foot;
        }
        if(!fits)return store(-180);
    }
    const Vector base=site+dir*64;
    const Vector facing=dir*((waypoints[id].flags&W_FL_TFC_SENTRY_180)?1.f:-1.f);
    Vector floor,n;
    if(!terrain(b,base,floor,n) || std::fabs(floor.z-site.z)>22 || !clear(site,base))return store(-180);
    int longView=0,shortView=0,cover=0,nearby=0;
    int sniper=0,ordinary=0;
    // Deterministic bounded sampling, independent of waypoint ordering.
    const int stride=std::max(1,num_waypoints/38);
    for(int pass=0;pass<2;++pass){
        for(int k=pass?id%stride:0;k<num_waypoints;k+=pass?stride:1){
            if(!fg5::usable(k,1-tm) || (waypoints[k].flags&(W_FL_LADDER|W_FL_LIFT)))continue;
            bool deck=(waypoints[k].flags&W_FL_SNIPER)!=0;
            if(deck!=(pass==0))continue;
            Vector diff=waypoints[k].origin-base;
            const float length=diff.Length();
            if(length<100 || length>3650)continue;
            if(deck ? ++sniper>10 : ++ordinary>26)break;
            if(!clear(waypoints[k].origin+Vector(0,0,22),base+Vector(0,0,exit?-20:12)))continue;
            if(deck || length>=1080 || (diff.z>122 && length>610))longView+=deck?4:1;
            else {++nearby;diff.z=0;if(DotProduct(diff.Normalize(),facing)>.25f)++shortView;}
        }
    }
    for(Vector side : {Vector(1,0,0),Vector(-1,0,0),Vector(0,1,0),Vector(0,-1,0)})
        if(!clear(base,base+side*120))++cover;
    float value=(exit?8.f:2.5f)*std::min(cover,2)-longView*(exit?7.f:5.f);
    if(exit)return store(value-2.f*nearby);
    int target=fg5::map.defend(tm);
    if(!indexOK(target))target=fg5::map.destination(tm);
    bool covers=indexOK(target) && (waypoints[target].origin-base).Length()<940 &&
        clear(base,waypoints[target].origin);
    return store(value+std::min(shortView,4)*4.f+(covers?10.f:0.f)+
        (clear(base,base+facing*212)?3.f:-4.f));
}
inline bool occupiedPad(const bot_t* b,int i){
    for(auto& o:bots){
        if(&o==b || !o.is_used || o.current_team!=b->current_team)continue;
        int j=BufferedJobIndex(&o,JOB_BUILD_TELEPORT);
        if((o.tpExit && !o.tpExit->free && o.tpExitWP==i) ||
           (o.tpEntrance && !o.tpEntrance->free && o.tpEntranceWP==i) ||
           (j>=0 && o.job[j].waypoint==i))return true;
    }
    return false;
}
inline int authored(const bot_t* b,int type,int other=-1){
    if(!indexOK(b->current_wp) || !deviceJobs(b) || (enabled() && type==W_FL_TFC_SENTRY))return -1;
    const int team=b->current_team;
    bool sg=type==W_FL_TFC_SENTRY, exit=type==W_FL_TFC_TELEPORTER_EXIT;
    int choice=-1;float high=-1e8f;
    const auto& skip=reviews[b-bots];
    const auto* history=sg ? completedSites(b) : nullptr;
    int rank=9;
    int supported=-1;
    float least=1e9f;
    if(sg && !history){
        int post=stagedGateSite(b);
        if(post>=0)return post;
    }
    for(int i=0;i<num_waypoints;i++){
        if(!(waypoints[i].flags&type) || !VulpinePost(i,team) || !fg5::usable(i,team) ||
           (sg?reserved(b,i):occupiedPad(b,i)))continue;
        if(sg && stagePost(b,i))continue;
        int via=approachSite(b,i);
        if(via<0 || !indexOK(WaypointFindNearestAiming(waypoints[i].origin)))continue;
        const int refill=sg?VulpineRefill(i,team):-1;
        if(indexOK(refill)){
            const int aim=WaypointFindNearestAiming(waypoints[i].origin);
            auto dir=waypoints[aim].origin-waypoints[i].origin;dir.z=0;
            const Vector base=waypoints[i].origin+dir.Normalize()*64;
            if(!route(i,refill,team) || !route(refill,i,team) ||
               !coversObjective(b,i,base,dir) || postTaken(b,StagePost{i,base}))continue;
            // Opening gate jobs have first refusal. After that, prefer a
            // verified sustainable position over rolling another random site.
            if(siteRank(history,i)==0 && !(skip.avoid==i && skip.until>b->f_think_time &&
               skip.until<=b->f_think_time+22)){
                // Node indices have no tactical order. Rank the actual
                // projected footprint and the complete resupply loop.
                const int goal=fg5::map.defend(team);
                float range=(base-waypoints[goal].origin).Length();
                float metal=(base-waypoints[refill].origin).Length();
                int loop=WaypointDistanceFromTo(i,refill,team)+WaypointDistanceFromTo(refill,i,team);
                float cost=.9f*metal+.3f*loop+.95f*std::fabs(range-285.f);
                if(metal>385 || range>550 || loop>960)cost+=1500;
                if(cost<least){least=cost;supported=i;}
                continue;
            }
        }
        int d=WaypointDistanceFromTo(b->current_wp,via,team);
        if(d<0)continue;
        if(via!=i)d+=int((waypoints[via].origin-waypoints[i].origin).Length());
        if(indexOK(other)){
            int a=WaypointDistanceFromTo(other,i,team),z=WaypointDistanceFromTo(i,other,team);
            // Mid-map can be well under 1400 units on compact stages.
            const int minimum=VulpineAutomatic()?440:1400;
            if((a>=0 && a<minimum) || (z>=0 && z<minimum))continue;
        }
        float value=-(sg||exit?.0017f:.01f)*d;
        if(sg||(exit && !enabled())){
            const float score=scoreSite(b,i,exit);
            if(score<=-180)continue;
            value+=score-rebuildCost(history,i);
            // Sample once per job offer, not while moving to a chosen spot.
            // All safe authored guns can compete, even late in a long file.
            // A small chance of wider exploration keeps less common sites viable.
            if(sg)value+=random_long(0,1000)<85?random_long(0,90):random_long(0,29);
            if(sg && fg5::onward() && indexOK(fg5::map.defend(team))){
                const Vector goal=waypoints[fg5::map.defend(team)].origin;
                const float range=(goal-waypoints[i].origin).Length();
                // A remote post along the old attack route should lose to
                // a usable gun with a sightline into the new objective.
                value-=.15f*std::max(0.f,range-480.f);
                if(range<740 && clear(waypoints[i].origin,goal))value+=45;
            }
        }
        if(skip.avoid==i && skip.until>b->f_think_time && skip.until<=b->f_think_time+22)value-=800;
        const bool blocked=skip.avoid==i && skip.until>b->f_think_time && skip.until<=b->f_think_time+22;
        int order=history?siteRank(history,i)+(blocked?3:0):0;
        if(order<rank || (order==rank && value>high)){choice=i;high=value;rank=order;}
    }
    return supported>=0?supported:choice;
}
