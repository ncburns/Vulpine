// SPDX-License-Identifier: GPL-2.0-or-later
// One shared match clock. No bot join, death or navigation reload
// changes a deadline. An opening grants pressure, never route access.
struct PushClock {
    unsigned level=0,graph=0;
    int stage=-1;
    float at=-1,start=0;
    bool open=false;
};
inline PushClock pressureClock{};
// Authored graphs sometimes provide the only evidence of leg order.
// Accept three Blue goals with disjoint script bits, never guess from IDs.
inline int scriptedLeg(int goal){
    if(!indexOK(goal))return -1;
    unsigned tags=0,first=0,active=0;
    int count=0;
    for(int i=0;i<num_waypoints;i++){
        const auto& w=waypoints[i];
        if(!vulpine::profiles::plain(i) || !(w.flags&W_FL_TFC_FLAG_GOAL) ||
           ((w.flags&W_FL_TEAM_SPECIFIC) && (w.flags&W_FL_TEAM)))continue;
        const unsigned tag=unsigned(w.script_flags)&255u;
        if(!tag || (tags&tag))return -1;
        tags|=tag;first|=tag&-tag;++count;
        // Extra gate and route bits can select the same destination.
        // Each distinct destination contributes just one phase.
        if(i==goal)active=tag&-tag;
    }
    if(count!=3 || !active)return -1;
    int stage=0;
    for(unsigned bit=1;bit<active;bit<<=1)if(first&bit)++stage;
    return stage;
}
inline int pushStage(const bot_t* b){
    if(usesDamLayout())return stageIndex();
    if(!blueObjective(b))return -1;
    const auto& m=vulpine::profiles::map;
    const int goal=m.destination(0);
    if(!vulpine::profiles::usable(goal,0))return -1;
    if(intakeGraph() && goal>=3 && goal<=5)return goal-3;
    const int dust=padIndex(goal);
    if(dust>=0)return dust;
    int k=VulpineThreeCapPhase();
    if(k!=-1)return k>=0?k:-1;
    if(!m.staged || VulpineAutomatic())return -1;
    struct Leg {unsigned level=0,serial=0;int goal=-1,k=-1;};
    static Leg prev;
    if(prev.level!=gateTime::level || prev.serial!=m.serial || prev.goal!=goal)
        prev={gateTime::level,m.serial,goal,scriptedLeg(goal)};
    return prev.k;
}
inline bool tunnelOpen(int stage){
    if(stage<0 || stage>1)return false;
    int seen=0;
    edict_t* e=nullptr;
    while((e=FIND_ENTITY_BY_CLASSNAME(e,"func_wall_toggle")) && !FNullEnt(e)){
        // The panels that appear at the same time as the tunnel opens
        // have Start Off set. They are never the obstruction.
        if(e->free || !e->v.targetname || (e->v.spawnflags&1) ||
           std::strcmp(STRING(e->v.targetname),tracks[stage].door))continue;
        if(e->v.solid!=SOLID_NOT || !(e->v.effects&EF_NODRAW))return false;
        ++seen;
    }
    return seen>=(stage==0?2:1);
}
inline bool attackWindow(const bot_t* b,int stage){
    if(b->current_team!=0 || stage<0 || stage>2 || pushStage(b)!=stage)return false;
    const float now=b->f_think_time;
    auto& c=pressureClock;
    if(c.level!=gateTime::level || now+.25f<c.at)c={};
    const bool restart=stage==0 && c.stage==2;
    if(restart)c.start=now;
    const bool dam=usesDamLayout() || intakeGraph();
    const bool dust=std::strcmp(STRING(gpGlobals->mapname),"dustbowl")==0;
    const float elapsed=now-c.start;
    // Only known bypasses poll engine brushes. Other three-leg maps
    // use cumulative deadlines. No visibility or per-bot timer needed.
    constexpr float deadlines[]={420.f,900.f,1260.f};
    const bool sensor=stage<2 && (dam || dust);
    if(!sensor || c.stage!=stage || c.graph!=vulpineGraphRevision || now>=c.at+.125f){
        c.open=sensor?(dam?openGate(tracks[stage]):tunnelOpen(stage)):elapsed>=deadlines[stage];
        c.level=gateTime::level;c.graph=vulpineGraphRevision;
        c.stage=stage;c.at=now;
    }
    if(stage==2 && (dam || dust) && elapsed>=1560.f)return false;
    const auto& gate=gateTime::clock;
    return c.open && !(gate.opening>now && (gate.stage<0 || gate.stage==stage)) &&
           !assembling(b);
}
inline bool flagVolunteer(bot_t* b,int home){
    if(blueObjective(b))return recoveryOwner(b) && !unclaimedDrop(b);
    // Don't leave the flag unattended, but don't let the whole team
    // wait at an empty stand. A dropped flag uses the pickup job.
    if(!indexOK(home) || support(b))return false;
    float d=(b->pEdict->v.origin-wp(home)).Length();
    if(d>830)return false;
    for(auto& o:bots){
        if(&o==b || !o.is_used || !o.pEdict || o.current_team || o.pEdict->v.health<=0)continue;
        if(o.bot_has_flag)return false;
        if(support(&o) || BufferedJobIndex(&o,JOB_GET_FLAG)<0)continue;
        float other=(o.pEdict->v.origin-wp(home)).Length();
        if(other<d || (other==d && &o<b))return false;
    }
    return true;
}
inline bool pushPause(const bot_t* b,int task){
    switch(task){
    case JOB_PICKUP_FLAG:case JOB_CAPTURE_FLAG:case JOB_USE_TELEPORT:case JOB_PUSH_BUTTON:
    case JOB_DROWN_RECOVER:case JOB_GET_UNSTUCK:case JOB_AVOID_AREA_DAMAGE:
    case JOB_BIN_GRENADE:case JOB_CONCUSSION_JUMP:case JOB_ROCKET_JUMP:
    case JOB_ATTACK_BREAKABLE:case JOB_SEEK_WAYPOINT:case JOB_DISGUISE:
    case JOB_BUFF_ALLY:case JOB_ATTACK_TELEPORT:case JOB_INFECTED_ATTACK:
        return true;
    // Finishing a supply line can require going back to the entrance.
    // Let the build job navigate even before it issues its command.
    case JOB_BUILD_TELEPORT:case JOB_BUILD_DISPENSER:
        return fieldBuilder(b) || b->job[b->currentJob].phase>0;
    case JOB_BUILD_SENTRY:
        return b->job[b->currentJob].phase>0;
    case JOB_GET_AMMO:
        return b->ammoStatus==AMMO_LOW || (fieldBuilder(b) && needsSupplies(b));
    default:return false;
    }
}
// A shortest-path table may cross an inactive script point. In that
// case allow one reachable fork with a complete onward route. Memoize
// the result per source while the active set and destination are stable.
inline int pushFork(int src,int goal,int direct){
    struct Fork {unsigned level=0,graph=0,script=0;int goal=-1,via=-1;};
    static Fork table[MAX_WAYPOINTS];
    auto& f=table[src];
    const unsigned script=vulpine::profiles::map.script;
    if(f.level==gateTime::level && f.graph==vulpineGraphRevision &&
       f.script==script && f.goal==goal)return f.via;
    int via=-1,best=direct+std::max(1024,direct/2);
    for(int i=0;i<num_waypoints;++i){
        if(i==src || i==goal || !normal(i) || !vulpine::profiles::usable(i,0))continue;
        int a=WaypointDistanceFromTo(src,i,0),z=WaypointDistanceFromTo(i,goal,0);
        if(a<=0 || z<=0 || z>=direct || a+z>=best || !route(src,i,0) || !route(i,goal,0))continue;
        via=i;best=a+z;
    }
    f={gateTime::level,vulpineGraphRevision,script,goal,via};
    return via;
}
// Run after stock reevaluation and before executing a hold/roam job. Never
// run two navigators in one frame. Existing carrier, ride and jump decisions
// have already taken precedence in drive().
inline bool advanceBlue(bot_t* b){
    if(b->current_team || b->bot_has_flag || !b->pEdict || b->nadePrimed ||
       b->currentJob<0 || b->currentJob>=JOB_BUFFER_MAX || !indexOK(b->current_wp))return false;
    int stage=pushStage(b),task=b->jobType[b->currentJob];
    auto& v=b->pEdict->v;
    if(!attackWindow(b,stage) || v.health<28 || v.waterlevel>1 || v.movetype==MOVETYPE_FLY ||
       state[b-bots].mode!=Free || pushPause(b,task) || requested(b) || spyFinish(b) ||
       snipingGun(b) || BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0 ||
       (task==JOB_GET_FLAG && flagVolunteer(b,usesDamLayout()?stage:vulpine::profiles::map.home[0])))return false;
    const int cap=usesDamLayout()?stage+3:vulpine::profiles::map.destination(0),src=b->current_wp;
    if(!vulpine::profiles::usable(cap,0))return false;
    int left=WaypointDistanceFromTo(src,cap,0);
    if(left<0)return false;
    int fork=-1;
    if(!route(src,cap,0)){
        if(usesDamLayout())return false;
        fork=pushFork(src,cap,left);
        if(!indexOK(fork))return false;
    }
    bool sniper=v.playerclass==TFC_CLASS_SNIPER;
    bool eng=v.playerclass==TFC_CLASS_ENGINEER;
    float distance=(wp(cap)-v.origin).Length2D();
    if(eng && (postOwner(b) || urgentRepair(b) || upgrading(b)))return false;
    if((eng && left<1230) || (!sniper && left<285))return false;
    // Preserve forward construction, not an unstarted base-side job.
    if(eng && (task==JOB_BUILD_SENTRY || task==JOB_BUILD_TELEPORT || task==JOB_BUILD_DISPENSER)){
        const int goal=b->job[b->currentJob].waypoint;
        if(indexOK(goal)){
            int at=WaypointDistanceFromTo(goal,cap,0);
            if((at>=0 && at<left-65) || (wp(goal)-v.origin).Length()<192)return false;
        }
    }
    if(sniper){
        Vector check;
        if(b->enemy.ptr || (left<2048 && (distance<785 ||
           (distance<1550 && (clear(v.origin+v.view_ofs,wp(cap)) || gunLane(b,check)))))){
            auto& scope=scopes[b-bots];scope.who=b->pEdict;scope.graph=vulpineGraphRevision;scope.hold=b->f_think_time;
            b->f_move_speed=b->f_side_speed=0;
            b->f_bunnyHopTime=b->f_think_time+.3f;
            b->f_current_wp_deadline=b->f_think_time+BOT_WP_DEADLINE;
            if(!b->enemy.ptr && b->current_weapon.iId!=TF_WEAPON_SNIPERRIFLE &&
               b->f_periodicAlertFifth<=b->f_think_time)UTIL_SelectItem(b->pEdict,"tf_weapon_sniperrifle");
            return true;
        }
    }
    if(!usesDamLayout()){
        if(fork>=0){
            b->lastgoto_wp=cap;b->branch_waypoint=fork;
        }else if(b->goto_wp!=cap || !vulpine::profiles::usable(b->branch_waypoint,0))b->branch_waypoint=-1;
        b->goto_wp=cap;b->f_pause_time=0;
        return BotNavigateWaypoints(b,b->enemy.ptr!=nullptr);
    }
    // Spread the wave between entrances while both are ahead. Bypass and
    // service riders use drive() and do not compete with this instruction.
    static constexpr int lanes[][2]={{103,79},{259,300},{500,547}};
    int via=lanes[stage][int(b-bots)%2];
    int hop=WaypointDistanceFromTo(src,via,0),remain=WaypointDistanceFromTo(via,cap,0);
    if(hop<0 || remain<0 || remain+180>left || hop+remain>left+540 ||
       !route(src,via,0) || !route(via,cap,0))via=-1;
    b->f_pause_time=0;b->goto_wp=cap;b->lastgoto_wp=cap;b->branch_waypoint=via;
    return BotNavigateWaypoints(b,b->enemy.ptr!=nullptr);
}
