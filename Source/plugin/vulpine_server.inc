// SPDX-License-Identifier: GPL-2.0-or-later
// Vulpine 1.0.1, 2026-12-20. Included once by waypoint.cpp to share its private tables.
#include "vulpine_gate_clock.h"
extern void FoxEnsureDirectory(const char *subdir);
static_assert(MAX_WAYPOINTS == 1024 && W_FL_AIMING == vulpine::aim && W_FL_TFC_FLAG == vulpine::pickup &&
              W_FL_TFC_FLAG_GOAL == vulpine::goal && W_FL_TFC_SENTRY == vulpine::sentry &&
              W_FL_TFC_SENTRY_180 == vulpine::reverse && W_FL_TEAM_SPECIFIC == vulpine::teamOnly &&
              W_FL_LADDER == vulpine::ladder && W_FL_TFC_TELEPORTER_EXIT == vulpine::exitPad &&
              W_FL_TFC_TELEPORTER_ENTRANCE == vulpine::entrance && W_FL_TFC_PIPETRAP == vulpine::pipe &&
              W_FL_SNIPER == vulpine::sniper && W_FL_PATHCHECK == vulpine::check &&
              W_FL_TFC_PL_DEFEND == vulpine::defend);
static vulpine::Graph generated;
static int currentPhase = 0;
bool VulpineHasControls(){return !generated.switches.empty();}
// Look up live entities by their output wiring. Never toggle a switch
// directly. Travel to the ordinary button and let the game operate it.
edict_t *VulpineControl(int team,int start,int flag,Vector& target,int& approach){
    approach=-1;
    if(team<0 || team>1 || start<0 || start>=num_waypoints || flag<0 ||
       flag>=num_waypoints || !g_engfuncs.pfnFindEntityByString)return nullptr;
    edict_t *answer=nullptr;
    float best=1e9f;
    for(const auto& gate:generated.switches){
        if(gate.team!=team)continue;
        Vector centre((gate.lo.x+gate.hi.x)*.5f,(gate.lo.y+gate.hi.y)*.5f,(gate.lo.z+gate.hi.z)*.5f);
        if((waypoints[flag].origin-centre).Length()>1152)continue;
        edict_t *beam=nullptr;
        while(!FNullEnt(beam=FIND_ENTITY_BY_TARGETNAME(beam,gate.beam.c_str()))){
            if(beam->free || beam->v.solid==SOLID_NOT || beam->v.dmg<=0 ||
               !FClassnameIs(beam,"trigger_hurt"))continue;
            if(((beam->v.absmin+beam->v.absmax)*.5f-centre).Length()<12)break;
        }
        if(FNullEnt(beam))continue;
        const Vector at(gate.at.x,gate.at.y,gate.at.z);
        edict_t *button=nullptr;
        while(!FNullEnt(button=FIND_ENTITY_BY_STRING(button,"target",gate.output.c_str()))){
            if(button->free || (!FClassnameIs(button,"func_button") &&
               !FClassnameIs(button,"func_rot_button") &&
               !(FClassnameIs(button,"trigger_multiple") && button->v.solid==SOLID_TRIGGER)))continue;
            if(((button->v.absmin+button->v.absmax)*.5f-at).Length()<40)break;
        }
        if(FNullEnt(button))continue;
        for(int j=0;j<num_waypoints;j++){
            auto& node=waypoints[j];
            if(node.flags&(W_FL_DELETED|W_FL_AIMING|W_FL_LADDER|W_FL_LIFT) ||
               !WaypointAvailable(j,team))continue;
            const Vector p=node.origin-at;
            if(std::fabs(p.z)>90 || p.Length2D()>145)continue;
            int d=WaypointDistanceFromTo(start,j,team);
            if(d<0)continue;
            float rank=float(d)+4*p.Length();
            if(rank>=best)continue;
            // Avoid choosing a node on the opposite side of a wall.
            if(g_engfuncs.pfnTraceLine){
                TraceResult tr{};
                g_engfuncs.pfnTraceLine(waypoints[j].origin+Vector(0,0,16),at,1,nullptr,&tr);
                if(tr.flFraction<.99f && tr.pHit!=button)continue;
            }
            answer=button;approach=j;target=at;best=rank;
        }
    }
    return answer;
}
static bool flipped=false;
static bool flagStages=false;
static vulpine::Relay sequence;
static unsigned phaseBits[8]{},postMask=0;
static bool betweenFlags=false,roundComplete=false,observed=false;
static bool missingFlag=false;
struct VulpineFailure {
    int src = -1, dst = -1, team = -1, count = 0;
    float until = 0;
};
static VulpineFailure failures[64];
static std::vector<vulpine::Hazard> dryBanks;
static void VulpineClear() {
    dryBanks.clear();
    generated = {};
    sequence.clear();
    postMask=0;
    betweenFlags=roundComplete=observed=missingFlag=false;
    flipped=false;
    flagStages=false;
    currentPhase = 0;
    for (auto &entry : failures)
        entry = {};
}
bool VulpineAutomatic() {
    return !generated.nodes.empty() && num_waypoints == int(generated.nodes.size());
}
void VulpineDataFile(char *out, const char *map, const char *suffix) {
    if (VulpineAutomatic())
        snprintf(out, 64, "%.31s.v8-%08x%s", map, unsigned(generated.identity), suffix);
    else
        snprintf(out, 64, "%.55s%s", map, suffix);
}
int VulpineRelayStage(){
    // A timed gate has its own opening clock and spawn bank. Scoring
    // events can still identify its next flag during a room change.
    return sequence.empty() || (VulpineAutomatic() && !flagStages)?-1:currentPhase;
}
int VulpineAttacker() {
    if(!sequence.empty())return sequence[currentPhase].team ^ int(flipped);
    if (!VulpineAutomatic() || generated.objectives.empty() ||
        (!generated.staged && generated.objectives.size() != 1))
        return -1;
    return generated.objectives[currentPhase].team ^ int(flipped);
}
bool VulpineStaged() { return VulpineAutomatic() && generated.staged; }
bool VulpineFlagStages(){return !sequence.empty() || (VulpineStaged() && flagStages);}
bool VulpineRelayEndpoints(Vector& home,Vector& goal){
    if(sequence.empty())return false;
    const auto& s=sequence[currentPhase];
    home=Vector(s.stand.x,s.stand.y,s.stand.z);
    goal=Vector(s.pad.x,s.pad.y,s.pad.z);
    return true;
}
bool VulpineRelayMarker(int id,int team){
    if(sequence.empty() || VulpineAutomatic() || team!=VulpineAttacker())return false;
    Vector home,pad;
    VulpineRelayEndpoints(home,pad);
    const auto& w=waypoints[id];
    return ((w.flags&W_FL_TFC_FLAG) && (w.origin-home).Length()<124) ||
           ((w.flags&W_FL_TFC_FLAG_GOAL) && (w.origin-pad).Length()<124);
}
// A text-triggered waypoint script can lag or miss a capture. Infer its
// phase bits only when every stand and scoring zone agree one-to-one.
// Never infer door, shortcut, jump, or detpack access from the phase.
static void VulpineMatchPosts(){
    postMask=0;
    if(sequence.empty() || sequence.size()>8 || VulpineAutomatic())return;
    unsigned known=0;
    for(size_t k=0;k<sequence.size();++k){
        const auto& leg=sequence[k];
        const Vector home(leg.stand.x,leg.stand.y,leg.stand.z);
        const Vector cap(leg.pad.x,leg.pad.y,leg.pad.z);
        unsigned starts=0,ends=0;
        for(int i=0;i<num_waypoints;++i){
            const auto& w=waypoints[i];
            unsigned bit=static_cast<unsigned char>(w.script_flags);
            if(!bit || (bit&(bit-1)) || (w.flags&(W_FL_DELETED|W_FL_AIMING)))continue;
            if((w.flags&W_FL_TFC_FLAG) && (w.origin-home).Length()<124)starts|=bit;
            if((w.flags&W_FL_TFC_FLAG_GOAL) && (w.origin-cap).Length()<124)ends|=bit;
        }
        unsigned bit=starts&ends;
        if(!bit || (bit&(bit-1)) || (known&bit))return;
        phaseBits[k]=bit;
        known|=bit;
    }
    postMask=known;
}
static int VulpinePhasePost(int id,int team){
    if(!postMask || team<0 || team>1)return -1;
    const auto& w=waypoints[id];
    constexpr int roles=W_FL_TFC_PIPETRAP|W_FL_TFC_SENTRY|W_FL_TFC_PL_DEFEND|W_FL_SNIPER|
        W_FL_TFC_TELEPORTER_ENTRANCE|W_FL_TFC_TELEPORTER_EXIT;
    const unsigned bit=static_cast<unsigned char>(w.script_flags);
    if(!(w.flags&roles) || (w.flags&~(roles|W_FL_TFC_SENTRY_180|W_FL_TEAM|W_FL_TEAM_SPECIFIC|W_FL_CROUCH)) ||
       !(postMask&bit) || (bit&~postMask))return -1;
    return (bit&phaseBits[currentPhase])!=0;
}
// A route can pass through a previous post or cross the next pickup
// on the way to this pad. This exception applies only to intermediate
// nodes. Never grant a job, a shortcut, or a scripted obstacle here.
bool VulpinePastPost(int id,int team){
    if(vulpine::ai::intakeTurn(id,team))return true;
    if(!postMask || sequence.empty() || team<0 || team>1 ||
       id<0 || id>=num_waypoints)return false;
    const auto& w=waypoints[id];
    if((w.flags&W_FL_TEAM_SPECIFIC) && (w.flags&W_FL_TEAM)!=team)return false;
    constexpr int posts=W_FL_TFC_PIPETRAP|W_FL_TFC_SENTRY|W_FL_TFC_PL_DEFEND|W_FL_SNIPER|
        W_FL_TFC_TELEPORTER_ENTRANCE|W_FL_TFC_TELEPORTER_EXIT|W_FL_TFC_FLAG|W_FL_TFC_FLAG_GOAL;
    constexpr int passive=W_FL_TEAM|W_FL_TEAM_SPECIFIC|W_FL_CROUCH|W_FL_HEALTH|W_FL_ARMOR|W_FL_AMMO;
    if(w.flags&~(passive|posts|W_FL_TFC_SENTRY_180))return false;
    const auto bit=static_cast<unsigned char>(w.script_flags);
    if(!bit || (bit&~postMask))return false;
    unsigned reached=0;
    for(int i=0;i<=currentPhase;i++)reached|=phaseBits[i];
    if(!(bit&~reached))return true;
    if(currentPhase+1>=int(sequence.size()) || bit!=phaseBits[currentPhase+1] ||
       (w.flags&~passive)!=W_FL_TFC_FLAG)return false;
    const auto& cap=sequence[currentPhase].pad;
    const auto& pickup=sequence[currentPhase+1].stand;
    return (w.origin-Vector(cap.x,cap.y,cap.z)).Length()<=124 &&
           (w.origin-Vector(pickup.x,pickup.y,pickup.z)).Length()<=124;
}
int VulpineStandStage(const Vector& pos){
    int stage=-1;
    for(int i=0;i<int(sequence.size());++i){
        const auto& a=sequence[i].stand;
        if((pos-Vector(a.x,a.y,a.z)).Length()>128)continue;
        if(stage>=0)return -1;
        stage=i;
    }
    return stage;
}
int VulpineNamedStage(const char* name){
    if(!name || !*name)return -1;
    int group=-1;
    for(const auto& leg:sequence)if(leg.itemName==name || leg.otherName==name){
        if(group>=0 && leg.item!=group)return -1;
        group=leg.item;
    }
    return group<0?-1:VulpineFlagStage(group);
}
void VulpineFlagAbsent(){
    if(observed && !betweenFlags)missingFlag=true;
}
// On single-item maps, a confirmed hide and subsequent reissue at the
// enabled stand can replace an absent manager event. Walking across a cap,
// dying on it, or briefly losing sight of an opponent cannot trigger this.
int VulpineReissued(int stage,const Vector& place){
    if(sequence.empty() || !missingFlag || betweenFlags || sequence.front().item!=sequence.back().item)
        return stage;
    const int stand=VulpineStandStage(place);
    if(stand==currentPhase+1)return stand;
    if(stand==0 && currentPhase+1==int(sequence.size())){roundComplete=true;return 0;}
    return stage;
}
int VulpineFlagStage(int group){
    if(!sequence.empty()){
        // A reused flag is advanced by a scoring event, never by its carrier
        // simply crossing the old cap or being pushed back onto it.
        if(sequence.front().item==sequence.back().item)
            return group==sequence.front().item?(roundComplete?0:currentPhase):-1;
        for(int i=0;i<int(sequence.size());++i)
            if(sequence[i].item==group || (group>0 && sequence[i].alternate==group))return i;
        return -1;
    }
    if(VulpineFlagStages() && group>0)
        for(int i=0;i<int(generated.objectives.size());++i)
            if(generated.objectives[i].group==group)return i;
    return -1;
}
// -1 means the waypoint script must supply the order. -2 is a
// positively identified different layout, even if it has three markers.
int VulpineThreeCapPhase(){
    const int count=!sequence.empty()?int(sequence.size()):
        VulpineStaged()?int(generated.objectives.size()):0;
    if(!count)return -1;
    if(count!=3 || VulpineAttacker()!=0 || roundComplete)return -2;
    return currentPhase;
}
int VulpineInbound(int id){
    if(!VulpineAutomatic() || id<0 || id>=num_waypoints || id>=int(generated.nodes.size()))return 0;
    const auto& node=generated.nodes[id];
    if(!(node.flags&vulpine::sentry) || (node.side>=0 && (node.side^int(flipped))!=1) ||
       (node.phase>=0 && node.phase!=currentPhase))return 0;
    return node.inbound;
}
bool VulpinePost(int id,int team) {
    if(!VulpineAutomatic())return true;
    if(id<0 || id>=num_waypoints)return false;
    const auto& p=generated.nodes[id];
    if(team==1 && (p.flags&vulpine::sentry) && !p.inbound)return false;
    return (p.side<0 || (p.side^int(flipped))==team) && (p.phase<0 || p.phase==currentPhase);
}
int VulpineRefill(int post,int team) {
    if(!VulpineAutomatic() || !VulpinePost(post,team))return -1;
    return generated.nodes[post].refill;
}
bool VulpineSpawnRoom(const Vector& stand) {
    // Test the player hull, including when a room marker is only a
    // shallow layer on the floor. Do not project it to the next storey.
    for(const auto& r:generated.rooms.marked)
        if(stand.x>r.lo.x-16 && stand.x<r.hi.x+16 &&
           stand.y>r.lo.y-16 && stand.y<r.hi.y+16 &&
           stand.z>r.lo.z-16 && stand.z<r.hi.z+36)return true;
    // Older maps sometimes have only spawn points. A wall or another
    // floor must not exclude a valid hiding spot in the adjoining lane.
    for(const auto& pt:generated.rooms.unmarked){
        const Vector start(pt.x,pt.y,pt.z);
        const Vector d=stand-start;
        if(std::fabs(d.z)>68 || d.x*d.x+d.y*d.y>168.f*168.f)continue;
        TraceResult tr{};
        UTIL_TraceLine(stand,start,ignore_monsters,nullptr,&tr);
        if(!tr.fStartSolid && !tr.fAllSolid && tr.flFraction>=1.f)return true;
    }
    return false;
}
// Authored graphs retain the same BSP liquid metadata as generated graphs.
// Surface height is checked separately from XY so a bridge stays usable.
bool VulpineBasin(const Vector& feet,float radius,float depth,float& surface,bool water){
    bool found=false;
    for(const auto& a:(water?dryBanks:generated.acids)){
        if(feet.x<a.lo.x-radius || feet.x>a.hi.x+radius ||
           feet.y<a.lo.y-radius || feet.y>a.hi.y+radius ||
           feet.z>a.hi.z+depth || feet.z<a.lo.z-2)continue;
        if(!found || surface<a.hi.z)surface=a.hi.z;
        found=true;
    }
    return found;
}
bool VulpineHazard(const Vector& feet) {
    for(const auto& m:generated.acids)
        if(feet.x>=m.lo.x && feet.x<=m.hi.x && feet.y>=m.lo.y && feet.y<=m.hi.y &&
           feet.z>=m.lo.z-42 && feet.z<m.hi.z-1)return true;
    return false;
}
int VulpineCross(int from,int to) {
    if(VulpineAutomatic())for(auto x:generated.crossings)if(x.from==from && x.to==to)return x.leap?1:2;
    return 0;
}
static void VulpineTags() {
    std::fill_n(wp_type_exists, 4, 0);
    for (int i = 0; i < num_waypoints; i++) {
        int f = vulpine::tags(generated, currentPhase, i);
        if(flipped && (f & W_FL_TEAM_SPECIFIC))f^=1;
        waypoints[i].flags = f;
        for (int t = 0; t < 4; t++)
            if (!(f & W_FL_TEAM_SPECIFIC) || (f & W_FL_TEAM) == t)
                wp_type_exists[t] |= f;
    }
    ++vulpineGraphRevision;
}
static void VulpineSetStage(int stage,bool swap){
    const int total=sequence.empty()?int(generated.objectives.size()):int(sequence.size());
    if(stage<0 || stage>=total || (stage==currentPhase && flipped==swap))return;
    if(!VulpineAutomatic()){
        currentPhase=stage;flipped=swap;++vulpineGraphRevision;
        return;
    }
    if(flipped!=swap){
        flipped=swap;
        std::swap(shortest_path[0],shortest_path[1]);
        std::swap(from_to[0],from_to[1]);
    }
    // Only rebuild routes if a physical access rule actually changed.
    bool changed=false;
    for(const auto& list:generated.restricted)for(const auto& shield:list)
        changed|=((shield.swapped>>currentPhase)^(shield.swapped>>stage))&1u;
    currentPhase=stage;
    if(changed)for(int t=0;t<2;++t){
        const int side=t^int(flipped);
        vulpine::routes(generated,t,shortest_path[side],from_to[side],currentPhase);
    }
    VulpineTags();
    for(auto &entry:failures)entry={};
}
// A manager can think more than once. Match only the currently expected
// scoring output. Old item visibility and delayed outputs cannot rewind it.
void VulpineScored(const char* target){
    if(!target || !*target || sequence.empty())return;
    const auto& leg=sequence[currentPhase];
    if(leg.signal!=target && leg.otherSignal!=target)return;
    if(currentPhase+1==int(sequence.size())){roundComplete=true;return;}
    VulpineSetStage(currentPhase+1,flipped);
    betweenFlags=observed=true;missingFlag=false;
}
void VulpineFollowFlag(int stage,int carrierTeam){
    if(!VulpineFlagStages() || stage<0)return;
    const bool held=carrierTeam==0 || carrierTeam==1;
    if(!sequence.empty()){
        if(stage>=int(sequence.size()))return;
        const bool swap=held?carrierTeam!=sequence[stage].team:flipped;
        if(stage<currentPhase && !(stage==0 && (roundComplete ||
           (currentPhase+1==int(sequence.size()) && !betweenFlags && held &&
            (swap!=flipped || sequence.back().signal.empty())))))return;
        if(betweenFlags && stage!=currentPhase && !held)return;
        if(observed && !held && stage>currentPhase+1)return;
        VulpineSetStage(stage,swap);
        observed=true;betweenFlags=missingFlag=false;
        if(stage==0)roundComplete=false;
        return;
    }
    if(stage>=int(generated.objectives.size()))return;
    VulpineSetStage(stage,generated.switching && held ? carrierTeam!=generated.objectives[stage].team : flipped);
}
void VulpineSpawn(int team, const Vector &here) {
    if (!VulpineAutomatic() || team<0 || team>1 || (!generated.staged && !generated.switching))return;
    int side=team;
    // Some maps reuse the previous defenders' room for the attackers.
    // Resolve ambiguous spawn banks using the active barrier's group.
    int phase=-1;
    if(generated.switching){
        float dist[2]={148,148};
        auto measure=[&](int group){
            dist[0]=dist[1]=148;
            for(auto s:generated.starts)if((s.team==0 || s.team==1) && (group<0 || s.group==group))
                dist[s.team]=std::min(dist[s.team],(waypoints[s.index].origin-here).Length());
        };
        measure(-1);
        if(dist[0]<142 && dist[1]<142 && std::fabs(dist[0]-dist[1])<20 &&
           gateTime::clock.zone && generated.staged && !flagStages){
            const int group=gateTime::clock.stage+1;
            for(int j=0;j<int(generated.objectives.size());j++)
                if(generated.objectives[j].group==group){phase=j;break;}
            if(phase>=0)measure(group);
        }
        if(!flagStages && generated.staged && dist[0]<122 && dist[1]<122 &&
           std::fabs(dist[0]-dist[1])<20){
            // Both spawn banks can have the exact same coordinates.
            // Use the already established role until a real side swap.
            // A surviving defender cannot move the attackers backwards.
            side=team^int(flipped);
            phase=vulpine::spawnStage(generated,side,{here.x,here.y,here.z});
            if(phase==currentPhase+1 && !roundComplete)VulpineSetStage(phase,flipped);
            return;
        }
        side=dist[1]<dist[0]?1:0;
        if(dist[side]>=122 || dist[1-side]<dist[side]+20)return;
    }
    const bool swap=side!=team;
    // A normal death in the same spawn bank is not a round reset.
    if(flagStages){
        if(generated.switching && swap!=flipped && (sequence.empty() || roundComplete ||
           !observed || (!betweenFlags && currentPhase+1==int(sequence.size())))){
            VulpineSetStage(0,swap);observed=betweenFlags=roundComplete=missingFlag=false;
        }
        return;
    }
    if(phase<0)phase=generated.staged?vulpine::spawnStage(generated,side,{here.x,here.y,here.z}):0;
    if(!sequence.empty() && phase>=0 && phase<currentPhase &&
       !roundComplete && swap==flipped)return;
    VulpineSetStage(phase,swap);
    if(phase==0){roundComplete=betweenFlags=missingFlag=observed=false;}
}
// Short-lived evidence only. Multiple failed traversals penalize a directed
// link for this team. A new map, a stage change or time clears it.
void VulpineBlocked(int src, int dst, int team, float now) {
    if (!VulpineAutomatic() || src < 0 || dst < 0 || src >= num_waypoints || dst >= num_waypoints ||
        src == dst || team < 0 || team > 3)
        return;
    auto &links = generated.nodes[src].links;
    if (std::find(links.begin(), links.end(), dst) == links.end())
        return;
    auto *slot = &failures[0];
    for (auto &e : failures) {
        if (e.src == src && e.dst == dst && e.team == team) {
            slot = &e;
            break;
        }
        if (e.until < slot->until)
            slot = &e;
    }
    int count = slot->until >= now && slot->src == src && slot->dst == dst && slot->team == team
                    ? std::min(4, slot->count + 1)
                    : 1;
    *slot = {src, dst, team, count, now + float(count >= 2 ? 12 : 15)};
}
int VulpineDetour(int src, int dst, int target, int team, float now) {
    if (!VulpineAutomatic() || src < 0 || dst < 0 || target < 0 || src >= num_waypoints ||
        dst >= num_waypoints || target >= num_waypoints || src == target || team < 0 || team > 3)
        return dst;
    auto blocked = [&](int dest) {
        for (auto &e : failures)
            if (e.until > now && e.count >= 2 && e.src == src && e.dst == dest && e.team == team)
                return true;
        return false;
    };
    if (!blocked(dst))
        return dst;
    int best = dst;
    int score = INT_MAX, base = WaypointDistanceFromTo(src, target, team);
    for (int j : generated.nodes[src].links) {
        int d = WaypointDistanceFromTo(j, target, team);
        if (d < 0 || d >= base || blocked(j) || !WaypointAvailable(j, team))
            continue;
        int total = d + int((waypoints[j].origin - waypoints[src].origin).Length());
        if (total < score) {
            best = j;
            score = total;
        }
    }
    return best;
}
static bool VulpineInstall(vulpine::Graph &&g) {
    if (num_waypoints || g.nodes.empty() || g.nodes.size() > MAX_WAYPOINTS)
        return false;
    generated = std::move(g);
    sequence=std::move(generated.relay);
    observed=betweenFlags=roundComplete=missingFlag=false;
    // Some attack maps keep the same spawns throughout. Their cached
    // objectives already record the flag numbers for live handoffs.
    flagStages=generated.staged && generated.objectives.size()>1;
    int bank=-1;
    for(const auto& s:generated.starts)
        if(s.team>=0 && s.group>0)
            for(const auto& j:generated.objectives)
                if(s.group==j.group){
                    if(bank>=0 && bank!=s.group)flagStages=false;
                    bank=s.group;
                }
    // Moving spawn groups are common even in a round with no reset.
    if(!sequence.empty())flagStages=std::none_of(sequence.begin(),sequence.end(),
        [](const vulpine::Leg& leg){return leg.respawn;});
    num_waypoints = int(generated.nodes.size());
    route_num_waypoints = unsigned(num_waypoints);
    g_waypoint_paths = true;
    VulpineTags();
    for (int i = 0; i < num_waypoints; ++i) {
        auto &node = generated.nodes[i];
        waypoints[i].origin = Vector(node.pos.x, node.pos.y, node.pos.z);
        waypoints[i].script_flags = 0;
    }
    // WaypointAddPath checks the endpoint positions. Populate every
    // coordinate before the distance test, including higher indices.
    for (int i = 0; i < num_waypoints; ++i) {
        const auto& node=generated.nodes[i];
        for (int j : node.links)
            if (!WaypointAddPath(short(i), short(j))) {
                WaypointInit();
                return false;
            }
    }
    for (int i = 0; i < MAXRJWAYPOINTS; i++)
        RJPoints[i][0] = RJPoints[i][1] = -1;
    int teams = 1;
    for (const auto &p : generated.objectives)
        teams = std::max(teams, p.team + 1);
    for (auto s : generated.starts)
        teams = std::max(teams, s.team + 1);
    if (!generated.objectives.empty())
        teams = std::max(teams, 2);
    size_t size = sizeof(unsigned) * num_waypoints * num_waypoints;
    for (int t = 0; t < teams; t++) {
        shortest_path[t] = static_cast<unsigned *>(std::malloc(size));
        from_to[t] = static_cast<unsigned *>(std::malloc(size));
        if (!shortest_path[t] || !from_to[t]) {
            WaypointInit();
            return false;
        }
        vulpine::routes(generated, t, shortest_path[t], from_to[t]);
    }
    snprintf(waypoint_author, sizeof waypoint_author, "Vulpine");
    return true;
}
void VulpineMapStart() {
    WaypointInit();
    const char *name = STRING(gpGlobals->mapname);
    if (!name || !*name || std::strlen(name) >= 60)
        return;
    const bool authored=WaypointLoad(nullptr) || num_waypoints;
    if(mod_id != TFC_DLL || !vulpine::validName(name))return;
    if(authored){
        // Read objective, liquid and spawn metadata only. Never generate routes, create a
        // cache, or replace an authored navigation file on this path.
        if(num_waypoints>=8 && g_engfuncs.pfnLoadFileForMe && g_engfuncs.pfnFreeFile){
            char level[64];snprintf(level,sizeof level,"maps/%s.bsp",name);
            int n=0;
            auto* data=LOAD_FILE_FOR_ME(level,&n);
            if(data){
                if(n>0)sequence=vulpine::readRelay(data,size_t(n),&generated.rooms,&generated.switches,&generated.acids,&dryBanks);
                FREE_FILE(data);
                VulpineMatchPosts();
            }
        }
        return;
    }
    char fwp[256]{}, wpt[256]{}, cache[256]{}, file[64]{};
    auto path = [&](char *dest, const char *ext) {
        snprintf(file, sizeof file, "%s%s", name, ext);
        UTIL_BuildFileName(dest, 255, "waypoints", file);
        size_t len = std::strlen(dest);
        return len > std::strlen(file) && !std::strcmp(dest + len - std::strlen(file), file);
    };
    if (!path(fwp, ".fwp") || !path(wpt, ".wpt") || !vulpine::missingBoth(fwp, wpt))
        return;
    FoxEnsureDirectory("waypoints");
    if (!path(cache, ".vnav"))
        cache[0] = 0;
    // Use the same search path as the server, including game archives.
    if (!g_engfuncs.pfnLoadFileForMe || !g_engfuncs.pfnFreeFile)
        return;
    snprintf(file, sizeof file, "maps/%s.bsp", name);
    int size = 0;
    auto *raw = LOAD_FILE_FOR_ME(file, &size);
    if (!raw)
        return;
    vulpine::Graph g;
    auto result = vulpine::load(fwp, wpt, cache, raw, size > 0 ? size_t(size) : 0, g);
    FREE_FILE(raw);
    if (result == vulpine::Result::Failed) {
        ALERT(at_console, "Vulpine could not generate navigation for %s.\n", name);
        return;
    }
    if (result == vulpine::Result::Skipped || !vulpine::missingBoth(fwp, wpt) ||
        !VulpineInstall(std::move(g)))
        return;
    WaypointVisibilityInit();
    ALERT(at_console, "Vulpine %s %d waypoints for %s.\n",
          result == vulpine::Result::Cached ? "loaded cached" : "generated", num_waypoints, name);
}
