// SPDX-License-Identifier: GPL-2.0-or-later
// Vulpine 1.0.1, 2026-12-20. Part of the offline standing-hull compiler.
// The endpoints are ordinary dry ground. A gap is an edge, not a jump
// tag on a node that a bot might also pass from an unrelated direction.
bool drySupport(Vec p, int radius) {
    for (Vec offset : {Vec{1, 0}, Vec{-1, 0}, Vec{0, 1}, Vec{0, -1}}) {
        Vec q;
        if (!stand(p + offset * float(radius), q, 13.f)) return false;
    }
    return true;
}
bool flight(Vec a, Vec b, bool leap) {
    const Vec d = b - a;
    const float dist = xy(d);
    if (dist < 26 || dist > 148 || d.z > 40 || d.z < -682) return false;
    if (d.z < -305) {
        // Only allow tall descents through an actual water break.
        bool wet = false;
        for (auto &m : water)
            wet |= m.overlapsXY(b) && m.hi.z <= b.z + 12 && m.hi.z >= b.z - 38;
        if (!wet) return false;
    }
    float lift = leap ? 264.f : 0.f;
    if (!leap && d.z > -19) return false;
    float time = (lift + std::sqrt(lift * lift - 1600.f * d.z)) / 800.f;
    // Walk off a ledge before falling. A hop starts at the takeoff mark.
    float run = leap ? 0.f : std::min(40.f, dist * .46f);
    if ((dist - run) > time * 215.f) return false;
    Vec from = a + (Vec{d.x, d.y, 0} * (run / dist)), prev = from;
    if (!clear(a, from)) return false;
    for (int i = 1; i <= 16; ++i) {
        float f = i / 16.f, t = time * f;
        Vec next = from + (b - from) * f;
        next.z = from.z + lift * t - 400 * t * t;
        if (i == 16) next = b;
        if (!clear(prev, next) || !safe(next)) return false;
        prev = next;
    }
    return true;
}
void findGaps() {
    const int n = int(grid.size());
    if (!n || jobs.empty()) return;
    vector<int> part(n, -1), size(n);
    for (int i = 0; i < n; i++)
        if (part[i] < 0) {
            vector<int> q{i};
            part[i] = i;
            for (size_t j = 0; j < q.size(); j++)
                for (int k : grid[q[j]].links)
                    if (part[k] < 0) {
                        part[k] = i;
                        q.push_back(k);
                    }
            size[i] = int(q.size());
        }
    vector<bool> important(n);
    for (const auto &j : jobs)
        important[part[j.flag]] = important[part[j.cap]] = true;
    for (auto s : starts)
        important[part[s.index]] = true;
    // Sample only neighboring islands. Keep successful, short and
    // supported landings. Do not add random shortcuts between walk paths.
    struct Choice {
        int a = -1, b = -1;
        float score = huge;
        bool leap = false;
    };
    std::map<std::pair<int, int>, Choice> best;
    std::map<std::pair<int, int>, vector<int>> buckets;
    vector<int> support(n, -1);
    auto dry = [&](int i) {
        if (support[i] < 0) support[i] = drySupport(grid[i].pos, 14);
        return support[i] != 0;
    };
    int budgetPairs = 0;
    auto test = [&](int i, int j) {
        Vec a = grid[i].pos, b = grid[j].pos, d = b - a;
        if (d.z > 40 || d.z < -682 || xy(d) > 148 || xy(d) < 26 ||
            (!important[part[i]] && !important[part[j]]))
            return;
        if (!important[part[i]] && size[part[i]] < 16) return;
        if (!important[part[j]] && size[part[j]] < 16) return;
        if (!dry(i) || !dry(j)) return;
        auto key = std::make_pair(part[i], part[j]);
        auto &prior = best[key];
        float value = std::fabs(xy(d) - 98.f) + .7f * std::fabs(d.z);
        // Prefer lining up directly with the pad and landing toward the
        // middle, away from the outer lip.
        for (auto job : jobs) {
            if (part[job.cap] == part[j]) value += .45f * xy(b - grid[job.cap].pos);
            if (part[job.cap] == part[i]) value += .32f * xy(a - grid[job.cap].pos);
        }
        if (value >= prior.score || !clear(a, a) || !clear(b, b)) return;
        bool hop = d.z >= -30 || !flight(a, b, false);
        if (hop && !flight(a, b, true)) return;
        if (!walk(a, b)) prior = {i, j, value, hop};
    };
    for (int i = 0; i < n && !failed; i++) {
        // A real, narrow scoring island may have only its center pin.
        // Keep the dry support, hull, and launch checks for both ends.
        if ((size[part[i]] < 3 && !important[part[i]]) || grid[i].flags & ladder) continue;
        Vec p = grid[i].pos;
        int x = int(std::floor(p.x / 152)), y = int(std::floor(p.y / 152));
        for (int u = x - 1; u <= x + 1; u++)
            for (int v = y - 1; v <= y + 1; v++) {
                auto it = buckets.find({u, v});
                if (it == buckets.end()) continue;
                for (int j : it->second) {
                    if (++budgetPairs > 6500000 || best.size() > 4096) return;
                    if (part[i] != part[j]) {
                        test(i, j);
                        test(j, i);
                    }
                }
            }
        buckets[{x, y}].push_back(i);
    }
    for (auto &item : best) {
        auto x = item.second;
        if (x.a < 0 || bridges.size() >= 96) continue;
        // No routes onto a stranded roof, or out of a pocket which
        // cannot be reached by any class.
        bool lead = important[part[x.a]], exit = important[part[x.b]];
        if (!lead || !exit)
            for (const auto &it : best) {
                if (it.second.a < 0) continue;
                if (it.first.second == part[x.a] && important[it.first.first]) lead = true;
                if (it.first.first == part[x.b] && important[it.first.second]) exit = true;
            }
        if (!lead || !exit) continue;
        bridges.push_back({x.a, x.b, x.leap});
#ifdef VULPINE_STATS
        auto a = grid[x.a].pos, b = grid[x.b].pos;
        std::fprintf(stderr, "%s %d->%d (%.0f %.0f %.0f)-(%.0f %.0f %.0f)\n", x.leap ? "jump" : "drop",
                     item.first.first, item.first.second, a.x, a.y, a.z, b.x, b.y, b.z);
#endif
    }
}
