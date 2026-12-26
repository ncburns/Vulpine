// SPDX-License-Identifier: GPL-2.0-or-later
// Vulpine 1.0.1, 2026-12-20. Project direction and playtesting by Nick Burns (c99).
// Generates an independent navigation graph from the server's v30 GoldSrc BSP.
#include "vulpine_nav.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <climits>
#include <cerrno>
#include <string>
#include <queue>
#include <map>
#include <utility>
#include <sys/stat.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <unistd.h>
#endif
namespace vulpine {
using std::string;
using std::vector;
using Byte = unsigned char;
static constexpr float huge = 1e9f;
static float length(Vec v) {
    return std::sqrt(v.dot(v));
}
static float xy(Vec v) {
    return std::sqrt(v.x * v.x + v.y * v.y);
}
static bool sane(Vec a) {
    return std::abs(a.x) < 32768 && std::abs(a.y) < 32768 && std::abs(a.z) < 32768;
}
static Vec up(float z) {
    return {0, 0, z};
}
static bool has(const string &s, const char *t) {
    return s.find(t) != string::npos;
}
template <typename T> static T get(const Byte *ptr) {
    T n;
    std::memcpy(&n, ptr, sizeof(T));
    return n;
}
static uint32_t fingerprint(const Byte *p, size_t n) {
    uint32_t v = 2166136261u;
    while (n--) {
        v ^= *p++;
        v *= 16777619u;
    }
    return v;
}
struct Plane {
    Vec normal;
    float dist;
};
struct Clip {
    int plane, side[2];
};
struct Box {
    Vec lo, hi;
    int root = -1;
    bool overlapsXY(Vec a, float margin = 0) const {
        return a.x >= lo.x - margin && a.x <= hi.x + margin && a.y >= lo.y - margin && a.y <= hi.y + margin;
    }
    bool contains(Vec a, float r = 0, float h = 0) const {
        return overlapsXY(a, r) && a.z >= lo.z - h && a.z <= hi.z + h;
    }
    Vec middle() const { return (lo + hi) * .5f; }
};
struct Entity {
    std::map<string, string> kv;
    string value(const char *key) const {
        auto a = kv.find(key);
        return a == kv.end() ? "" : a->second;
    }
    int number(const char *key) const {
        long n = std::strtol(value(key).c_str(), nullptr, 10);
        return n > 10000000 || n < -10000000 ? 0 : int(n);
    }
    int brush() const {
        auto m = value("model");
        if (m.empty() || m[0] != '*')
            return -1;
        long n = std::strtol(m.c_str() + 1, nullptr, 10);
        return n > 0 && n < 4096 ? int(n) : -1;
    }
    bool position(Vec &p) const {
        return std::sscanf(value("origin").c_str(), "%f %f %f", &p.x, &p.y, &p.z) == 3 && sane(p);
    }
};
struct Space {
    vector<Plane> planes;
    vector<Clip> clips;
    vector<Box> models, fixed, doors, hurts, ladders, nobuild;
    vector<Entity> ents;
    vector<Box> acids, water;
    vector<Shield> restricted[2];
    vector<string> restrictionKeys[2];
    Switches switches;
    struct Deck { Box hull; float level; };
    vector<Deck> decks;
    bool failed = false;
    int budget = 0;
    static bool solid(int n) { return n == -2 || n == -4 || n == -5 || n == -6 || n == -8; }
    bool parse(const Byte *data, size_t size) {
        if (!data || size < 124 || size > (128u << 20) || get<int>(data) != 30)
            return false;
        const Byte *p[15];
        uint32_t sizes[15];
        for (int i = 0; i < 15; ++i) {
            uint32_t off = get<uint32_t>(data + 4 + 8 * i), n = get<uint32_t>(data + 8 + 8 * i);
            if (off > size || n > size - off)
                return false;
            p[i] = data + off;
            sizes[i] = n;
        }
        if (sizes[1] % 20 || sizes[9] % 8 || sizes[14] % 64 || !sizes[14] || sizes[14] > 4096 * 64 ||
            !sizes[9] || sizes[9] / 8 > 65520 || sizes[1] / 20 > 131072 || sizes[0] > 4194304)
            return false;
        for (unsigned j = 0; j < sizes[1]; j += 20) {
            Plane pl = get<Plane>(p[1] + j);
            if (!sane(pl.normal) || !(std::abs(pl.dist) < 131072) || length(pl.normal) > 1.01f)
                return false;
            planes.push_back(pl);
        }
        for (unsigned j = 0; j < sizes[9]; j += 8) {
            const Byte *a = p[9] + j;
            Clip c{};
            c.plane = get<int>(a);
            if (unsigned(c.plane) >= planes.size())
                return false;
            for (int k = 0; k < 2; k++) {
                int n = get<uint16_t>(a + 4 + 2 * k);
                if (n >= 65520)
                    n -= 65536;
                if (n >= int(sizes[9] / 8))
                    return false;
                c.side[k] = n;
            }
            clips.push_back(c);
        }
        for (unsigned j = 0; j < sizes[14]; j += 64) {
            const Byte *a = p[14] + j;
            Box b{get<Vec>(a), get<Vec>(a + 12), get<int>(a + 40)};
            // Some compilers leave all three hulls of a non-clipping
            // submodel at the end sentinel. Never dereference that index.
            // The world still requires a real, bounded clip tree.
            if(j && b.root==int(clips.size()) && get<int>(a+44)==b.root && get<int>(a+48)==b.root)
                b.root=-1;
            if (!sane(b.lo) || !sane(b.hi) || b.root >= int(clips.size()) || b.root < -16)
                return false;
            models.push_back(b);
        }
        const Box &w = models[0];
        if (w.root < 0 || w.hi.x <= w.lo.x || w.hi.y <= w.lo.y || w.hi.z <= w.lo.z)
            return false;
        const char *s = reinterpret_cast<const char *>(p[0]);
        const char *end = s + sizes[0];
        auto skip = [&]() {
            for(;;){
                while(s<end && *s && static_cast<unsigned char>(*s)<=32)++s;
                if(end-s<2 || s[0]!='/' || s[1]!='/')break;
                while(s<end && *s && *s!='\n' && *s!='\r')++s;
            }
            return s < end && *s;
        };
        auto quoted = [&](string &t) {
            if (!skip() || *s++ != '"')
                return false;
            while (s < end && *s != '"' && *s && t.size() < 4096)
                t.push_back(*s++);
            return s < end && *s++ == '"';
        };
        while (skip()) {
            if (*s++ != '{' || ents.size() >= 8192)
                return false;
            Entity e;
            while (skip() && *s != '}') {
                string k, v;
                if (!quoted(k) || !quoted(v) || e.kv.size() > 256)
                    return false;
                e.kv[k] = v;
            }
            if (s >= end || *s++ != '}')
                return false;
            int b = e.brush();
            const string t = e.value("classname");
            if (b > 0 && b < int(models.size())) {
                const Box &box = models[b];
                if (t == "func_wall" && !(e.number("spawnflags") & 8))
                    fixed.push_back(box);
                if (t == "func_ladder")
                    ladders.push_back(box);
                if (t == "func_door" || t == "func_door_rotating" || t == "func_wall_toggle" ||
                    t == "func_breakable")
                    doors.push_back(box);
                if (t == "func_water") {
                    if(e.number("skin")==-4 || e.number("skin")==-5) acids.push_back(box);
                    else if(e.number("skin")==-3) water.push_back(box);
                }
                if (t == "func_nobuild")
                    nobuild.push_back(box);
            }
            ents.push_back(std::move(e));
        }
        // A teamcheck is often declared after the shield which refers to
        // it. Keep restricted passages open for the permitted role only.
        std::map<string,int> checks;
        for(const auto& e:ents)if(e.value("classname")=="info_tf_teamcheck" && !e.value("targetname").empty())
            checks[e.value("targetname")]=e.number("team_no");
        // Distinguish a security button from a permanent spawn shield.
        // Resolve actual entity outputs, including timed reset keys such as
        // laser#1. Do not infer switchability from the name of a beam.
        std::map<string,vector<string>> outputs;
        std::map<string,vector<const Entity*>> triggers;
        for(const auto& e:ents){
            const auto kind=e.value("classname"),name=e.value("targetname");
            if(name.empty())continue;
            if(kind=="multi_manager"){
                for(const auto& kv:e.kv)if(kv.first!="classname" && kv.first!="targetname" &&
                   kv.first!="origin" && kv.first!="spawnflags" && kv.first!="wait")
                    outputs[name].push_back(kv.first.substr(0,kv.first.find('#')));
            }else if((kind=="trigger_relay" || kind=="info_tfgoal" || kind=="i_t_g") &&
                     !e.number("items_allowed") && !e.number("axhitme") &&
                     !e.value("target").empty())
                outputs[name].push_back(e.value("target"));
            else if(kind=="trigger_hurt")triggers[name];
        }
        if(!triggers.empty())for(const auto& button:ents){
            const auto kind=button.value("classname");
            if((kind!="func_button" && kind!="func_rot_button" && kind!="trigger_multiple") ||
               button.value("target").empty() ||
               button.brush()<=0 || button.brush()>=int(models.size()))continue;
            vector<string> chain{button.value("target")};
            for(size_t i=0;i<chain.size() && i<64;++i){
                auto hit=triggers.find(chain[i]);
                if(hit!=triggers.end() && hit->second.size()<8)hit->second.push_back(&button);
                auto next=outputs.find(chain[i]);
                if(next==outputs.end())continue;
                for(const auto& v:next->second){
                    if(chain.size()>=64)break;
                    if(std::find(chain.begin(),chain.end(),v)==chain.end())chain.push_back(v);
                }
            }
        }
        for(const auto& e:ents){
            if(e.value("classname")!="trigger_hurt" || e.number("dmg")<=0 || (e.number("spawnflags")&2))continue;
            const int id=e.brush();
            if(id<=0 || id>=int(models.size()))continue;
            const Box& b=models[id];
            auto ref=checks.find(e.value("teamcheck"));
            const int side=ref==checks.end()?e.number("team_no"):ref->second;
            auto link=triggers.find(e.value("targetname"));
            if((side==1 || side==2) && ref==checks.end() && link!=triggers.end()){
                const auto before=switches.size();
                for(const auto* button:link->second){
                    int permit=button->number("team_no");
                    if((permit && permit!=side) || switches.size()>=128)continue;
                    switches.push_back({side-1,models[button->brush()].middle(),b.lo,b.hi,
                                        button->value("target"),link->first});
                }
                if(switches.size()!=before)continue;
            }
            if((side==1 || side==2) && restricted[side-1].size()<256){
                restricted[side-1].push_back({b.lo,b.hi});
                restrictionKeys[side-1].push_back(e.value("teamcheck"));
            }else if(side<=2)hurts.push_back(b);
        }
        return !ents.empty() && fixed.size() <= 512 && acids.size()<=256;
    }
    // Visit the leaves of hull 1 along the segment, in traversal order.
    // The hull already accounts for a standing player's width and height.
    struct Hit {
        float z = -huge;
        float nz = 0;
    };
    bool trace(int n, Vec a, Vec b, float nz, Hit *hit, vector<float> *floors, int depth = 0) {
        if (depth > 160 || ++budget > 613000000) {
            failed = true;
            return false;
        }
        if (n < 0) {
            if (!solid(n))
                return true;
            if (floors) {
                if (n == -2 && nz >= .69f)
                    floors->push_back(a.z + .75f);
                return true;
            }
            if (hit) {
                hit->z = a.z;
                hit->nz = n == -2 ? nz : 0;
            }
            return false;
        }
        const Clip &c = clips[n];
        const Plane &pl = planes[c.plane];
        float d = a.dot(pl.normal) - pl.dist, f = b.dot(pl.normal) - pl.dist;
        int side = d < 0;
        if (side == (f < 0))
            return trace(c.side[side], a, b, nz, hit, floors, depth + 1);
        Vec m = a + (b - a) * (d / (d - f));
        return trace(c.side[side], a, m, nz, hit, floors, depth + 1) &&
               trace(c.side[!side], m, b, side ? -pl.normal.z : pl.normal.z, hit, floors, depth + 1);
    }
    bool clear(Vec a, Vec b) {
        if (!trace(models[0].root, a, b, 0, nullptr, nullptr))
            return false;
        for (const auto &m : fixed) {
            if (std::max(a.x, b.x) < m.lo.x - 17 || std::min(a.x, b.x) > m.hi.x + 17 ||
                std::max(a.y, b.y) < m.lo.y - 17 || std::min(a.y, b.y) > m.hi.y + 17 ||
                std::max(a.z, b.z) < m.lo.z - 37 || std::min(a.z, b.z) > m.hi.z + 37)
                continue;
            if (!trace(m.root, a, b, 0, nullptr, nullptr))
                return false;
        }
        return true;
    }
    bool safe(Vec a) const {
        // A slime model can wrap around a solid island. Test its surface
        // against foot height, not a padded box around the whole cap.
        for(const Box& m:acids)
            if(m.overlapsXY(a) && a.z-36<m.hi.z-1 && a.z+36>m.lo.z) return false;
        for (const Box &m : hurts)
            if (m.contains(a, 14, 32))
                return false;
        return true;
    }
    // Some maps place a flag on a retractable floor, directly above a
    // different playable level. A movable brush isn't a permanent wall.
    // Admit its real upper hull only where an actual objective needs it.
    void objectiveFloors() {
        for(const auto& ent:ents){
            const auto type=ent.value("classname");
            if(type!="func_wall_toggle" && type!="func_door")continue;
            const int id=ent.brush();
            if(id<=0 || id>=int(models.size()))continue;
            const auto& deck=models[id];
            const Vec span=deck.hi-deck.lo;
            if(span.x<48 || span.y<48 || (type=="func_door" && span.z>40))continue;
            for(const auto& e:ents){
                Vec point;
                const auto kind=e.value("classname");
                if(kind=="item_tfgoal" || kind=="item_tfgoal_timer"){
                    if(e.number("goal_no")<=0 || !e.position(point))continue;
                }else if((kind=="info_tfgoal" || kind=="i_t_g") &&
                         (e.number("items_allowed") || e.number("axhitme")) &&
                         e.brush()>0 && e.brush()<int(models.size()))point=models[e.brush()].middle();
                else continue;
                if(!deck.overlapsXY(point,-8) || point.z<deck.lo.z-12 || point.z>deck.hi.z+48)continue;
                // A single brush model may include a sloping apron or
                // railings. Its bounding box top is not the floor.
                vector<float> floors;
                trace(deck.root,{point.x,point.y,deck.hi.z+48},{point.x,point.y,deck.lo.z-48},0,nullptr,&floors);
                float top=-huge;
                for(float level:floors)if(level>=point.z-30 && level<=point.z+48 &&
                    clear({point.x,point.y,level},{point.x,point.y,level}))top=std::max(top,level);
                if(top==-huge)continue;
                // Thin animated cap decals should not split an already
                // walkable surface into two disconnected floors.
                Vec base;
                if(stand(point,base,56) && std::abs(top-base.z)<=18)continue;
                decks.push_back({deck,top});
                break;
            }
            if(decks.size()>=32)break;
        }
    }
    void levels(Vec a, vector<float> &floors) {
        floors.clear();
        a.z = models[0].hi.z + 80;
        Vec b = a;
        b.z = models[0].lo.z - 80;
        trace(models[0].root, a, b, 0, nullptr, &floors);
        for (const auto &m : fixed)
            if (m.overlapsXY(a, 17))
                trace(m.root, a, b, 0, nullptr, &floors);
        float upper=-huge;
        for(const auto& m:decks)if(m.hull.overlapsXY(a,15)){
            Hit h;
            trace(m.hull.root,{a.x,a.y,m.level+32},{a.x,a.y,m.level-32},0,&h,nullptr);
            if(h.nz>=.69f)upper=std::max(upper,h.z+.75f);
        }
        if(upper!=-huge)floors.push_back(upper);
    }
    bool stand(Vec a, Vec &answer, float range = 90) {
        vector<float> zs;
        levels(a, zs);
        bool found = false;
        for (float z : zs) {
            Vec p = {a.x, a.y, z};
            float d = std::abs(z - a.z);
            if (d < range && safe(p) && clear(p, p)) {
                answer = p;
                range = d;
                found = true;
            }
        }
        return found;
    }
    // Check grounded movement including the intermediate floor, step height
    // and headroom. No direct edges across holes, steep banks or thin walls.
    bool walk(Vec a, Vec b) {
        float d = xy(b - a);
        if (std::abs(a.z - b.z) > d * 1.04f + 18 || d < 1)
            return false;
        int n = 1 + int(d / 15);
        Vec prev = a;
        for (int j = 1; j <= n; j++) {
            Vec pt = a + (b - a) * (float(j) / n);
            Vec top = {pt.x, pt.y, prev.z + 18.1f}, bot = {pt.x, pt.y, prev.z - 19.2f};
            Hit h;
            trace(models[0].root, top, bot, 0, &h, nullptr);
            for (const auto &m : fixed)
                if (m.overlapsXY(pt, 17) && m.hi.z + 37 > bot.z && m.lo.z - 37 < top.z) {
                    Hit other;
                    trace(m.root, top, bot, 0, &other, nullptr);
                    if (other.z > h.z)
                        h = other;
                }
            for(const auto& m:decks)if(m.hull.overlapsXY(pt,15) && m.level>=bot.z-32 && m.level<top.z+32){
                Hit upper;
                trace(m.hull.root,top,bot,0,&upper,nullptr);
                if(upper.nz>=.9f && upper.z>h.z)h=upper;
            }
            if (h.nz < .69f || std::abs(h.z + .75f - prev.z) > 18.1f)
                return false;
            pt.z = h.z + .75f;
            if (!safe(pt))
                return false;
            if (!clear(prev, pt)) {
                float z = std::max(prev.z, pt.z);
                Vec left{prev.x, prev.y, z}, right{pt.x, pt.y, z};
                if (!clear(prev, left) || !clear(left, right) || !clear(right, pt))
                    return false;
            }
            prev = pt;
        }
        return std::abs(prev.z - b.z) < 1.5f;
    }
};

static void edge(vector<Node> &graph, int i, int j) {
    auto &list = graph[i].links;
    if (i != j && std::find(list.begin(), list.end(), j) == list.end())
        list.push_back(j);
}
static void join(vector<Node> &graph, int i, int j) {
    edge(graph, i, j);
    edge(graph, j, i);
}
static bool permitted(int flags, int team) {
    return !(flags & teamOnly) || (flags & 3) == team;
}
// A no-build brush by itself may mark a cap, tunnel, or gate. Only use
// one as a room if it actually contains team starts. Keep all stages,
// including inactive and shared starts, separate on split-spawn maps.
static SpawnRooms spawnRooms(const Space &space) {
    SpawnRooms rooms;
    vector<Vec> starts;
    vector<Box> marked;
    for (const auto &e : space.ents) {
        auto kind = e.value("classname");
        Vec position;
        if ((kind == "info_player_teamspawn" || kind == "i_p_t" ||
             kind == "info_player_deathmatch") && e.position(position)) {
            starts.push_back(position);
        } else if (kind == "func_respawnroom") {
            const int id = e.brush();
            if (id > 0 && id < int(space.models.size())) marked.push_back(space.models[id]);
        }
    }
    auto includes = [](const Box &box, Vec start) {
        return box.contains(start, 1, 35);
    };
    for (const auto &box : space.nobuild) {
        // Reject whole-map restrictions, including a single brush model
        // spanning distant rooms. Never fill the space between them.
        const Vec span = box.hi - box.lo;
        if (span.x > 3072 || span.y > 3072 || span.z > 768) continue;
        if (std::any_of(starts.begin(), starts.end(), [&](Vec at) { return includes(box, at); }))
            marked.push_back(box);
    }
    for (const auto &box : marked) rooms.marked.push_back({box.lo, box.hi});
    for (const auto &at : starts) {
        if (!std::any_of(marked.begin(), marked.end(), [&](const Box &box) { return includes(box, at); }))
            rooms.unmarked.push_back(at);
    }
    return rooms;
}
#include "vulpine_relay.inc"
struct Compiler : Space {
    Relay relay;
    struct Point {
        Vec pos;
        int team, id, index;
    };
    vector<Point> flags, caps, supplies;
    vector<Node> grid;
    vector<Spawn> starts;
    vector<int> pins, steps;
    vector<Pair> jobs;
    bool staged = false, switching=false;
    vector<Crossing> bridges;
    int add(Vec a, int f = 0) {
        if (grid.size() >= 48000) {
            failed = true;
            return -1;
        }
        grid.push_back({a, f, {}});
        return int(grid.size()) - 1;
    }
    int pin(Vec a, int f = 0, float merge = 8, float range = 90) {
        Vec p;
        bool ok = false;
        for (Vec offset : {Vec{}, Vec{16, 0}, Vec{-16, 0}, Vec{0, 16}, Vec{0, -16}, Vec{32, 0}, Vec{-32, 0},
                           Vec{0, 32}, Vec{0, -32}}) {
            if (stand(a + offset, p, range)) {
                ok = true;
                break;
            }
        }
        if (!ok || pins.size() >= 640)
            return -1;
        for (int id : pins)
            if (length(grid[id].pos - p) < merge && clear(grid[id].pos, p)) {
                grid[id].flags |= f;
                return id;
            }
        int id = add(p, f);
        if (id >= 0)
            pins.push_back(id);
        return id;
    }
    void anchors() {
        objectiveFloors();
        // Team checks are references, often forward references. "Any" on
        // a spawn does not override an explicit attack/defense check.
        std::map<string,int> teams;
        std::map<string,bool> dynamic;
        for(auto& e:ents) {
            string kind=e.value("classname");
            if(kind=="info_tf_teamcheck" && !e.value("targetname").empty())
                teams[e.value("targetname")]=e.number("team_no")-1;
            if(kind=="info_tf_teamset" && !e.value("target").empty())
                dynamic[e.value("target")]=true;
        }
        for (const auto &e : ents) {
            string t = e.value("classname");
            int tm = e.number("team_no") - 1;
            const string checkName=e.value("teamcheck");
            auto ref=teams.find(checkName);
            if(ref!=teams.end()) {
                tm=ref->second;
                if((t=="item_tfgoal" || t=="i_t_g" || t=="info_tfgoal") && dynamic.count(checkName))
                    switching=true;
            }
            int id = e.number("goal_no");
            Vec a;
            int b = e.brush();
            bool brush = b > 0 && b < int(models.size());
            if (brush)
                a = models[b].middle();
            else if (!e.position(a))
                continue;
            if (t == "info_player_teamspawn" || t == "i_p_t" || t == "info_player_deathmatch" ||
                t == "info_player_start") {
                int n = pin(a, 0, 84, 140);
                if (n < 0)
                    continue;
                const int group = e.number("group_no");
                if (tm < 0 || tm > 3)
                    tm = -1;
                bool dup = false;
                for (auto s : starts)
                    if (s.index == n && s.team == tm && s.group == group)
                        dup = true;
                if (!dup && starts.size() < 512)
                    starts.push_back({tm, group, n});
                continue;
            }
            if (t == "item_tfgoal" || t == "item_tfgoal_timer") {
                if (flags.size() >= 32)
                    continue;
                string model = e.value("mdl");
                if (!has(model, "flag") && !has(model, "key") && !has(model, "ball") &&
                    !has(model, "card") && !has(e.value("netname"), "Flag") && !e.number("goal_activation"))
                    continue;
                if (tm < 0 || tm > 3) {
                    int owner = e.number("owned_by");
                    tm = owner == 1 ? 1 : owner == 2 ? 0 : -1;
                }
                int n = pin(a, 0, 4, 156);
                if (n >= 0)
                    flags.push_back({a, tm, id, n});
                continue;
            }
            if (t != "info_tfgoal" && t != "i_t_g" && t != "item_healthkit" && t != "item_battery" &&
                !has(t, "ammo_"))
                continue;
            int required = e.number("items_allowed");
            if (!required)
                required = e.number("axhitme");
            bool scoring = e.number("increase_team") || e.number("increase_team1") || e.number("increase_team2") ||
                           e.number("increase_team3") || e.number("increase_team4") || e.number("frags") ||
                           has(e.value("netname"), "Capture") || has(e.value("netname"), "Cap Point");
            if ((scoring && (required || brush || has(e.value("netname"), "Cap"))) ||
                (required && brush && !e.value("target").empty())) {
                if (caps.size() >= 32)
                    continue;
                int n = pin(a, 0, 4, 140);
                if (n >= 0)
                    caps.push_back({a, tm, required, n});
                continue;
            }
            if (e.number("health") < 0 ||
                (!brush && e.value("mdl").empty() && e.value("g_a").empty() &&
                 e.value("goal_activation").empty() && (t == "info_tfgoal" || t == "i_t_g")))
                continue;
            int f = 0;
            if (e.number("ammo_cells") > 0 || e.number("ammo_shells") > 0 || e.number("ammo_rockets") > 0 ||
                has(t, "ammo_") || has(e.value("mdl"), "backpack"))
                f |= ammo;
            if (e.number("health") > 0 || t == "item_healthkit")
                f |= health;
            if (e.number("armorvalue") > 0 || t == "item_battery")
                f |= armor;
            if (f) {
                const int node = pin(a, f, 32, 90);
                // Grenade-only bags also carry the ammo tag. Keep the
                // actual cell supplies and team permissions separately.
                if (node >= 0 && (e.number("ammo_cells") > 0 || t == "ammo_cells") &&
                    !brush && supplies.size() < 640)
                    supplies.push_back({a, tm, 0, node});
            }
        }
        for(const auto& control:switches)
            if(pins.size()<600)pin(control.at,0,32,128);
        relay=relayPlan(*this);
        if(!relay.empty()){
            // Place individual route endpoints even if two stands coincide.
            for(const auto& leg:relay){
                int a=pin(leg.stand,0,4,156), b=pin(leg.pad,0,4,156);
                if(a<0 || b<0 || a==b){jobs.clear();break;}
                jobs.push_back({leg.team,a,b,leg.item});
            }
            if(!jobs.empty()){staged=true;return;}
            relay.clear();
        }
        for (auto c : caps) {
            // A side bonus (frags but no required item) is not an
            // alternative drop-off for a flag with a keyed scoring zone.
            if(c.id<=0 && std::any_of(caps.begin(),caps.end(),[&](const Point& p){
                if(p.id<=0)return false;
                for(const auto& f:flags)if(f.id==p.id && (c.team<0 || f.team==c.team))return true;
                return false;
            }))continue;
            int best = -1, count = 0;
            for (int i = 0; i < int(flags.size()); ++i) {
                auto f = flags[i];
                if (c.id > 0 ? f.id != c.id : (f.team != c.team && flags.size() != 1))
                    continue;
                ++count;
                best = i;
            }
            if (count != 1)
                continue;
            auto f = flags[best];
            int tm = c.team >= 0 ? c.team : f.team;
            if (tm < 0 || tm > 3 || length(grid[f.index].pos - grid[c.index].pos) < 90)
                continue;
            jobs.push_back({tm, f.index, c.index, f.id});
        }
        std::sort(jobs.begin(), jobs.end(), [](Pair a, Pair b) { return a.group < b.group; });
        if (jobs.size() > 1) {
            staged = true;
            bool uniqueTeam = true;
            for (unsigned i = 1; i < jobs.size(); i++) {
                if (jobs[i].team != jobs[0].team || jobs[i].group < 1 || jobs[i - 1].group == jobs[i].group)
                    staged = false;
                for (unsigned j = 0; j < i; j++)
                    if (jobs[j].team == jobs[i].team)
                        uniqueTeam = false;
            }
            if (!staged && !uniqueTeam)
                jobs.clear(); // ambiguous modes still get movement and supplies
        }
    }
    void addLadders() {
        for (const auto &l : ladders) {
            if (pins.size() > 600)
                break;
            Vec mid = l.middle(), r = l.hi - l.lo;
            if (r.z < 40 || r.z > 900)
                continue;
            for (int sign : {-1, 1}) {
                Vec dir = r.x < r.y ? Vec{float(sign), 0} : Vec{0, float(sign)};
                Vec base = mid + dir * (16.5f + .5f * std::min(r.x, r.y)), bottom, top;
                base.z = l.lo.z + 36;
                if (!stand(base, bottom, 54))
                    continue;
                Vec landing = mid - dir * 42;
                landing.z = l.hi.z + 36;
                if (!stand(landing, top, 54) || top.z - bottom.z < 32)
                    continue;
                Vec end = {bottom.x, bottom.y, top.z + 1};
                if (!clear(bottom, end) || !clear(end, top))
                    continue;
                int i = add(bottom, ladder), j = add(top, ladder);
                if (i < 0 || j < 0)
                    return;
                pins.push_back(i);
                pins.push_back(j);
                steps.push_back(i);
                steps.push_back(j);
                int last = i;
                int count = std::max(1, int((top.z - bottom.z) / 155) + 1);
                for (int k = 1; k < count; k++) {
                    int m = add(bottom + (end - bottom) * (float(k) / count), ladder);
                    if (m < 0)
                        return;
                    pins.push_back(m);
                    steps.push_back(m);
                    join(grid, last, m);
                    last = m;
                }
                join(grid, last, j);
                break;
            }
        }
    }
    // Ground samples at the regular pitch can miss a thin rim or the
    // dry approach to a scoring island. Probe locally near objectives.
    void refineGoals(){
        vector<Vec> centers;
        for(const auto& j:jobs)for(int id:{j.flag,j.cap}){
            const Vec p=grid[id].pos;
            bool found=false;
            for(Vec c:centers)if(length(p-c)<72){found=true;break;}
            if(found || centers.size()>=20)continue;
            centers.push_back(p);
            for(int x=-6;x<=6;++x)for(int y=-6;y<=6;++y){
                const int r=x*x+y*y;
                if(!r || r>36 || (r>16 && x%2 && y%2))continue;
                Vec place;
                if(stand(p+Vec{x*32.f,y*32.f,0},place,116) && add(place)<0)return;
            }
        }
    }
    void sample(bool refine=false) {
        auto world = models[0];
        vector<float> floors;
        const float area = (world.hi.x - world.lo.x) * (world.hi.y - world.lo.y);
        int pitch = std::max(48, int(std::sqrt(area / 30000)));
        // Resample a failed route with a finer, offset grid. A stair
        // landing or a ladder exit may lie entirely between columns.
        if(refine)pitch=std::max(36,int(std::sqrt(area/42000)));
        int first = int(grid.size());
        if(refine)refineGoals();
        for (float y = world.lo.y + pitch * (refine?.31f:.51f); y < world.hi.y && !failed; y += pitch) {
            for (float x = world.lo.x + pitch * (refine?.27f:.53f); x < world.hi.x && !failed; x += pitch) {
                Vec p{x, y};
                levels(p, floors);
                for (float z : floors) {
                    p.z = z;
                    if (!safe(p) || !clear(p, p))
                        continue;
                    if (add(p) < 0)
                        return;
                }
            }
        }
        std::map<std::pair<int, int>, vector<int>> buckets;
        // Sweep neighboring columns only. More distant links are added after
        // contraction when their entire path can be checked for clearance.
        for (int i = 0; i < int(grid.size()) && !failed; i++) {
            Vec a = grid[i].pos;
            int x = int(std::floor(a.x / pitch)), y = int(std::floor(a.y / pitch));
            for (int dx = -1; dx <= 1; dx++)
                for (int dy = -1; dy <= 1; dy++) {
                    auto it = buckets.find({x + dx, y + dy});
                    if (it == buckets.end())
                        continue;
                    for (int j : it->second) {
                        Vec b = grid[j].pos;
                        if (xy(a - b) > pitch * 1.46f || std::abs(a.z - b.z) > pitch * 1.6f)
                            continue;
                        if ((i < first || j < first) && length(a - b) < 1 && clear(a, b)) {
                            join(grid, i, j);
                            continue;
                        }
                        if (walk(a, b))
                            join(grid, i, j);
                    }
                }
            buckets[{x, y}].push_back(i);
        }
    }
    #include "vulpine_gaps.inc"
    // Keep every important turn between anchors. Add further branches in
    // order of walking distance from the network rather than raw distance.
    // This keeps upper floors, winding tunnels and distant rooms represented.
    vector<int> remap, parent, dist;
    using Q = std::priority_queue<std::pair<int, int>, vector<std::pair<int, int>>,
                                  std::greater<std::pair<int, int>>>;
    void relax(Q &q) {
        while (!q.empty()) {
            auto [d, i] = q.top();
            q.pop();
            if (dist[i] != d)
                continue;
            for (int j : grid[i].links) {
                int cost = std::max(1, int(length(grid[j].pos - grid[i].pos) + .5f));
                if (dist[j] > d + cost) {
                    dist[j] = d + cost;
                    parent[j] = i;
                    q.push({d + cost, j});
                }
            }
        }
    }
    int keep(Graph &out, int i, Q &q) {
        int &idx = remap[i];
        if (idx >= 0)
            return idx;
        idx = int(out.nodes.size());
        out.nodes.push_back({grid[i].pos, grid[i].flags, {}});
        dist[i] = 0;
        parent[i] = -1;
        q.push({0, i});
        return idx;
    }
    bool extend(Graph &out, int seed, int limit) {
        if (remap[seed] >= 0)
            return true;
        vector<int> chain;
        for (int i = seed; i >= 0; i = parent[i]) {
            chain.push_back(i);
            if (remap[i] >= 0)
                break;
        }
        vector<int> chosen{seed};
        for (size_t k = 0; k + 1 < chain.size();) {
            size_t end = k + 1;
            if (!(grid[chain[k]].flags & ladder)) {
                while (end + 1 < chain.size() && end < k + 10 && !(grid[chain[end]].flags & ladder) &&
                       length(grid[chain[end + 1]].pos - grid[chain[k]].pos) < 204)
                    ++end;
                while (end > k + 1 && !walk(grid[chain[k]].pos, grid[chain[end]].pos))
                    --end;
            }
            k = end;
            chosen.push_back(chain[k]);
        }
        if (int(out.nodes.size() + chosen.size()) > limit)
            return false;
        int prev = -1;
        Q q;
        for (int i : chosen) {
            int j = keep(out, i, q);
            if (prev >= 0)
                join(out.nodes, prev, j);
            prev = j;
        }
        relax(q);
        return true;
    }
    void compress(Graph &out) {
        remap.assign(grid.size(), -1);
        parent = remap;
        dist.assign(grid.size(), INT_MAX);
        for (auto j : jobs) {
            if (!extend(out, j.flag, 870) || !extend(out, j.cap, 870))
                return;
            if (dist[j.flag] == 0 && dist[j.cap] == 0)
                out.objectives.push_back({j.team, remap[j.flag], remap[j.cap], j.group});
        }
        for (auto s : starts) {
            if (grid[s.index].links.empty() || !extend(out, s.index, 870))
                continue;
            s.index = remap[s.index];
            out.starts.push_back(s);
        }
        // Both endpoints must survive contraction, including isolated
        // receiver islands that have no spawn or supply of their own.
        for(auto x:bridges) {
            extend(out,x.from,862);
            extend(out,x.to,862);
        }
        for (int i : pins)
            if (!grid[i].links.empty() && dist[i] != INT_MAX)
                extend(out, i, 870);
        for (size_t j = 1; j < steps.size(); j++) {
            int i = steps[j - 1], k = steps[j];
            if (remap[i] < 0 || remap[k] < 0)
                continue;
            if (std::find(grid[i].links.begin(), grid[i].links.end(), k) != grid[i].links.end())
                join(out.nodes, remap[i], remap[k]);
        }
        for (; out.nodes.size() < 888 && !failed;) {
            int best = -1, longest = out.nodes.size() < 32 ? 40 : 158;
            for (int i = 0; i < int(grid.size()); i++)
                if (dist[i] != INT_MAX && dist[i] > longest) {
                    best = i;
                    longest = dist[i];
                }
            if (best < 0 || !extend(out, best, 890))
                break;
        }
        for (int i = 0; i < int(out.nodes.size()); ++i) {
            auto &a = out.nodes[i];
            for (int j = 0; j < i; j++) {
                auto &b = out.nodes[j];
                float d = length(a.pos - b.pos);
                if (d > 252 || d < 7 || std::find(a.links.begin(), a.links.end(), j) != a.links.end())
                    continue;
                if (walk(a.pos, b.pos))
                    join(out.nodes, i, j);
            }
        }
        for(auto x:bridges) {
            int a=remap[x.from],b=remap[x.to];
            if(a<0 || b<0 || std::find(out.nodes[a].links.begin(),out.nodes[a].links.end(),b)!=out.nodes[a].links.end())continue;
            edge(out.nodes,a,b);
            out.crossings.push_back({a,b,x.leap});
        }
        for(const auto& acid:acids) out.acids.push_back({acid.lo,acid.hi});
        // A room may become the next attacking spawn. A capture can
        // change the shield independently of the two teams' global roles.
        for(int t=0;t<2;++t){
            out.restricted[t]=restricted[t];
            for(size_t j=0;j<restricted[t].size();++j){
                const auto& key=restrictionKeys[t][j];
                int side=t;
                for(size_t k=1;k<relay.size() && k<32;++k){
                    for(const auto& change:relay[k-1].controls)if(change.check==key)
                        side=change.side<0?1-side:change.side;
                    if(side==1-t)out.restricted[t][j].swapped|=uint32_t(1)<<k;
                }
            }
        }
        out.switching=switching && !out.objectives.empty();
        out.staged = staged && out.objectives.size() > 1;
    }

