// SPDX-License-Identifier: GPL-2.0-or-later
// Evaluate several actual firing lanes, rather than picking a gun and
// giving up on the whole task when that gun has no reachable throw.
inline bool ambushLane(bot_t* b,Move& m,Ambush& q,Vector previous,bool retry){
    const auto& v=b->pEdict->v;
    const bool disguised=undercover(b);
    float best=1e8f,escape=1e8f;
    q.escape=v.origin;
    auto consider=[&](Vector pos,int via,float cost){
        const float range=(q.point-pos).Length2D();
        if(range<245 || range>645)return;
        bool cover=screened(pos,q.point);
        if(cover && cost<escape && via<0){q.escape=pos;escape=cost;}
        if(!cover && !disguised)return;
        cost+=std::fabs(range-325)*.40f+(cover?0:520);
        if(retry && (pos-previous).Length2D()<95)cost+=390;
        for(const auto& mate:ambush){
            if(mate.target!=q.target || mate.serial!=q.serial || &mate==&ambush[b-bots])continue;
            const auto& step=state[&mate-ambush];
            if(step.team==m.team && step.last>b->f_think_time-.6f &&
               (step.mode==SpyApproach || step.mode==SpyThrow) && (mate.post-pos).Length()<120)cost+=400;
        }
        if(cost>=best)return;
        Toss shot;
        if(!lobAtGun(b,q.target,pos+Vector(0,0,28),q.point,176,shot,true))return;
        q.post=pos;q.via=via;best=cost;
    };
    consider(standing(v),-1,0);
    Vector line=q.point-v.origin;line.z=0;line=line.Normalize();
    Vector side(-line.y,line.x,0);
    if((q.point-v.origin).Length2D()<890 && line.Length2D()>.9f){
        for(Vector dir:{side,-side,-line,line,(line+side).Normalize(),(line-side).Normalize()}){
            float reach=footing(b,dir,160);
            for(float d:{56.f,110.f,160.f})if(reach>=d)consider(standing(v)+dir*d,-1,d);
        }
        if(best>300 && disguised){
            for(float step:{205.f,275.f,350.f}){
                Vector origin=standing(v),foot,n;
                if(terrain(b,origin+line*step,foot,n) && std::fabs(foot.z-origin.z)<24 && firingWalk(b,origin,foot))
                    consider(foot,-1,step);
            }
        }
    }
    if(best<65)return true;
    if(!indexOK(b->current_wp) || !VulpineGraphReady())return best<1e8f;
    // Inspect a bounded set around the target. An offset from the path
    // often opens a line past a corner or under a roof.
    struct Option {float rank;int id,walk;};
    Option options[24];int count=0;
    for(int i=0;i<num_waypoints;++i){
        if(!normal(i) || !vulpine::profiles::usable(i,m.team) || !VulpinePost(i,m.team))continue;
        Vector pos=wp(i),delta=pos-q.point;
        float d=delta.Length2D();
        if(d<180 || d>660 || std::fabs(delta.z)>230 || VulpineHazard(pos-Vector(0,0,35)))continue;
        int walk=WaypointDistanceFromTo(b->current_wp,i,m.team);
        if(walk<0 || walk>4200 || walk+28>=best)continue;
        float rank=walk+2.6f*std::fabs(d-318)+std::fabs(delta.z);
        if(count==24 && rank>=options[23].rank)continue;
        int k=std::min(count,23);
        while(k && options[k-1].rank>rank){options[k]=options[k-1];--k;}
        options[k]={rank,i,walk};if(count<24)++count;
    }
    for(int k=0;k<count;k++){
        const int i=options[k].id;
        const float walk=options[k].walk+30.f;
        if(walk>=best || !route(b->current_wp,i,m.team) || !floorAt(b,wp(i)))continue;
        consider(wp(i),i,walk);
        if(k>=9 || walk+44>=best)continue;
        Vector toward=q.point-wp(i);toward.z=0;toward=toward.Normalize();
        Vector flank(-toward.y,toward.x,0);
        for(Vector dir:{flank,-flank,toward,-toward}){
            Vector foot,n;
            if(!terrain(b,wp(i)+dir*55,foot,n) || std::fabs(foot.z-wp(i).z)>15 ||
               VulpineHazard(foot-Vector(0,0,35)) || !firingWalk(b,wp(i),foot))continue;
            consider(foot,i,walk+55);
        }
    }
    return best<1e8f;
}
inline bool planAmbush(bot_t* b,Move& m,Ambush& q){
    auto& v=b->pEdict->v;float t=b->f_think_time;
    if(v.playerclass!=TFC_CLASS_SPY || b->bot_has_flag || spyFinish(b) || b->nadePrimed ||
       botdontshoot || !bot_use_grenades || b->grenades[PrimaryGrenade]<1 ||
       botdontmove || v.waterlevel || v.movetype==MOVETYPE_FLY || !grounded(b) || b->f_blinded_time>t ||
       b->f_feigningTime>t || q.scan>t ||
       BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0)return false;
    q.scan=t+.24f;
    struct Choice {edict_t* gun;Vector at;float cost;};
    auto* follow=repeatGun(b);
    const auto* priority=capGun(b,bluePad());
    Choice targets[4];int count=0;
    edict_t* e=nullptr;
    while((e=FIND_ENTITY_BY_CLASSNAME(e,"building_sentrygun"))&&!FNullEnt(e)){
        if(!hostileGun(b,e) || pendingThrow(b,e))continue;
        Vector point;bool seen=gunSpot(b,e,point);
        if(seen)reportGun(b,e,point);
        const auto* intel=gunReport(b,e);
        if(!seen && !intel)continue;
        if(!seen)point=intel->point;
        float d=(point-v.origin).Length();
        if(d>4200 || !cleanLaunch(b,point,176))continue;
        float cost=d-(e==follow?8500.f:0.f)+(seen?0:165)-(intel?intel->contacts*78.f:0.f)-(priority && priority==intel?1800.f:0.f);
        if(count==4 && targets[3].cost<=cost)continue;
        int k=std::min(count,3);
        while(k && targets[k-1].cost>cost){targets[k]=targets[k-1];--k;}
        targets[k]={e,point,cost};if(count<4)++count;
    }
    for(int i=0;i<count;++i){
        auto& target=targets[i];
        Ambush next{};
        next.target=target.gun;next.serial=target.gun->serialnumber;next.point=target.at;
        bool retry=q.target==next.target && q.serial==next.serial && q.tried>0 && t-q.tried<9;
        if(!ambushLane(b,m,next,q.post,retry))continue;
        next.scan=q.scan;next.tried=t;next.progress=t;
        q=next;b->lastEnemySentryGun=q.target;
        const int walk=q.via<0?0:WaypointDistanceFromTo(b->current_wp,q.via,m.team);
        m.mode=SpyApproach;m.limit=t+std::clamp(walk/185.f+4.f,7.f,24.f);
        return true;
    }
    return false;
}
