// SPDX-License-Identifier: GPL-2.0-or-later
// Vulpine 1.0.1, 2026-12-20. Pick separate posts for the two sides.
// A firing post remains traversable even when reserved for the other side.
struct Task {
    int kind;
    bool forward;
};
for (auto task : {Task{sentry, false}, Task{sniper, false}, Task{sentry, true}, Task{sniper, true},
                  Task{pipe, false}, Task{defend, false}, 
                  Task{sentry, false}, Task{sniper, true}, Task{sniper, false}, Task{sentry, true},
                  Task{sentry, false}, Task{entrance, true}, Task{entrance, false},
                  Task{exitPad, true}, Task{exitPad, false}}) {
    int role = task.kind;
    bool aimed = role == sniper || role == sentry;
    int team = split && (aimed || role == entrance || role == exitPad) ? (task.forward ? job.team : 1 - job.team) : -1;
    int best = -1;
    bool turn = false;
    float score = huge;
    Vec look{};
    for (int i = 0; i < n; i++) {
        if (c[i] == INT_MAX || f[i] == INT_MAX || !useful(i) || (team >= 0 && !reach[team][i])) continue;
        Vec p = a[i].pos;
        float want = role == exitPad    ? .5f
                     : role == entrance ? .04f
                     : role == sniper   ? (task.forward ? .32f : .76f)
                     : role == sentry   ? (task.forward ? .34f : .80f)
                                        : .95f;
        float over = f[i] + c[i] - f[cap];
        float cost = std::abs(f[i] - want * f[cap]) + .68f * over;
        if (role == sentry && !task.forward) cost = .36f * cost + std::abs(c[i] - 620);
        if (role == pipe || role == defend)
            cost = .35f * cost + std::abs(c[i] - (role == pipe ? 247 : 360));
        if (role!=entrance && cost > score + 1060) continue;
        int sides = 0;
        for (Vec r : {Vec{96, 0}, Vec{-96, 0}, Vec{0, 96}, Vec{0, -96}})
            sides += !clear(p, p + r);
        Vec dir = a[cap].pos - p;
        if (role == exitPad || role == entrance) {
            // Score the actual 64-unit projection from the Engineer,
            // including room for a player to step off the teleporter.
            if (role == entrance) {
                float nearest=huge;
                for (auto s:g.starts)
                    if ((team<0 || s.team==team || s.team<0) && (!g.staged || s.group==job.group))
                        nearest=std::min(nearest,length(a[s.index].pos-p));
                cost=nearest<huge?nearest+.18f*over:float(task.forward?f[i]:c[i]);
            } else {
                if (f[i] < .25f*f[cap] || c[i] < .25f*f[cap])continue;
                cost-=std::min(sides,2)*83;
            }
            if(cost>score+230 || !drySupport(p,15)) continue;
            float bestPad=huge;
            for(Vec axis:{Vec{1,0},Vec{-1,0},Vec{0,1},Vec{0,-1},
                          Vec{.707107f,.707107f},Vec{-.707107f,.707107f},
                          Vec{.707107f,-.707107f},Vec{-.707107f,-.707107f}}){
                Vec base;
                if(!stand(p+axis*64,base,5) || !drySupport(base,20) || !walk(p,base))continue;
                bool blocked=false;
                for(const auto& box:nobuild)blocked|=box.contains(base,24,36);
                for(const auto& spawn:g.starts)blocked|=length(base-a[spawn.index].pos)<120;
                if(blocked)continue;
                float value=0;
                if(role==exitPad){
                    const Vec low=base-Vec{0,0,22};
                    for(int j:{flag,cap})if(clear(a[j].pos+Vec{0,0,25},low))value+=350;
                    for(Vec s:{Vec{130,0},Vec{-130,0},Vec{0,130},Vec{0,-130}})
                        if(!clear(low,low+s))value-=45;
                }
                if(value<bestPad){bestPad=value;dir=axis;}
            }
            if(bestPad==huge)continue;
            cost+=bestPad;
        }
        bool rotate = false;
        if (aimed || role == pipe) {
            float bestSight = -huge;
            if (aimed && !drySupport(p, 16)) continue;
            for (int j = 0; j < n; ++j) {
                if (c[j] == INT_MAX || f[j] == INT_MAX || a[j].flags & ladder) continue;
                Vec s = a[j].pos - p;
                float l = xy(s);
                if (l < (role == sniper ? 395 : 96) || l > (role == sniper ? 2300
                                                            : role == pipe ? 525
                                                                           : 945))
                    continue;
                float advance = task.forward ? float(c[i] - c[j]) : float(f[i] - f[j]);
                if (aimed && (advance < 84 || std::abs(s.z) > .65f * l)) continue;
                float v = (role == pipe ? -float(c[j]) : l * .58f) - .25f * (c[j] + f[j] - f[cap]);
                if (role == sniper) v += std::clamp(-s.z, -130.f, 220.f);
                if (v > bestSight && clear(p, a[j].pos)) {
                    bestSight = v;
                    dir = s;
                }
            }
            if (bestSight == -huge) continue;
            if (role == sentry) {
                // TFC initially points back at the builder. Prefer a
                // protected builder, but allow building from the other
                // side when only that stance has space for the base.
                dir.z = 0;
                bool ok = false;
                for (int sign : {1, -1}) {
                    Vec q = p + dir * (float(sign) * 64 / xy(dir)), base;
                    if (!stand(q, base, 6) || !drySupport(base, 21) || !walk(p, base) ||
                        !clear(base, p + dir) || !clear(base, base + dir * (100 / xy(dir))))
                        continue;
                    bool blocked = false;
                    for (const auto &box : nobuild)
                        blocked |= box.contains(base, 22, 36);
                    for (auto j : g.objectives)
                        blocked |= length(base - a[j.cap].pos) < 115;
                    if (blocked) continue;
                    rotate = sign == 1;
                    dir = dir * float(sign);
                    if (!rotate) cost += 42;
                    ok = true;
                    break;
                }
                if (!ok) continue;
                cost -= 90 * sides + .13f * bestSight;
            }
            if (role == sniper) cost -= .58f * bestSight + std::clamp(-dir.z, -120.f, 190.f) + sides * 38;
        }
        if (cost < score) {
            score = cost;
            best = i;
            look = dir;
            turn = rotate;
        }
    }
    addRole(best, role | (turn ? reverse : 0), look, stage, team);
}

