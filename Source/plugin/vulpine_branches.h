// SPDX-License-Identifier: GPL-2.0-or-later
// Included in namespace vulpine::ai.
struct BranchChoice {
    const edict_t* owner=nullptr;
    unsigned key=0;
    int dest=-1,team=-1;
    float life=0,when=0;
};
inline BranchChoice branches[32]{};
// Stock traffic can go down either safe side of a junction, including
// when paths are directed. Test both legs, with the current script mask.
inline bool openLeg(int at,int to,int team,int avoid){
    for(int n=0;n<96 && at!=to;n++){
        int next=WaypointRouteFromTo(at,to,team);
        if(!vulpine::profiles::usable(next,team) || next==avoid || next==at)return false;
        if(((waypoints[at].flags|waypoints[next].flags)&
            (W_FL_PATHCHECK|W_FL_TFC_DETPACK_CLEAR|W_FL_TFC_DETPACK_SEAL)) &&
           !clear(waypoints[at].origin,waypoints[next].origin))return false;
        at=next;
    }
    return at==to;
}
inline bool freeBranch(bot_t* b){
    int t=b->current_team,s=b->current_wp,z=b->goto_wp;
    if(!vulpine::profiles::active(b) || !vulpine::profiles::usable(s,t) || !vulpine::profiles::usable(z,t) || s==z ||
       b->branch_waypoint>=0 || b->bot_has_flag || b->nadePrimed || b->enemy.ptr ||
       requested(b) || spyFinish(b) || urgentRepair(b) || upgrading(b) ||
       BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0 || BufferedJobIndex(b,JOB_GET_UNSTUCK)>=0)return false;
    auto& memo=branches[b-bots];
    if(memo.owner==b->pEdict && memo.key==vulpine::profiles::map.serial && memo.dest==z && memo.team==t &&
       memo.life==b->last_spawn_time && b->f_think_time>=memo.when && b->f_think_time<memo.when+16)return false;
    int normalStep=WaypointRouteFromTo(s,z,t);
    int direct=WaypointDistanceFromTo(s,z,t);
    if(!indexOK(normalStep) || direct<550 || direct>16000)return false;
    int exits=0;
    for(auto* p=paths[s];p;p=p->next)
        for(auto i:p->index)if(vulpine::profiles::usable(i,t) && i!=s)++exits;
    if(exits<2)return false;
    int via=-1;float best=1e8f;
    int allowance=std::min(direct/3,engineer(b)?480:900);
    for(int i=0;i<num_waypoints;i++){
        if(i==s || i==z || !normal(i) || !vulpine::profiles::usable(i,t))continue;
        int leg=WaypointDistanceFromTo(s,i,t),left=WaypointDistanceFromTo(i,z,t);
        if(leg<95 || leg>1700 || left<90 || left>direct-40 || leg+left>direct+allowance)continue;
        int next=WaypointRouteFromTo(s,i,t);
        if(next==normalStep || !vulpine::profiles::usable(next,t))continue;
        const Vector outgoing=waypoints[next].origin-waypoints[s].origin;
        const Vector travel=b->pEdict->v.velocity;
        if(travel.Length2D()>135 && outgoing.x*travel.x+outgoing.y*travel.y <
           -.18f*outgoing.Length2D()*travel.Length2D())continue;
        float score=leg+left+random_long(0,540);
        if(score>=best || !openLeg(s,i,t,z) || !openLeg(i,z,t,s))continue;
        // Reject U-turns and repeated segments on the two legs.
        bool seen[MAX_WAYPOINTS]{};bool loop=false;
        for(int j=s;j!=i;j=WaypointRouteFromTo(j,i,t))seen[j]=true;
        for(int j=i;j!=z;j=WaypointRouteFromTo(j,z,t))if(seen[j]){loop=true;break;}
        if(loop)continue;
        via=i;best=score;
    }
    if(via<0)return false;
    memo={b->pEdict,vulpine::profiles::map.serial,z,t,b->last_spawn_time,b->f_think_time};
    if(random_long(0,99)>=47)return false;
    b->branch_waypoint=via;
    return true;
}