    void tactics(Graph &);
};
// Test the entire edge against a player-sized shield, including thin
// beams that fall between two nodes. This also applies after a side swap.
static bool passable(const Graph& g,int from,int to,int team,int stage) {
    if(team<0 || team>1 || (g.restricted[0].empty() && g.restricted[1].empty()))return true;
    const uint32_t bit=stage>=0 && stage<32 ? uint32_t(1)<<stage : 1;
    const Vec a=g.nodes[from].pos,d=g.nodes[to].pos-a;
    for(int t=0;t<2;++t)for(const auto& h:g.restricted[t]){
        if((t^int(bool(h.swapped&bit)))!=team)continue;
        float enter=0,leave=1;
        auto slab=[&](float x,float v,float lo,float hi){
            if(std::abs(v)<.0001f)return x>=lo && x<=hi;
            float t=(lo-x)/v,u=(hi-x)/v;
            enter=std::max(enter,std::min(t,u));leave=std::min(leave,std::max(t,u));
            return enter<=leave;
        };
        if(slab(a.x,d.x,h.lo.x-16,h.hi.x+16) && slab(a.y,d.y,h.lo.y-16,h.hi.y+16) &&
           slab(a.z,d.z,h.lo.z-36,h.hi.z+36))return false;
    }
    return true;
}
static bool compileGraph(const Byte *data,size_t bytes,Graph &output,bool refine,bool& retry) {
    output = {};
    Compiler c;
    if (!c.parse(data, bytes))
        return false;
    c.anchors();
    if (c.starts.empty() || c.failed)
        return false;
    c.addLadders();
    c.sample(refine);
    if(!c.failed) c.findGaps();
    Graph temp;
    if (!c.failed)
        c.compress(temp);
    if (c.failed || temp.starts.empty() || temp.nodes.size() < 4)
        return false;
    // Some entities describe an optional objective behind a scripted
    // portal. Do not present an unreachable goal as a viable carrier run.
    // One-way drops cannot be checked with undirected component IDs.
    int phase=0;
    auto reaches = [&](int from, int to,int team) {
        vector<char> seen(temp.nodes.size());
        vector<int> q{from};seen[from]=1;
        for(size_t i=0;i<q.size();i++){
            if(q[i]==to)return true;
            for(int v:temp.nodes[q[i]].links) if(!seen[v] && passable(temp,q[i],v,team,phase)){q.push_back(v);seen[v]=1;}
        }
        return false;
    };
    retry=c.staged && (temp.objectives.size()!=c.jobs.size() || (!c.relay.empty() && temp.objectives.size()!=c.relay.size()));
    bool anyReachable=false;
    for(auto& job:temp.objectives) {
        bool viable=false;
        // A live carrier can arrive by a map-controlled ride or a
        // teammate's drop. A missing path from one spawn must not erase
        // a provable scoring run. Verify the pickup approach separately.
        const bool canCarry=reaches(job.flag,job.cap,job.team);
        if(canCarry)for(auto s:temp.starts)
            if((s.team==job.team || s.team<0) && reaches(s.index,job.flag,job.team)){
                viable=true;
                break;
            }
#ifdef VULPINE_STATS
        std::fprintf(stderr,"objective group %d %d->%d: %d / %d jumps %zu\n",job.group,job.flag,job.cap,int(reaches(job.flag,job.cap,job.team)),int(viable),temp.crossings.size());
#endif
        // Retain the position in the course even if a script-only lift
        // prevents a static route. Never promote a later goal to fill it.
        if(!viable && c.staged){
            retry=true;
            if(canCarry && !c.relay.empty())viable=true;
        }
        if(temp.staged)++phase;
        job.reachable=viable;
        anyReachable|=viable;
        // Retry narrow entries on two-flag maps too. Keep both directions
        // together so a one-sided failure cannot change the game mode.
        if(!viable && !temp.staged){retry=true;anyReachable=false;break;}
    }
    if(!anyReachable && !temp.objectives.empty()){
        temp.objectives.clear();temp.staged=temp.switching=false;
    }
    if(temp.staged && temp.objectives.size()==c.relay.size())temp.relay=std::move(c.relay);
    c.tactics(temp);
    if (c.failed || temp.nodes.size() > 1024)
        return false;
    temp.rooms = spawnRooms(c);
    temp.switches = std::move(c.switches);
    temp.identity = fingerprint(data, bytes);
    output = std::move(temp);
    return true;
}
bool build(const Byte *data,size_t bytes,Graph &output) {
    bool retry=false;
    if(!compileGraph(data,bytes,output,false,retry))return false;
    if(retry){
        Graph fine;
        auto score=[](const Graph& g){
            int n=0;
            for(const auto& j:g.objectives){if(!j.reachable)break;++n;}
            int result=n*64;
            for(const auto& j:g.objectives)result+=int(j.reachable);
            return result;
        };
        // Favor a complete playable prefix. A denser sample can consume
        // the node budget and disconnect a route which worked previously.
        if(compileGraph(data,bytes,fine,true,retry) && score(fine)>score(output))
            output=std::move(fine);
    }
    return true;
}
int tags(const Graph &g, int stage, int i) {
    int extra = 0;
    for (int k = 0; k < int(g.objectives.size()); ++k) {
        if (g.staged && k != stage)
            continue;
        auto j = g.objectives[k];
        if (!j.reachable)continue;
        if (i == j.flag)
            extra |= pickup;
        if (i == j.cap)
            extra |= goal;
    }
    int f = g.nodes[i].flags;
    if (g.staged && g.nodes[i].phase >= 0 && g.nodes[i].phase != stage)
        f &= ~(sentry | reverse | defend | pipe | sniper | entrance | exitPad);
    return f | extra;
}
int spawnStage(const Graph &g, int team, Vec p) {
    if (!g.staged)
        return -1;
    float best = 148;
    int stage = -1;
    for (auto s : g.starts)
        if (s.team == team && s.group > 0) {
            float d = length(p - g.nodes[s.index].pos);
            if (d >= best)
                continue;
            for (int j = 0; j < int(g.objectives.size()); ++j)
                if (s.group == g.objectives[j].group) {
                    best = d;
                    stage = j;
                    break;
                }
        }
    return stage;
}
void routes(const Graph &g, int team, unsigned *distances, unsigned *next,int stage) {
    int n = int(g.nodes.size());
    vector<vector<int>> allowed(n);
    for(int i=0;i<n;++i)for(int j:g.nodes[i].links)
        if(permitted(g.nodes[j].flags,team) && passable(g,i,j,team,stage))allowed[i].push_back(j);
    for (int i = 0; i < n; i++) {
        unsigned *d = distances + i * n;
        unsigned *f = next + i * n;
        std::fill(d, d + n, UINT_MAX);
        std::fill(f, f + n, UINT_MAX);
        f[i] = i;
        d[i] = 0;
        Compiler::Q q;
        q.push({0, i});
        while (!q.empty()) {
            auto [cost, u] = q.top();
            q.pop();
            if (unsigned(cost) != d[u])
                continue;
            for (int v : allowed[u]) {
                unsigned l = d[u] + unsigned(std::max(1.f, length(g.nodes[v].pos - g.nodes[u].pos)));
                if (l < d[v]) {
                    d[v] = l;
                    f[v] = u == i ? unsigned(v) : f[u];
                    q.push({int(l), v});
                }
            }
        }
    }
}

// Separate objective tags from the main travel graph so that a team-only
// capture location never cuts off the opposite team at a narrow doorway.
void Compiler::tactics(Graph &g) {
    auto &a = g.nodes;
    const int n = int(a.size());
    a.reserve(1024);
    const size_t markerLimit = 1024 - 2 * g.objectives.size();
    for (int i = 0; i < n; ++i) {
        for (auto &b : doors)
            if (b.contains(a[i].pos, 135, 56)) {
                a[i].flags |= check;
                break;
            }
    }
    vector<vector<int>> incoming(n);
    for(int i=0;i<n;++i) for(int j:a[i].links)incoming[j].push_back(i);
    auto costs = [&](int from,bool backward=false) {
        vector<int> d(n, INT_MAX);
        Q q;
        d[from] = 0;
        q.push({0, from});
        while (!q.empty()) {
            auto [l, i] = q.top();
            q.pop();
            if (d[i] != l)
                continue;
            for (int j : (backward?incoming[i]:a[i].links))
                if (j < n) {
                    int c = l + std::max(1, int(length(a[i].pos - a[j].pos)));
                    if (d[j] > c) {
                        d[j] = c;
                        q.push({c, j});
                    }
                }
        }
        return d;
    };
    // Unknown rulesets get useful class positions along a connected
    // inter-spawn lane. Never manufacture flag or cap objectives for them.
    vector<Pair> lanes = g.objectives;
    if (lanes.empty() && g.starts.size() > 1) {
        auto start = g.starts.front();
        auto d = costs(start.index);
        int other = -1, best = 250;
        for (auto s : g.starts)
            if ((s.team != start.team || start.team < 0) && d[s.index] != INT_MAX && d[s.index] > best) {
                best = d[s.index];
                other = s.index;
            }
        if (other >= 0)
            lanes.push_back({0, start.index, other, 0});
    }
    vector<int> used;
    auto useful = [&](int i,float separation=112) {
        if (a[i].flags || a[i].links.size() < 2)
            return false;
        for (auto &q : nobuild)
            if (q.contains(a[i].pos, 48, 36))
                return false;
        for (auto s : g.starts)
            if (length(a[i].pos - a[s.index].pos) < 130)
                return false;
        for (auto j : g.objectives)
            if (length(a[i].pos - a[j.cap].pos) < 98 || length(a[i].pos - a[j.flag].pos) < 98)
                return false;
        for (int j : used)
            if (length(a[i].pos - a[j].pos) < separation)
                return false;
        return true;
    };
    auto addRole = [&](int i, int role, Vec dir, int phase, int team) {
        if (i < 0 || a.size() >= markerLimit)
            return;
        a[i].flags |= role;
        a[i].phase = phase;
        a[i].side = team;
        used.push_back(i);
        if (role & (sentry | sniper | pipe | exitPad | entrance)) {
            if (length(dir) < 1)
                dir = {1, 0, 0};
            a.push_back({a[i].pos + dir * (48.f / length(dir)), aim, {}});
        }
    };
    for (int k = 0; k < int(lanes.size()); ++k) {
        auto &job = lanes[k];
        if(!job.reachable)continue;
        int cap = job.cap, flag = job.flag;
        int stage = g.staged ? k : -1;
        auto f = costs(flag), c = costs(cap,true);
        const bool split=!g.objectives.empty() && job.team<=1;
        vector<int> reach[2];
        for(int t=0;t<2;t++){
            reach[t].assign(n,0);vector<int> q;
            for(const auto& s:g.starts)
                if((s.team==t || s.team<0) && (!g.staged || s.group==job.group))q.push_back(s.index);
            if(q.empty())std::fill(reach[t].begin(),reach[t].end(),1);
            for(size_t u=0;u<q.size();u++)for(int j:a[q[u]].links)if(j<n && !reach[t][j] && passable(g,q[u],j,t,stage)){reach[t][j]=1;q.push_back(j);}
        }
        // Pick a clear firing lane toward an approach, favoring protected
        // build sites and separate angles instead of exposed cap centers.
        #include "vulpine_posts.inc"
        if (k >= int(g.objectives.size()))
            continue;
        for (int *id : {&job.flag, &job.cap}) {
            int org = *id;
            Vec p = a[org].pos;
            // A short spur ends on the original target. It carries the team
            // restriction. Nearest normal nodes remain shared by both teams.
            if (a.size() >= 1024)
                continue;
            int newID = int(a.size());
            a.push_back({p, teamOnly | job.team, {}});
            join(a, org, newID);
            *id = newID;
        }
        g.objectives[k] = job;
    }
    // A Red gun must cover an inbound Blue lane. An objective marker
    // describes the destination only. On CTF maps it can even be behind
    // the post. Keep a separate projection for Red so shared posts and
    // maps with team swaps retain the original Blue build direction.
    for (int phase=0;phase<(g.staged?int(g.objectives.size()):1);++phase){
        for(int blue=0;blue<=(g.switching?1:0);++blue){
            int group=g.staged?g.objectives[phase].group:0,goalNode=-1,flagNode=-1;
            for(int k=0;k<int(g.objectives.size());++k){
                const auto& obj=g.objectives[k];
                if(!obj.reachable || (g.staged && k!=phase) || obj.team!=blue)continue;
                auto original=[&](int id){return id<n?id:a[id].links.front();};
                flagNode=original(obj.flag);
                goalNode=original(!g.staged && g.objectives.size()>1?obj.flag:obj.cap);
                break;
            }
            vector<int> dist(n,INT_MAX);
            Q q;
            auto seed=[&](int i){if(dist[i]){dist[i]=0;q.push({0,i});}};
            for(auto s:g.starts)
                if(s.team==blue && (!group || s.group==group))seed(s.index);
            if(q.empty() && g.staged && flagNode>=0)seed(flagNode);
            if(q.empty())for(auto s:g.starts)if(s.team==blue)seed(s.index);
            if(q.empty())continue;
            while(!q.empty()){
                const auto [cost,i]=q.top();q.pop();
                if(cost!=dist[i])continue;
                for(int j:a[i].links){
                    if(j>=n || !passable(g,i,j,blue,phase))continue;
                    int next=cost+std::max(1,int(length(a[j].pos-a[i].pos)));
                    if(next<dist[j]){dist[j]=next;q.push({next,j});}
                }
            }
            const auto onward=goalNode<0?vector<int>{}:costs(goalNode,true);
            for(int i=0;i<n;++i){
                auto& post=a[i];
                if(!(post.flags&sentry) || (post.side<0?blue!=0:post.side==blue) ||
                   (post.phase>=0 && post.phase!=phase))continue;
                float best=-huge;
                for(int j=0;j<n;++j){
                    if(dist[j]==INT_MAX || (a[j].flags&ladder) || dist[j]+80>=dist[i])continue;
                    Vec axis=a[j].pos-post.pos;
                    const float range=xy(axis);
                    if(range<172 || range>1010 || std::abs(axis.z)>.6f*range)continue;
                    float advance=dist[i]==INT_MAX?range:std::min(range,float(dist[i]-dist[j]));
                    float score=advance-.35f*std::abs(range-590.f)-.45f*std::abs(axis.z);
                    if(goalNode>=0 && dist[goalNode]<INT_MAX && onward[j]<INT_MAX)
                        score-=.35f*std::clamp(dist[j]+onward[j]-dist[goalNode],0,940);
                    axis.z=0;axis=axis*(1.f/range);
                    for(int sign:{1,-1}){
                        const float value=score+(sign>0?28.f:0.f);
                        if(value<=best)continue;
                        Vec base;
                        if(!stand(post.pos+axis*(64.f*sign),base,6) || !drySupport(base,21) ||
                           !walk(post.pos,base) || !clear(base+up(8),a[j].pos+up(8)) ||
                           !clear(base,base+axis*96))continue;
                        bool blocked=false;
                        for(const auto& box:nobuild)blocked|=box.contains(base,24,36);
                        for(const auto& s:g.starts)blocked|=length(base-a[s.index].pos)<120;
                        for(const auto& o:g.objectives)
                            blocked|=length(base-a[o.cap].pos)<115 || length(base-a[o.flag].pos)<98;
                        if(blocked)continue;
                        if(post.refill>=0 && goalNode>=0 &&
                           (length(base-a[post.refill].pos)<70 ||
                            !clear(base+up(22),a[goalNode].pos+up(22))))continue;
                        best=value;
                        post.inbound=sign*(j+1);
                    }
                }
            }
        }
    }
}
bool validName(const char *map) {
    if (!map || !*map || std::strlen(map) > 31 || std::strstr(map, ".."))
        return false;
    for (const unsigned char *x = (const unsigned char *)map; *x; x++)
        if (*x < 32 || std::strchr("/\\:*?\"<>|", *x))
            return false;
    char c = map[std::strlen(map) - 1];
    return c != ' ' && c != '.';
}
static bool absent(const char *name) {
    if (!name || !*name)
        return false;
#ifdef _WIN32
    if (GetFileAttributesA(name) != INVALID_FILE_ATTRIBUTES)
        return false;
    DWORD error = GetLastError();
    return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
#else
    struct stat s{};
    return lstat(name, &s) != 0 && errno == ENOENT;
#endif
}
bool missingBoth(const char *fwp, const char *wpt) {
    return absent(fwp) && absent(wpt);
}
// Only the private, checksummed navigation format is written here. Names ending in
// .fwp or .wpt cannot pass the output check, even from a mistaken caller.
static bool cacheName(const char *path) {
    if (!path || std::strlen(path) < 6 || std::strlen(path) > 240)
        return false;
    return !std::strcmp(path + std::strlen(path) - 5, ".vnav");
}
struct Stream {
    vector<Byte> bytes;
    size_t index = 0;
    bool ok = true;
    template <typename T> void add(T value) {
        auto p = reinterpret_cast<const Byte *>(&value);
        bytes.insert(bytes.end(), p, p + sizeof(T));
    }
    template <typename T> T read() {
        if (index + sizeof(T) > bytes.size()) {
            ok = false;
            return T{};
        }
        T value = get<T>(bytes.data() + index);
        index += sizeof(T);
        return value;
    }
};
static constexpr uint32_t magic = 0x56414e56, format = 9;
static bool readCache(const char *path, uint32_t id, Graph &g) {
    if (!cacheName(path))
        return false;
    auto fp = std::fopen(path, "rb");
    if (!fp)
        return false;
    Stream s;
    s.bytes.resize(512 * 1024);
    size_t n = std::fread(s.bytes.data(), 1, s.bytes.size(), fp);
    bool complete = std::feof(fp) != 0 && !std::ferror(fp);
    std::fclose(fp);
    if (!complete || n < 32 || get<uint32_t>(s.bytes.data() + n - 4) != fingerprint(s.bytes.data(), n - 4))
        return false;
    s.bytes.resize(n - 4);
    if (s.read<uint32_t>() != magic || s.read<uint32_t>() != format || s.read<uint32_t>() != id)
        return false;
    int count = s.read<int>(), pairs = s.read<int>(), spawns = s.read<int>(), stages = s.read<int>();
    if (count < 4 || count > 1024 || pairs < 0 || pairs > 32 || spawns < 1 || spawns > 512 || stages < 0 ||
        stages > 1 || (stages && pairs < 2))
        return false;
    Graph local;
    local.identity = id;
    local.staged = stages == 1;
    int switches=s.read<int>(), bridges=s.read<int>(), liquids=s.read<int>();
    if(switches<0||switches>1||bridges<0||bridges>96||liquids<0||liquids>256)return false;
    local.switching=switches!=0;
    for (int i = 0; i < count; i++) {
        Node a;
        a.pos = s.read<Vec>();
        a.flags = s.read<int>();
        a.phase = s.read<int>();
        a.side=s.read<int>();
        a.refill=s.read<int>();
        a.inbound=s.read<int>();
        if(a.inbound>count || a.inbound< -count)return false;
        if(a.side< -1 || a.side>1)return false;
        const int mask = 3 | teamOnly | ladder | ammo | health | armor | sniper | sentry | reverse | aim |
                         check | pipe | defend | entrance | exitPad;
        int m = s.read<int>();
        if (!s.ok || !sane(a.pos) || (a.flags & ~mask) || a.phase < -1 || a.phase >= pairs || m < 0 ||
            m >= count || ((a.flags & aim) && m))
            return false;
        for (int j = 0; j < m; ++j) {
            int dest = s.read<uint16_t>();
            if (!s.ok || dest >= count || dest == i)
                return false;
            a.links.push_back(dest);
        }
        local.nodes.push_back(std::move(a));
    }
    auto index = [&](int i) { return i >= 0 && i < count && !(local.nodes[i].flags & aim); };
    for (auto &a : local.nodes)
        for (int i : a.links)
            if (!index(i) || length(a.pos - local.nodes[i].pos) > 800)
                return false;
    for(int i=0;i<count;++i){
        const auto& node=local.nodes[i];
        if(!node.inbound)continue;
        const int j=std::abs(node.inbound)-1;
        if(!(node.flags&sentry) || j==i || local.nodes[j].flags&(aim|ladder))return false;
    }
    for(const auto& node:local.nodes)
        if(node.refill != -1 && (!(node.flags&sentry) || !index(node.refill) ||
           !(local.nodes[node.refill].flags&ammo)))return false;
    for (int i = 0; i < pairs; i++) {
        Pair p{s.read<int>(), s.read<int>(), s.read<int>(), s.read<int>()};
        if (!index(p.cap) || !index(p.flag) || p.team < 0 || p.team > 3 || p.cap == p.flag)
            return false;
        int valid=s.read<int>();
        if(valid!=0 && valid!=1)return false;
        p.reachable=valid!=0;
        local.objectives.push_back(p);
    }
    for(auto& list:local.restricted){
        int n=s.read<int>();if(n<0 || n>256)return false;
        for(int i=0;i<n;++i){
            Shield h{s.read<Vec>(),s.read<Vec>(),s.read<uint32_t>()};
            if(!sane(h.lo)||!sane(h.hi))return false;
            list.push_back(h);
        }
    }
    for (int i = 0; i < spawns; i++) {
        Spawn p{s.read<int>(), s.read<int>(), s.read<int>()};
        if (!index(p.index) || p.team < -1 || p.team > 3)
            return false;
        local.starts.push_back(p);
    }
    for(int i=0;i<bridges;i++){
        int src=s.read<int>(),dst=s.read<int>(),hop=s.read<int>();
        if(!index(src)||!index(dst)||hop<0||hop>1)return false;
        const auto& links=local.nodes[src].links;
        if(std::find(links.begin(),links.end(),dst)==links.end())return false;
        local.crossings.push_back({src,dst,hop!=0});
    }
    for(int i=0;i<liquids;i++){
        Hazard h{s.read<Vec>(),s.read<Vec>()};
        if(!sane(h.lo)||!sane(h.hi))return false;
        local.acids.push_back(h);
    }
    if (!s.ok || s.index != s.bytes.size())
        return false;
    g = std::move(local);
    return true;
}
// Stage the entire file in the same directory. A failed write, close or
// replacement must leave the previous cache intact.
template<class CanCommit>
static bool replaceCache(const char *path, const void *data, size_t size, CanCommit canCommit) {
#ifdef _WIN32
    string tmp = string(path) + "." + std::to_string(GetCurrentProcessId()) + ".tmp";
    HANDLE h = CreateFileA(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    DWORD done = 0;
    bool ok = WriteFile(h, data, DWORD(size), &done, nullptr) && done == size;
    if (CloseHandle(h) && ok && canCommit() && MoveFileExA(tmp.c_str(), path, MOVEFILE_REPLACE_EXISTING))
        return true;
    DeleteFileA(tmp.c_str());
#else
    string tmp = string(path) + ".XXXXXX";
    int fd = mkstemp(tmp.data());
    if (fd < 0)
        return false;
    bool ok = write(fd, data, size) == ssize_t(size);
    if (close(fd) == 0 && ok && canCommit() && std::rename(tmp.c_str(), path) == 0)
        return true;
    std::remove(tmp.c_str());
#endif
    return false;
}
bool writeLaunchCache(const char *path, const char *data, size_t size) {
    const size_t n = path ? std::strlen(path) : 0;
    if (n <= 7 || std::strcmp(path + n - 7, ".launch") || !size)
        return false;
    // A writable parent can allow replacement of a read-only file. Respect
    // the existing file's permissions as well, without truncating it.
    if (!absent(path)) {
        auto f = std::fopen(path, "r+b");
        if (!f || std::fclose(f))
            return false;
    }
    return replaceCache(path, data, size, [] { return true; });
}
static void writeCache(const char *path, const Graph &g, const char *fwp, const char *wpt) {
    if (!cacheName(path))
        return;
    Stream s;
    s.add(magic);
    s.add(format);
    s.add(g.identity);
    s.add(int(g.nodes.size()));
    s.add(int(g.objectives.size()));
    s.add(int(g.starts.size()));
    s.add(int(g.staged));
    s.add(int(g.switching));
    s.add(int(g.crossings.size()));
    s.add(int(g.acids.size()));
    for (auto &a : g.nodes) {
        s.add(a.pos);
        s.add(a.flags);
        s.add(a.phase);
        s.add(a.side);
        s.add(a.refill);
        s.add(a.inbound);
        s.add(int(a.links.size()));
        for (int i : a.links)
            s.add(uint16_t(i));
    }
    for (auto p : g.objectives) {
        s.add(p.team);
        s.add(p.flag);
        s.add(p.cap);
        s.add(p.group);
        s.add(int(p.reachable));
    }
    for(const auto& list:g.restricted){
        s.add(int(list.size()));
        for(const auto& h:list){s.add(h.lo);s.add(h.hi);s.add(h.swapped);}
    }
    for (auto p : g.starts) {
        s.add(p.team);
        s.add(p.group);
        s.add(p.index);
    }
    for(const auto& x:g.crossings){s.add(x.from);s.add(x.to);s.add(int(x.leap));}
    for(const auto& x:g.acids){s.add(x.lo);s.add(x.hi);}
    s.add(fingerprint(s.bytes.data(), s.bytes.size()));
    if (s.bytes.size() >= 512 * 1024 || !missingBoth(fwp, wpt))
        return;
    replaceCache(path, s.bytes.data(), s.bytes.size(), [=] { return missingBoth(fwp, wpt); });
}
Result load(const char *fwp, const char *wpt, const char *cache, const Byte *data, size_t bytes,
            Graph &out) {
    out = {};
    if (!missingBoth(fwp, wpt))
        return Result::Skipped;
    if (!data || bytes < 124 || bytes > (128u << 20) || get<int>(data) != 30)
        return Result::Failed;
    Graph g;
    bool hit = readCache(cache, fingerprint(data, bytes), g);
    if(hit){
        auto legs=readRelay(data,bytes,&g.rooms,&g.switches);
        if(g.staged && legs.size()==g.objectives.size())g.relay=std::move(legs);
    }
    if (!hit) {
        if (!build(data, bytes, g))
            return Result::Failed;
        writeCache(cache, g, fwp, wpt);
    }
    if (!missingBoth(fwp, wpt))
        return Result::Skipped;
    out = std::move(g);
    return hit ? Result::Cached : Result::Generated;
}
} // namespace vulpine
