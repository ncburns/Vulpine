// SPDX-License-Identifier: GPL-2.0-or-later
// Vulpine 1.0.1, 2026-12-20. Native test of the same loader used by worldspawn.
// Only the engine filesystem, console, clock and visibility hooks are stand-ins.
#include <cassert>
#include <cstdarg>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include <cstring>
#include <algorithm>
#include "waypoint.cpp"
#include "bot_func.h"
#include "bot_job_assessors.h"
#include "vulpine_tactics.h"
int mod_id = TFC_DLL;
int max_teams = 2, team_allies[4]{}, RoleStatus[4]{50, 50, 50, 50};
bool blue_av[8]{}, red_av[8]{}, green_av[8]{}, yellow_av[8]{};
globalvars_t world{};
globalvars_t *gpGlobals = &world;
enginefuncs_t g_engfuncs{};
CWaypointVisibilityTable g_WaypointVisibility;
static std::string root, mapName;
static std::vector<unsigned char> bsp;
static int opens = 0, releases = 0, cached = 0, visibility = 0;
using Bytes = std::vector<unsigned char>;
static Bytes readAll(const std::string &p) {
    std::ifstream f(p, std::ios::binary);
    assert(f);
    return {std::istreambuf_iterator<char>(f), {}};
}
static void save(const std::string &p, const Bytes &b) {
    std::ofstream f(p, std::ios::binary);
    assert(f);
    if (b.size())
        f.write((const char *)b.data(), b.size());
    assert(f);
}
void UTIL_BuildFileName(char *dst, int n, const char *dir, const char *file) {
    assert(dir);
    snprintf(dst, n, "%s/%s", root.c_str(), file ? file : dir);
}
void UTIL_BotLogPrintf(const char *, ...) {
}
bool VectorsNearerThan(const Vector &a, const Vector &b, double d) {
    return (a - b).Length() < d;
}
void ClientPrint(edict_t *, int, const char *) {
    assert(false);
}
FILE *UTIL_OpenFoxbotLog() {
    return nullptr;
}
bool UTIL_ReadFileLine(char *, int, FILE *) {
    return false;
}
void FoxEnsureDirectory(const char *) {
}
void WaypointVisibilityInit() {
    ++visibility;
}
static void logfn(ALERT_TYPE, const char *fmt, ...) {
    if (std::strstr(fmt, "Vulpine %s")) {
        va_list arg;
        va_start(arg, fmt);
        if (std::strcmp(va_arg(arg, const char *), "loaded cached") == 0)
            cached++;
        va_end(arg);
    }
}
static void resetName(std::string name) {
    mapName = name;
    world.pStringBase = mapName.c_str();
    world.mapname = 0;
}
static void setup() {
    g_engfuncs.pfnAlertMessage = logfn;
    g_engfuncs.pfnIsDedicatedServer = []() { return 0; };
    g_engfuncs.pfnLoadFileForMe = [](char *filename, int *bytes) {
        assert(std::string(filename) == "maps/" + mapName + ".bsp");
        ++opens;
        *bytes = int(bsp.size());
        return bsp.data();
    };
    g_engfuncs.pfnFreeFile = [](void *buf) {
        assert(buf == bsp.data());
        ++releases;
    };
}
static void route(int src, int dst, int t) {
    assert(WaypointDistanceFromTo(src, dst, t) >= 0);
    int edges = 0;
    while (src != dst) {
        int next = WaypointRouteFromTo(src, dst, t);
        assert(next >= 0 && next < num_waypoints && WaypointAvailable(next, t));
        const auto &links = generated.nodes[src].links;
        assert(std::find(links.begin(), links.end(), next) != links.end());
        assert(WaypointDistanceFromTo(next, dst, t) < WaypointDistanceFromTo(src, dst, t));
        assert(++edges < num_waypoints);
        src = next;
    }
}
static void teamPlay() {
    assert(VulpineRelayStage()<0); // gated rounds retain their own stage clock
    assert(VulpineGraphReady() && generated.staged && generated.objectives.size() == 3);
    assert(!vulpine::ai::usesDamLayout());
    int total = 0;
    for (int stageIndex = 0; stageIndex < 3; stageIndex++) {
        auto j = generated.objectives[stageIndex];
        int sides[2] = {};
        for (auto s : generated.starts)
            if (s.group == j.group && s.team >= 0 && s.team <= 1) {
                VulpineSpawn(s.team, waypoints[s.index].origin);
                assert(currentPhase == stageIndex);
                ++sides[s.team];
                ++total;
                if (s.team == 0)
                    route(s.index, j.flag, 0);
                else
                    route(s.index, generated.nodes[j.cap].links.at(0), 1);
            }
        assert(sides[0] && sides[1]);
        route(j.flag, j.cap, 0);
        assert(vulpine::profiles::available() && vulpine::profiles::map.kind == vulpine::profiles::Assault && vulpine::profiles::map.attacker == 0);
        assert(vulpine::profiles::map.goal[0] == j.cap && vulpine::profiles::map.home[0] == j.flag && vulpine::profiles::map.defend(1) == j.cap);
        assert(WaypointAvailable(j.cap, 0) && !WaypointAvailable(j.cap, 1));
        int flags = 0, caps = 0, guns = 0, snipers = 0, pipes = 0, exits = 0, bags = 0, ladders = 0;
        for (int i = 0; i < num_waypoints; i++) {
            int f = waypoints[i].flags;
            flags += !!(f & W_FL_TFC_FLAG);
            caps += !!(f & W_FL_TFC_FLAG_GOAL);
            guns += !!(f & W_FL_TFC_SENTRY);
            snipers += !!(f & W_FL_SNIPER);
            pipes += !!(f & W_FL_TFC_PIPETRAP);
            exits += !!(f & W_FL_TFC_TELEPORTER_EXIT);
            bags += !!(f & W_FL_AMMO);
            ladders += !!(f & W_FL_LADDER);
            if (f & W_FL_TFC_SENTRY)
                assert(WaypointFindNearestAiming(waypoints[i].origin) >= 0);
        }
        assert(flags == 1 && caps == 1 && guns > 0 && snipers > 0 && pipes > 0 && exits > 0 && ladders > 0);
        std::cout << mapName << " stage " << j.group << " spawn routes " << sides[0] << " Blue, "
                  << sides[1] << " Red. SG " << guns << ", sniper " << snipers << ", pipes " << pipes
                  << ", exit " << exits << ", ammo " << bags << ", ladder " << ladders << "\n";
    }
    assert(total == (mapName == "dustbowl" ? 96 : mapName=="copper"?66:72));
}
static void checkDetour() {
    bool found = false;
    for (int i = 0; i < num_waypoints && !found; i++) {
        int goal = generated.objectives[0].cap;
        int next = WaypointRouteFromTo(i, goal, 0);
        if (next < 0 || i == next)
            continue;
        VulpineBlocked(i, next, 0, 1);
        VulpineBlocked(i, next, 0, 2);
        int alt = VulpineDetour(i, next, goal, 0, 3);
        if (alt != next) {
            assert(WaypointDistanceFromTo(alt, goal, 0) < WaypointDistanceFromTo(i, goal, 0));
            assert(VulpineDetour(i, next, goal, 1, 3) == next &&
                   VulpineDetour(i, next, goal, 0, 20) == next);
            found = true;
        }
    }
    assert(found);
}
static void exercise(const char *name, const char *level, const char *authored) {
    resetName(name);
    bsp = readAll(level);
    Bytes original = readAll(authored);
    std::string path = root + "/" + name, f = path + ".fwp", w = path + ".wpt", cache = path + ".vnav";
    assert(vulpine::missingBoth(f.c_str(), w.c_str()));
    int n = opens, vis = visibility, prevHits = cached;
    save(f, {});
    VulpineMapStart();
    assert(!num_waypoints && !VulpineAutomatic() && opens == n && readAll(f).empty());
    std::remove(f.c_str());
    save(w, {1, 2, 3});
    VulpineMapStart();
    assert(!num_waypoints && opens == n && readAll(w).size() == 3);
    std::remove(w.c_str());
    VulpineMapStart();
    assert(VulpineAutomatic() && opens == n + 1 && visibility == vis + 1 && cached == prevHits);
    const auto roomCount = generated.rooms.marked.size();
    assert(roomCount > 0);
    teamPlay();
    checkDetour();
    char temp[64];
    VulpineDataFile(temp, name, ".fvt");
    assert(std::strstr(temp, ".v8-"));
    auto before = readAll(cache);
    int count = num_waypoints;
    WaypointSave();
    assert(vulpine::missingBoth(f.c_str(), w.c_str()));
    VulpineMapStart();
    assert(cached == prevHits + 1 && VulpineAutomatic() && num_waypoints == count &&
           before == readAll(cache));
    assert(generated.rooms.marked.size() == roomCount);
    assert(currentPhase == 0 && vulpine::profiles::available() && vulpine::profiles::map.goal[0] == generated.objectives[0].cap);
    save(f, {1, 2});
    VulpineMapStart();
    assert(!num_waypoints && !VulpineAutomatic() && opens == n + 2 && readAll(f).size() == 2);
    assert(generated.rooms.marked.empty() && generated.rooms.unmarked.empty());
    save(f, original);
    VulpineMapStart();
    // A valid authored file permits a metadata read, never graph generation.
    ++n;
    assert(num_waypoints > 0 && !VulpineAutomatic() && opens == n + 2 && VulpineGraphReady() &&
           readAll(f) == original && readAll(cache) == before);
    assert(generated.rooms.marked.size() == roomCount);
    if (mapName == VULPINE_DAM_MAP)
        assert(vulpine::ai::usesDamLayout() && num_waypoints == 916);
    VulpineDataFile(temp, name, ".fvt");
    assert(std::string(temp) == mapName + ".fvt");
    std::remove(f.c_str());
    // Genuine HPB header + a small valid v5 fixture. No implicit conversion.
    WAYPOINT_HDR h{};
    std::strcpy(h.filetype, "HPB_bot");
    std::strcpy(h.mapname, name);
    h.waypoint_file_version = WAYPOINT_VERSION;
    h.number_of_waypoints = 2;
    WAYPOINT a{};
    a.origin = Vector(1, 2, 3);
    WAYPOINT b = a;
    b.origin.x += 60;
    Bytes legacy(sizeof(h) + 2 * sizeof(a) + 4, 0);
    std::memcpy(legacy.data(), &h, sizeof(h));
    std::memcpy(legacy.data() + sizeof(h), &a, sizeof(a));
    std::memcpy(legacy.data() + sizeof(h) + sizeof(a), &b, sizeof(b));
    save(w, legacy);
    VulpineMapStart();
    assert(!VulpineAutomatic() && opens == n + 2 && num_waypoints == 2 && readAll(w) == legacy);
    assert(access(f.c_str(), F_OK) != 0);
    save(f, original);
    VulpineMapStart();
    assert(num_waypoints > 2 && opens == n + 3 && readAll(w) == legacy && readAll(f) == original);
    std::remove(f.c_str());
    std::remove(w.c_str());
    // The previous cache could omit a whole course when just one stop failed.
    // Ensure the game rebuilds it after an in-place DLL update.
    auto previous=before;
    assert(previous.size()>32 && previous[4]==9);
    previous[4]=8;
    uint32_t sum=2166136261u;
    for(size_t i=0;i<previous.size()-4;++i)sum=(sum^previous[i])*16777619u;
    std::memcpy(previous.data()+previous.size()-4,&sum,sizeof(sum));
    save(cache,previous);
    VulpineMapStart();
    assert(VulpineAutomatic() && cached==prevHits+1 && readAll(cache)==before);
    save(cache, {1, 2, 3, 4});
    VulpineMapStart();
    assert(VulpineAutomatic() && cached == prevHits + 1 && readAll(cache) == before);
    bsp.back() ^= 1;
    VulpineMapStart();
    assert(VulpineAutomatic() && cached == prevHits + 1 && readAll(cache) != before);
    bsp.resize(120);
    VulpineMapStart();
    assert(!VulpineAutomatic() && !num_waypoints && opens == releases);
    std::cout << name << " generated nodes " << count
              << ". Authored precedence, invalid files, cache reuse, map change, damage recovery, detours "
                 "and stage reset passed.\n";
}
#include "test_arena.inc"
#include "course_checks.inc"
static void continuous(const char* file){
    resetName("asti_r");bsp=readAll(file);VulpineMapStart();
    assert(VulpineFlagStages() && generated.switching && generated.objectives.size()==3);
    const int before=cached;
    VulpineMapStart();
    assert(cached==before+1 && VulpineFlagStages());
    pickupInfo::used=0;
    edict_t items[3]{},player{};
    for(int i=0;i<3;++i){
        const auto& job=generated.objectives[i];
        assert(job.group==i+1 && job.team==0);
        items[i].v.origin=waypoints[job.flag].origin;
        items[i].v.effects=EF_NODRAW;
        items[i].v.solid=SOLID_TRIGGER;
        pickupInfo::read(items+i,"item_tfgoal","goal_no",std::to_string(job.group).c_str());
        if(i)assert((items[i].v.origin-waypoints[generated.objectives[i-1].cap].origin).Length()<40);
    }
    auto scan=[&](int t){
        vulpine::profiles::HandoffScan pass;
        for(auto& e:items)pass.observe(&e,e.v.owner?t:-1);
        pass.finish();
    };
    int routes=0;
    for(int team:{0,1,0}){
        for(auto s:generated.starts)if(s.team==0){VulpineSpawn(team,waypoints[s.index].origin);break;}
        assert(currentPhase==0 && VulpineAttacker()==team);
        for(int i=0;i<3;++i){
            const auto& j=generated.objectives[i];
            auto& e=items[i];
            // Wait for the real item, including a delay with nothing visible.
            scan(team);assert(!vulpine::profiles::waiting.dropped() && currentPhase==(i?i-1:0));
            e.v.effects=0;scan(team);
            assert(currentPhase==i && vulpine::profiles::waiting.e==&e && vulpine::profiles::waiting.dropped());
            assert(vulpine::profiles::map.home[team]==j.flag && vulpine::profiles::map.destination(team)==j.cap &&
                   vulpine::profiles::map.defend(1-team)==j.cap && !WaypointAvailable(j.cap,1-team));
            for(auto s:generated.starts)if(s.team==0){
                VulpineSpawn(team,waypoints[s.index].origin);
                assert(currentPhase==i);
                route(s.index,j.flag,team);++routes;
            }
            e.v.owner=&player;
            unsigned stable=vulpineGraphRevision;
            scan(team);assert(!vulpine::profiles::waiting.valid() && vulpine::profiles::carried[team].e==&e);
            route(j.flag,j.cap,team);
            // A drop, a recapture, and a knockback cannot undo a handoff.
            const Vector home=e.v.origin;
            e.v.owner=nullptr;e.v.origin=home+Vector(256,0,0);scan(team);
            assert(!vulpine::profiles::waiting.valid() && vulpine::profiles::map.destination(team)==j.cap);
            e.v.origin=home;scan(team);assert(vulpine::profiles::waiting.dropped());
            e.v.owner=&player;scan(team);assert(vulpineGraphRevision==stable);
            e.v.owner=nullptr;e.v.effects=EF_NODRAW;
        }
    }
    // Joining mid-round must also work if the home item is already held.
    VulpineMapStart();items[1].v.owner=&player;scan(1);
    assert(currentPhase==1 && VulpineAttacker()==1 && vulpine::profiles::map.destination(1)==generated.objectives[1].cap);
    pickupInfo::used=0;vulpine::profiles::carried[0]=vulpine::profiles::carried[1]={};vulpine::profiles::waiting={};
    std::cout<<"Continuous flag relay, cached navigation, "<<routes<<" spawn routes, role swaps, and mid-round pickup passed.\n";
}
int main(int argc, char **argv) {
    assert(argc >= 4);
    root = argv[1];
    setup();
#include "automatic_guns.inc"
    // Run the stock Dustbowl suite without requiring the legacy dam fixture.
    if (argc == 5 && std::strcmp(argv[2], "--dustbowl") == 0) {
        exercise("dustbowl", argv[3], argv[4]);
        arenaTests();
        WaypointInit();
        std::cout << "Dustbowl navigation loader tests passed.\n";
        return 0;
    }
    assert(argc >= 6);
    assert(!vulpine::validName("../somepath") && !vulpine::validName("a/b") && !vulpine::validName("") &&
           vulpine::validName("tfc_2"));
    exercise(VULPINE_DAM_MAP, argv[2], argv[3]);
    exercise("dustbowl", argv[4], argv[5]);
    if(argc>6){
        resetName("copper");bsp=readAll(argv[6]);VulpineMapStart();
        assert(generated.switching && generated.crossings.size()>=5 && generated.acids.size()>=10);
        teamPlay();
        int count=cached;
        VulpineMapStart();assert(count+1==cached && generated.switching);teamPlay();
        for(int team:{1,0}){
            for(int i=0;i<3;i++){
                auto j=generated.objectives[i];
                for(auto s:generated.starts)if(s.group==j.group && s.team>=0){
                    VulpineSpawn(s.team^team,waypoints[s.index].origin);
                    assert(vulpine::profiles::available() && vulpine::profiles::map.attacker==team && currentPhase==i);
                    int tm=s.team^team;
                    route(s.index,s.team?generated.nodes[j.cap].links[0]:j.flag,tm);
                    route(j.flag,j.cap,team);
                    assert(!WaypointAvailable(j.cap,1-team));
                    int guns=0,posts=0,guards=0;
                    for(int k=0;k<num_waypoints;k++)if(VulpinePost(k,tm) &&
                        WaypointDistanceFromTo(s.index,k,tm)>=0){
                        auto f=waypoints[k].flags;
                        if(f&(W_FL_SNIPER|W_FL_TFC_SENTRY))assert(WaypointFindNearestAiming(waypoints[k].origin)>=0);
                        if(VulpineRefill(k,tm)>=0){
                            const int supply=VulpineRefill(k,tm);
                            assert((f&W_FL_TFC_SENTRY) && (waypoints[supply].flags&W_FL_AMMO));
                            route(k,supply,tm);route(supply,k,tm);++guards;
                        }
                        guns+=!!(f&W_FL_TFC_SENTRY);posts+=!!(f&W_FL_SNIPER);
                    }
                    assert(guns>0 && posts>0);
                    assert(tm!=team ? (guards>=(i<2?2:1) && guards<=3) : guards==0);
                }
            }
        }
        std::cout<<"Copper 66 spawns, team swaps, role reachability and cache reload passed.\n";
    }
    if(argc>7)continuous(argv[7]);
    if(argc>8)course(argv[8],"four_stops",4,true);
    if(argc>9)course(argv[9],"retractable",2,false);
    if(argc>10)course(argv[10],"guarded",2,false);
    arenaTests();
    WaypointInit();
    std::cout << "Navigation loader tests passed.\n";
    return 0;
}
