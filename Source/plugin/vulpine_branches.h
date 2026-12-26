// SPDX-License-Identifier: GPL-2.0-or-later
// Included in namespace vulpine::ai.
// Enemy kills give a team evidence about a route, not an enemy's location.
// Record the victim's ground lane only. Keep this across lives, but never
// transfer it to another objective, team or waypoint graph.
struct LaneLoss {
    unsigned graph=0;
    int stage=-1,objective=-1;
    Vector point{0,0,0};
    float when=-1.f;
    const edict_t* victim=nullptr;
    int serial=0;
    bool sentry=false;
};
inline LaneLoss laneLosses[2][16]{};
inline int lossGoal(int team){
    const auto& map=vulpine::profiles::map;
    return usesDamLayout()?stageIndex():map.goal[map.staged && map.attacker>=0 && map.attacker<=1?map.attacker:team];
}
inline void rememberLane(const bot_t* b,const edict_t* killer,const char* weapon){
    const int team=b->current_team;
    if(team<0 || team>1 || !b->pEdict || !killer || killer==b->pEdict || killer->free ||
       !weapon || !*weapon || !indexOK(b->current_wp) || b->bot_has_flag ||
       b->f_think_time-b->last_spawn_time<3.f)return;
    const bool gun=std::strstr(weapon,"sentry") || std::strstr(weapon,"Sentry");
    if(!((killer->v.flags&(FL_CLIENT|FL_FAKECLIENT)) && killer->v.team==2-team) &&
       !(gun && hostileGun(b,killer)))return;
    if(team_allies[team]&(1<<(1-team)))return;
    const auto& v=b->pEdict->v;
    if(v.waterlevel>=2 || std::fabs(v.velocity.z)>350.f || (v.origin-waypoints[b->current_wp].origin).Length()>390.f)return;
    const float t=b->f_think_time;
    auto& recent=laneLosses[team];
    for(const auto& e:recent)
        if(e.victim==b->pEdict && e.serial==b->pEdict->serialnumber && e.graph==vulpineGraphRevision &&
           e.when<=t && t-e.when<1.f)return;
    for(int i=15;i>0;--i)recent[i]=recent[i-1];
    recent[0]={vulpineGraphRevision,VulpineRelayStage(),lossGoal(team),v.origin,t,b->pEdict,b->pEdict->serialnumber,gun};
}
struct ApproachHistory {
    Vector point[8]{};
    float weight[8]{};
    int n=0;
    ApproachHistory(const bot_t* b,int dest){
        const int team=b->current_team;
        if(team<0 || team>1 || !indexOK(dest))return;
        const int goal=lossGoal(team),stage=VulpineRelayStage();
        for(const auto& e:laneLosses[team]){
            const float age=b->f_think_time-e.when;
            if(!e.victim || e.graph!=vulpineGraphRevision || e.stage!=stage || e.objective!=goal ||
               age<0 || age>=85 || (waypoints[dest].origin-e.point).Length()<170 ||
               (b->pEdict->v.origin-e.point).Length()>2100)continue;
            const bool own=e.victim==b->pEdict && e.serial==b->pEdict->serialnumber;
            point[n]=e.point;
            weight[n++]=(1.f-age/85.f)*(own?620.f:270.f)*(e.sentry?1.65f:1.f);
            if(n==8)break;
        }
    }
    // Compare directed paths with the same end point. Score a death only
    // once, even at a densely marked turn. The next fork gets a new vote.
    float cost(int src,int via,int dest,int team)const{
        if(!n)return 0;
        float high[8]{},run=0;
        int at=src,target=via;
        for(int i=0;i<24 && at!=dest && run<1600;++i){
            if(at==via)target=dest;
            int next=WaypointRouteFromTo(at,target,team);
            if(!indexOK(next) || next==at)break;
            const Vector start=waypoints[at].origin,leg=waypoints[next].origin-start;
            const float square=std::max(1.f,DotProduct(leg,leg)),len=leg.Length();
            for(int j=0;j<n;++j){
                const auto rel=point[j]-start;
                float f=std::clamp(DotProduct(rel,leg)/square,0.f,1.f);
                if(run+len*f<64)continue;
                auto diff=rel-leg*f;
                diff.z*=2.1f;
                if(DotProduct(diff,diff)<190.f*190.f)
                    high[j]=std::max(high[j],weight[j]*(1.f-diff.Length()/190.f));
            }
            run+=len;at=next;
        }
        float sum=0;
        for(int j=0;j<n;++j)sum+=high[j];
        return std::min(1800.f,sum);
    }
};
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
    const ApproachHistory recent(b,z);
    const float directRisk=recent.cost(s,z,z,t);
    int via=-1;float best=1e8f,sideRisk=0;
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
        const float risk=recent.cost(s,i,z,t);
        if(score+risk>=best)continue;
        via=i;best=score+risk;sideRisk=risk;
    }
    if(via<0)return false;
    memo={b->pEdict,vulpine::profiles::map.serial,z,t,b->last_spawn_time,b->f_think_time};
    // Keep some pressure on both approaches. Never override an urgent
    // job or add a branch outside the existing detour budget.
    const float advantage=directRisk-sideRisk;
    if(advantage< -220.f)return false;
    const int choose=advantage>440.f?92:advantage>180.f?74:advantage< -80.f?18:47;
    if(random_long(0,99)>=choose)return false;
    b->branch_waypoint=via;
    return true;
}