// Keep several independent angles on the objective. A reserved spot,
// failed placement, or destroyed gun should not cost the team the only
// nearby source of metal. Never turn a generic ammo tag into a cell bag.
if (split && a.size() < markerLimit) {
    const int side = 1 - job.team;
    // The defended location in CTF is the enemy's pickup, not their cap.
    const int protect = !g.staged && g.objectives.size() > 1 ? flag : cap;
    const Vec target = a[protect].pos;
    struct Defence {int id=-1, bag=-1; float cost=huge; Vec base{}, look{}; bool turn=false;};
    vector<Defence> options(n);
    for (const auto &s : supplies) {
        const int bag = remap[s.index];
        if (bag < 0 || !reach[side][bag] || (s.team >= 0 && s.team != side) ||
            length(target - a[bag].pos) > 1350) continue;
        // Check both directions. A bag at the bottom of a one-way drop
        // cannot sustain a sentry on the ledge above it.
        auto there = costs(bag, true), back = costs(bag);
        for (int i = 0; i < n; ++i) {
            if (!reach[side][i] || there[i] > 1450 || back[i] > 1450 || !useful(i,96)) continue;
            const Vec p = a[i].pos;
            Vec axis = target - p;
            axis.z = 0;
            if (xy(axis) < 170 || xy(axis) > 780 || std::abs(target.z - p.z) > .50f * xy(axis) ||
                !drySupport(p, 16)) continue;
            axis = axis * (1.f / xy(axis));
            const Vec across{-axis.y, axis.x, 0};
            // A small change in stance direction can keep the projected
            // base off a railing, even when the anchor is on dry ground.
            for(float yaw:{0.f,-.245f,.245f})for (int sign : {1,-1}) {
                const Vec heading=axis*std::cos(yaw)+across*std::sin(yaw);
                Vec base;
                if (!stand(p + heading * (64.f * sign), base, 6)) continue;
                const float distance = length(target - base), supply = length(s.pos - base);
                if (distance < 122 || distance > 700 || supply < 70 || supply > 1100 ||
                    !drySupport(base, 22) || !walk(p,base)) continue;
                bool blocked = false;
                for (const auto &box : nobuild) blocked |= box.contains(base, 24, 36);
                for (auto obj : g.objectives)
                    blocked |= length(base - a[obj.cap].pos) < 115 || length(base - a[obj.flag].pos) < 98;
                for (const auto &spawn : g.starts) blocked |= length(a[spawn.index].pos - base) < 130;
                // The compiler traces a 72-unit hull. Raise it off the
                // ground to clear the lip of the cap. The live gun origin
                // gets a separate ray test before selection and building.
                const Vec eye = base + up(22), center = target + up(22);
                if (blocked || !clear(eye, center)) continue;
                int flanks = 0;
                for (int wing : {-1,1}) flanks += clear(eye, center + across * (32.f * wing));
                if (!flanks) continue;
                const bool local=supply<=385 && distance<=550 && there[i]<=480 && back[i]<=480;
                const float cost = (local?0.f:1500.f) + .30f*(there[i]+back[i]) + .78f*supply +
                            .94f*std::abs(distance-285.f) + (sign<0?28.f:0.f) - flanks*65.f + std::abs(yaw)*200;
                if(cost<options[i].cost)
                    options[i]={i,bag,cost,base,heading*float(sign),sign==1};
            }
        }
    }
    std::sort(options.begin(),options.end(),[](const Defence& x,const Defence& y){
        return x.cost==y.cost?x.id<y.id:x.cost<y.cost;
    });
    vector<int> guns;
    for(const auto& s:options){
        if(s.id<0 || guns.size()>=3 || a.size()>=markerLimit)break;
        if(!useful(s.id,96) || std::any_of(guns.begin(),guns.end(),[&](int i){
            return length(options[i].base-s.base)<148 || length(a[i].pos-a[s.id].pos)<155;
        }))continue;
        // Store an actual look vector. A normalized float just below
        // one unit in length would invoke addRole's default east aim.
        addRole(s.id,sentry | (s.turn?reverse:0),s.look*64.f,stage,side);
        a[s.id].refill=s.bag;
        guns.push_back(s.id);
    }
}
