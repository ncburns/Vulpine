// Modified for Vulpine on 2026-12-19.
// SPDX-License-Identifier: GPL-2.0-or-later
// Only a confirmed gun enters the history.
// Keep a builder's experience across deaths, not across map or stage changes.
struct BuildHistory {
    const edict_t *owner=nullptr;
    int serial=0,goal=-1,latest=-1,prior=-1;
    unsigned graph=0;
    float built=0;
    bool lost=false;
    bool gate=false;
    const edict_t* gun=nullptr;
    int gunSerial=0;
    bool turned=false;
    float reversedSince=0;
    bool bearingChecked=false;
};
inline BuildHistory recentBuilds[32]{};
inline int redGoal(const bot_t* b){
    if(!b->pEdict || b->pEdict->v.playerclass!=TFC_CLASS_ENGINEER)return -1;
    if(usesDamLayout())return b->current_team==1?active(W_FL_TFC_FLAG_GOAL):-1;
    if(!vulpine::profiles::active(b))return -1;
    int goal=vulpine::profiles::map.defend(b->current_team);
    if(b->current_team!=1 && !(vulpine::profiles::map.attacker==1 && vulpine::profiles::map.staged && indexOK(goal)))return -1;
    return indexOK(goal)?goal:num_waypoints;
}
inline const BuildHistory* completedSites(const bot_t* b){
    const auto& h=recentBuilds[b-bots];
    if(!h.owner || h.owner!=b->pEdict || h.serial!=b->pEdict->serialnumber ||
       h.graph!=vulpineGraphRevision || h.built>b->f_think_time || h.goal!=redGoal(b))return nullptr;
    return &h;
}
// Opening posts belong to the active objective. A new script bit for a
// shortcut must not let a bot repeat a lost opening defence.
struct StagePost {
    int id=-1;
    Vector base{0,0,0},target{0,0,0};
    bool spent=false;
    Vector line()const {
        auto d=target-base;d.z=0;return d.Normalize();
    }
    Vector placement(int attempt)const {
        if(attempt<=0)return base;
        const auto d=line();
        // Retry on alternate sides, then widen the search. A generated
        // post has room for a full player width. Keep the smaller offsets
        // in authored window recesses.
        const bool wide=attempt>=3;
        const float offset=VulpineAutomatic()?(wide?72.f:48.f):(wide?21.f:12.f);
        return base+Vector(-d.y,d.x,0)*(attempt==1 || attempt==3 ? offset : -offset);
    }
};
struct StageDefence {
    unsigned graph=0;
    int cap=-1,home=-1,team=-1,count=0;
    StagePost slots[8]{};
    bool authored=false;
    float retry=0;
};
inline StageDefence opening{};
inline bool stagedDefender(const bot_t* b){
    if(!b->pEdict || b->pEdict->v.playerclass!=TFC_CLASS_ENGINEER || !vulpine::profiles::active(b))return false;
    const auto& p=vulpine::profiles::map;
    // A new flag stand on a continuous map is not a new spawn gate.
    return p.staged && !vulpine::profiles::onward() && (p.kind==vulpine::profiles::Assault || p.kind==vulpine::profiles::Shared) &&
        p.attacker==1-b->current_team && indexOK(p.home[p.attacker]) && indexOK(p.goal[p.attacker]);
}
inline bool currentDefence(const bot_t* b){
    return stagedDefender(b) && opening.graph==vulpineGraphRevision && b->current_team==opening.team &&
        opening.cap==vulpine::profiles::map.defend(b->current_team) && opening.home==vulpine::profiles::map.home[vulpine::profiles::map.attacker];
}
inline StagePost* stagePost(const bot_t* b,int id){
    if(!indexOK(id) || !currentDefence(b))return nullptr;
    for(int i=0;i<opening.count;i++)if(opening.slots[i].id==id)return &opening.slots[i];
    return nullptr;
}
inline int stagedGateSite(const bot_t* b);
inline bool window(int i);
inline void rememberBuild(const bot_t* b,int id){
    int goal=redGoal(b);
    auto* room=stagePost(b,id);
    if(goal<0 || !indexOK(id) || (!room && !(waypoints[id].flags&W_FL_TFC_SENTRY)))return;
    if(room)room->spent=true;
    auto* prev=completedSites(b);
    int last=prev?(prev->latest==id?prev->prior:prev->latest):-1;
    auto& h=recentBuilds[b-bots];
    h={b->pEdict,b->pEdict->serialnumber,goal,id,last,vulpineGraphRevision,b->f_think_time};
    h.gate=room || (red(b) && window(id));
    h.gun=b->sentry_edict;
    h.gunSerial=h.gun?h.gun->serialnumber:0;
}
// Removal of this particular confirmed gun is the release event.
inline void noteLoss(const bot_t* b){
    auto* h=completedSites(b);
    if(h && b->has_sentry && b->sentry_edict && h->latest==b->sentryWaypoint)
        recentBuilds[b-bots].lost=true;
}
inline int siteRank(const BuildHistory* h,int id){
    if(!h || !indexOK(h->latest) || !indexOK(id))return 0;
    if(id==h->latest)return 2;
    Vector diff=waypoints[h->latest].origin-waypoints[id].origin;
    return (std::fabs(diff.z)<76 && diff.Length2D()<155)?1:0;
}
inline float rebuildCost(const BuildHistory* h,int site){
    if(!h)return 0;
    // Favor changing angles after a loss. The usual exposure, occupancy,
    // facing and reachability checks still rank the alternatives.
    return h->latest==site?146.f:h->prior==site?22.f:0.f;
}
