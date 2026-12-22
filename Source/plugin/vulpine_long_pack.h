// Modified for Vulpine on 2026-12-19.
// SPDX-License-Identifier: GPL-2.0-or-later
// Included in namespace vulpine::ai.
// A timed defensive pack is a supplement to a pipe trap. Use either
// an observed dropped flag or the live A/D objective, never a CTF spawn.
inline int longGoal(){
    if(usesDamLayout()){
        int stage=stageIndex();
        return stage>=0?stage+3:-1;
    }
    if(!vulpine::profiles::available() || (vulpine::profiles::map.kind!=vulpine::profiles::Assault && vulpine::profiles::map.kind!=vulpine::profiles::Shared) ||
       vulpine::profiles::map.attacker<0 || vulpine::profiles::map.attacker>1)return -1;
    return vulpine::profiles::map.defend(1-vulpine::profiles::map.attacker);
}
inline bool packDrop(const Pack& q) {
    if(q.goal<0 || q.goal!=longGoal())return false;
    if(!q.flag)return true;
    auto* f=q.flag;
    if(f->free || (f->v.flags&FL_KILLME) || f->serialnumber!=q.serial || f->v.owner ||
       (f->v.effects&EF_NODRAW) || (f->v.origin-q.drop).Length()>32)return false;
    if(usesDamLayout())return stageFlag(f);
    const auto& flag=vulpine::profiles::carried[vulpine::profiles::map.attacker];
    return flag.e==f && flag.dropped();
}
inline bool longTarget(bot_t* b,Pack& q){
    q.goal=longGoal();
    if(!indexOK(q.goal) || (usesDamLayout()?b->current_team!=1:b->current_team!=1-vulpine::profiles::map.attacker))return false;
    float t=b->f_think_time;
    auto& r=traps[b-bots];
    bool tending=r.player==b->pEdict && r.spawn==b->last_spawn_time && r.refreshed<=t &&
        t-r.refreshed<1.3f && !r.intercept && (r.pad || r.drop);
    // Do not let one stray pipe or a reload veto a pack forever.
    // Keep a solo guard on the flag for the first full volley.
    // Let a close cap volley finish, then get behind cover. A pad is
    // not a new flag sighting. Never interrupt this retreat to plant.
    if(tending){
        const auto& post=usesDamLayout()?places[b-bots]:watch[b-bots].place;
        // A ready guard stays hidden with a live trap. A teammate can
        // still plant, as can this guard before the set is complete.
        if(post.retreat && post.count>0 && CountPipebombs(b)>0)return false;
        if(r.sideBank && r.pad && !usesDamLayout() && !vulpine::profiles::carried[vulpine::profiles::map.attacker].dropped())return false;
    }
    const bool midShot=tending && (r.shotAt>=0 || pendingMask(r));
    if(midShot)return false;
    int mask=0;
    int placed=tending && !r.full?pipeLayout(b,r.base,r.axis,pipeLimit,mask,r.pad,r.sideBank):0;
    // A guard can keep three settled pipes live while planting.
    // Requiring all eight slots to fill made the trap and the pack
    // mutually exclusive when individual pipes bounced out of position.
    const bool covered=tending && (r.full || placed>=3);
    if(usesDamLayout()){
        for(auto& mate:bots){
            if(!mate.is_used || mate.current_team!=1 || !mate.pEdict || mate.pEdict->v.health<=0)continue;
            int k=BufferedJobIndex(&mate,JOB_DEFEND_FLAG);
            if(k<0 || !valid(&mate,mate.job[k]))continue;
            q.flag=mate.job[k].object;q.drop=mate.job[k].origin;
            if(&mate==b)break;
        }
        if(!q.flag && lastDrop.time>=0 && t>=lastDrop.time && t-lastDrop.time<8 &&
           lastDrop.flag && !lastDrop.flag->free && lastDrop.flag->serialnumber==lastDrop.serial &&
           stageFlag(lastDrop.flag) && !lastDrop.flag->v.owner &&
           !(lastDrop.flag->v.effects&EF_NODRAW) && (lastDrop.drop-lastDrop.flag->v.origin).Length()<=32){
            q.flag=lastDrop.flag;q.drop=lastDrop.drop;
        }
    }else{
        const auto& item=vulpine::profiles::carried[vulpine::profiles::map.attacker];
        const int home=vulpine::profiles::map.home[vulpine::profiles::map.attacker];
        if(indexOK(home) && item.dropped() && item.spotted>=0 && t>=item.spotted &&
           (t-item.spotted<=10 || (tending && r.flag==item.e)) && (item.pos-wp(home)).Length()>100){
            q.flag=item.e;q.drop=item.pos;
        }
    }
    if(!q.flag && tending && r.drop && r.flag){q.flag=r.flag;q.drop=r.flag->v.origin;}
    if(q.flag){
        q.serial=q.flag->serialnumber;
        // Give a solo guard the first volley. Another defender can plant
        // while that guard keeps watch. No duplicate guard is required.
        bool mine=usesDamLayout()?BufferedJobIndex(b,JOB_DEFEND_FLAG)>=0:
            (watch[b-bots].live && watch[b-bots].flag==q.flag && samePost(b,watch[b-bots]));
        if((mine || (tending && r.flag==q.flag)) && !pipeEmpty(b) &&
           !(covered && r.flag==q.flag))return false;
        if(!usesDamLayout() && !mine && !tending && !pipeEmpty(b)){
            bool covered=false;
            for(int i=0;i<32;++i)if(bots+i!=b && bots[i].is_used && watch[i].live &&
               watch[i].flag==q.flag && samePost(&bots[i],watch[i]))covered=true;
            if(!covered)return false;
        }
    }else{
        if((b->mission!=ROLE_DEFENDER && !tending && !usesDamLayout() && !VulpineAutomatic()) ||
           (tending && !covered && !pipeEmpty(b) &&
            (r.drop || (wp(q.goal)-b->pEdict->v.origin).Length2D()>365)))return false;
        q.drop=wp(q.goal);
    }
    return packDrop(q);
}
// Compare positions against the same walkable points on both sides of
// the flag. A corner with a clear line to the flag alone is a poor trap.
struct PackLanes {
    Vector samples[2][6]{};
    int count[2]{};
    Vector axis{1,0,0};
    void survey(const bot_t* b,const Pack& q){
        Vector along=wp(q.goal)-q.drop;along.z=0;
        if(along.Length2D()<125)
            along=usesDamLayout()?frontOfCap(stageIndex()):inboundLane(q.goal);
        along.z=0;
        if(along.Length2D()<.1f)along=Vector(1,0,0);
        axis=along=along.Normalize();
        Vector across(-along.y,along.x,0);
        for(int side=0;side<2;side++)for(float width:{96.f,212.f}){
            for(float offset:{0.f,-.68f,.68f}){
                Vector xy=q.drop+across*(side?width:-width)+along*(offset*width);
                TraceResult floor{};
                UTIL_TraceLine(xy+Vector(0,0,65),xy-Vector(0,0,112),ignore_monsters,b->pEdict,&floor);
                if(floor.fStartSolid || floor.fAllSolid || floor.flFraction>=1 ||
                   floor.vecPlaneNormal.z<.71f || VulpineHazard(floor.vecEndPos))continue;
                Vector chest=floor.vecEndPos+Vector(0,0,32);
                if(POINT_CONTENTS(chest)==CONTENTS_EMPTY)samples[side][count[side]++]=chest;
            }
        }
    }
    // A pack directly against a pillar may see all the sampled traffic
    // on one side. Measure the space around the charge itself as well.
    int crowding(Vector stand)const{
        const auto source=stand-Vector(0,0,25);
        int score=0;
        for(int i=0;i<8;++i){
            const float a=i*.78539816f;
            const Vector end=source+Vector(std::cos(a)*112,std::sin(a)*112,15);
            TraceResult tr{};
            UTIL_TraceLine(source,end,ignore_monsters,nullptr,&tr);
            if(tr.fAllSolid || tr.fStartSolid)return 99;
            if(tr.flFraction<1)score+=tr.flFraction<.44f?3:tr.flFraction<.76f?2:1;
        }
        return score;
    }
    int blocked(Vector stand)const{
        const Vector charge=stand-Vector(0,0,27);
        int lost[2]={};
        for(int k=0;k<2;k++)for(int j=0;j<count[k];j++)
            if(!clear(charge,samples[k][j]))++lost[k];
        // Break ties in favour of sightlines extending in both directions.
        return 2*(lost[0]+lost[1])+std::max(lost[0],lost[1]);
    }
};
inline bool planDrop(bot_t* b,Pack& q){
    if(!longTarget(b,q))return false;
    const auto& v=b->pEdict->v;
    if((v.origin-q.drop).Length()>(q.flag?1250:1140) || livePack(q.drop,485))return false;
    // A one-way landing can strand the planter on a small island.
    // Reject it before running the placement search, even if a wall
    // would block a trace from the floor.
    bool hasExit=false;
    for(int i=0;i<num_waypoints && !hasExit;++i){
        if(!normal(i) || (wp(i)-q.drop).Length()<packSetback-140 ||
           !WaypointAvailable(i,b->current_team))continue;
        hasExit=WaypointDistanceFromTo(b->current_wp,i,b->current_team)>=0;
    }
    if(!hasExit){q.next=b->f_think_time+1.f;return false;}
    PackLanes lanes;
    lanes.survey(b,q);
    // Evaluate each physical spot once, even with a dense generated graph.
    // Try the approach, both flanks, and wider options outside a recess.
    struct Site {Vector pos{0,0,0};float penalty=-1;};
    Site ring[36]{};
    const float ideal=q.flag?62.f:78.f;
    auto measure=[&](Site& site,Vector xy){
        Vector n;
        site.penalty=1e8f;
        if(!terrain(b,xy,site.pos,n) || n.z<.96f ||
           std::fabs(site.pos.z-q.drop.z-(q.flag?24.f:0.f))>37 ||
           !clear(site.pos-Vector(0,0,19),q.drop+Vector(0,0,8)))return;
        const int walls=lanes.crowding(site.pos);
        if(walls>=99)return;
        site.penalty=lanes.blocked(site.pos)*92.f+walls*36.f+
            std::fabs((site.pos-q.drop).Length2D()-ideal)*1.45f;
    };
    // A dropped flag can be halfway between nodes. Walk from a nearby
    // routed node to a dry spot off the flag, preserving the capture lane.
    float best=1e8f;
    for(int i=0;i<num_waypoints;++i){
        if(!vulpine::profiles::usable(i,b->current_team) || (waypoints[i].flags&(W_FL_LADDER|W_FL_LIFT|W_FL_PATHCHECK|
           W_FL_CROUCH|W_FL_JUMP|W_FL_TFC_JUMP|W_FL_TFC_FLAG)))continue;
        Vector rel=wp(i)-q.drop;float d=rel.Length2D();
        if(d>320 || std::fabs(rel.z)>125)continue;
        int walk=WaypointDistanceFromTo(b->current_wp,i,b->current_team);
        if(walk<0 || walk>1700 || !route(b->current_wp,i,b->current_team))continue;
        Vector step,n;
        if(!terrain(b,wp(i),step,n) || std::fabs(step.z-wp(i).z)>26)continue;
        Site local;
        for(int k=-1;k<36;++k){
            if(k<0 && (d<35 || d>106))continue;
            auto& site=k<0?local:ring[k];
            if(site.penalty<0){
                Vector xy=step;
                if(k>=0){
                    const float theta=k*.523598776f;
                    const auto dir=lanes.axis*std::cos(theta)+
                        Vector(-lanes.axis.y,lanes.axis.x,0)*std::sin(theta);
                    xy=q.drop+dir*(k<12?ideal:k<24?101.f:41.f);
                }
                measure(site,xy);
            }
            if(site.penalty>=best)continue;
            const auto spot=site.pos;
            float cost=site.penalty+walk*.13f+(spot-step).Length2D()*.8f;
            if(cost>=best || !firingWalk(b,step,spot) || !firingWalk(b,spot,step))continue;
            int cover=refuge(i,spot-Vector(0,0,25),b->current_team,nullptr,nullptr,-1,true);
            if(cover<0)continue;
            best=cost;q.node=i;q.cover=cover;q.point=spot;
        }
    }
    return q.node>=0;
}
inline edict_t* plantedPack(const bot_t* b,const Pack& q){
    edict_t* e=nullptr;
    while((e=FIND_ENTITY_BY_CLASSNAME(e,"detpack")) && !FNullEnt(e)){
        if(e->free || (e->v.flags&FL_KILLME) || (e->v.owner && e->v.owner!=b->pEdict))continue;
        if((e->v.origin-q.point).Length()<=90)return e;
    }
    return nullptr;
}
