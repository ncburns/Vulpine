// SPDX-License-Identifier: GPL-2.0-or-later
// Vulpine 1.0.1, 2026-12-20. Server and offline tests share the same compiler.
#pragma once
#include <cstdint>
#include <cstddef>
#include <vector>
#include <string>
namespace vulpine {
struct Vec {
    float x = 0, y = 0, z = 0;
    Vec operator+(Vec b) const { return {x + b.x, y + b.y, z + b.z}; }
    Vec operator-(Vec b) const { return {x - b.x, y - b.y, z - b.z}; }
    Vec operator*(float s) const { return {x * s, y * s, z * s}; }
    float dot(Vec b) const { return x * b.x + y * b.y + z * b.z; }
};
enum : int {
    teamOnly = 4,
    ladder = 16,
    health = 128,
    armor = 256,
    ammo = 512,
    sniper = 1024,
    pickup = 2048,
    goal = 4096,
    sentry = 8192,
    aim = 16384,
    check = 1 << 17,
    pipe = 1 << 24,
    entrance = 1 << 26,
    reverse = 1 << 28,
    defend = 1 << 29,
    exitPad = 1 << 30
};
struct Node {
    Vec pos;
    int flags = 0;
    std::vector<int> links;
    int phase = -1;
    int side = -1; // role only, never restrict a through route
    // Signed one-based approach node. Positive builds require the
    // half turn, negative builds already face the lane. Zero is unset.
    int inbound = 0;
    int refill = -1; // nearby metal bag for an optional defensive sentry
};
struct Pair {
    int team = 0, flag = -1, cap = -1, group = 0;
    bool reachable = true;
};
struct Spawn {
    int team, group, index;
};
struct Crossing {
    int from, to; // directional, with separate launches on the return trip
    bool leap;
};
struct Hazard {
    Vec lo, hi;
};
// An ordered set of scoring actions, independent of waypoint numbering.
struct TeamChange { std::string check; int side; };
struct Shield { Vec lo, hi; uint32_t swapped=0; };
struct Leg {
    int item, team;
    Vec stand, pad;
    std::string signal, itemName;
    // A role swap can enable a second flag and output on the same course.
    int alternate = 0;
    std::string otherSignal{}, otherName{};
    bool respawn = false;
    std::vector<TeamChange> controls{};
};
using Relay = std::vector<Leg>;
// Level metadata. Neither set is serialized or part of waypoint availability.
struct SpawnRooms {
    struct Room { Vec lo, hi; };
    std::vector<Room> marked;
    std::vector<Vec> unmarked;
};
// A switchable flag barrier is a conditional route. Its live state
// must be read from the server, including after a cache hit.
struct Switch {
    int team;
    Vec at, lo, hi;
    std::string output, beam;
};
using Switches = std::vector<Switch>;
Relay readRelay(const unsigned char *, size_t, SpawnRooms *rooms = nullptr,
                Switches *switches = nullptr, std::vector<Hazard> *liquids = nullptr,
                std::vector<Hazard> *banks = nullptr);
struct Graph {
    SpawnRooms rooms;
    Switches switches;
    Relay relay;
    std::vector<Crossing> crossings;
    std::vector<Hazard> acids;
    std::vector<Shield> restricted[2];
    bool switching = false;
    std::vector<Node> nodes;
    std::vector<Pair> objectives;
    std::vector<Spawn> starts;
    bool staged = false;
    uint32_t identity = 0;
};
bool validName(const char *);
bool missingBoth(const char *fwp, const char *wpt);
bool writeLaunchCache(const char *path, const char *data, size_t size);
enum class Result { Skipped, Failed, Generated, Cached };
Result load(const char *fwp, const char *wpt, const char *cache, const unsigned char *data, size_t bytes,
            Graph &output);
// Stage changes only change tags. Through routes always remain team neutral.
int tags(const Graph &, int stage, int index);
int spawnStage(const Graph &, int team, Vec origin);
bool build(const unsigned char *, size_t, Graph &);
void routes(const Graph &, int team, unsigned *distances, unsigned *next, int stage = 0);
} // namespace vulpine
