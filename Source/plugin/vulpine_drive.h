// SPDX-License-Identifier: GPL-2.0-or-later
// Vulpine 1.0.1, 2026-12-20. Included inside vulpine::ai.
// Route-specific movement. No input is injected at unrelated waypoints.
struct Turn {
    edict_t *player = nullptr;
    unsigned graph = 0;
    float spawn = 0, tick = -1, begin = -1, takeoff = -1, progress = 0, best = 1e6f;
    int src = -1, dst = -1, crossing = 0;
    bool corner = false, airborne = false, release = false;
    enum { Evaluate, BackUp, Approach } runway = Evaluate;
    Vector detour{0, 0, 0};
    float until = -1;
};
inline Turn turns[32]{};
inline bool turning(const Turn &t, const bot_t *b) {
    return t.player == b->pEdict && t.graph == vulpineGraphRevision && t.spawn == b->last_spawn_time &&
           b->f_think_time >= t.tick &&
           (b->f_think_time - t.tick < .15f ||
            (t.crossing && t.takeoff >= 0 && b->f_think_time - t.takeoff < 1.65f));
}
inline void directSpeed(bot_t *b, Vector wish) {
    auto &v = b->pEdict->v;
    const float yaw = v.v_angle.y * .01745329252f;
    v.button &= ~(IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT | IN_JUMP);
    b->f_move_speed = wish.x * std::cos(yaw) + wish.y * std::sin(yaw);
    b->f_side_speed = wish.x * std::sin(yaw) - wish.y * std::cos(yaw);
    b->f_bunnyHopTime = b->f_think_time + .25f;
}
#include "vulpine_ladders.h"
// A runner can fly above a marker's touch sphere and land past it.
// Accept a nearby ordinary node only along its outgoing edge, with
// dry floor and an unobstructed walk to the next stretch of the route.
inline bool throughMarker(bot_t* b,int next){
    const int id=b->current_wp;
    const auto& v=b->pEdict->v;
    if(!indexOK(id) || !indexOK(next) || id==next || id==b->goto_wp ||
       id==b->branch_waypoint || v.waterlevel || v.movetype==MOVETYPE_FLY ||
       !WaypointAvailable(next,b->current_team))return false;
    constexpr int special=W_FL_LADDER|W_FL_JUMP|W_FL_TFC_JUMP|W_FL_CROUCH|W_FL_LIFT|
                          W_FL_WALK|W_FL_PATHCHECK|W_FL_AIMING|W_FL_DELETED;
    if((waypoints[id].flags|waypoints[next].flags)&special ||
       (waypoints[id].flags&(W_FL_TFC_FLAG|W_FL_TFC_FLAG_GOAL|W_FL_TFC_DETPACK_CLEAR|W_FL_TFC_DETPACK_SEAL)) ||
       (VulpineAutomatic() && VulpineCross(id,next)))return false;
    const Vector mark=waypoints[id].origin, end=waypoints[next].origin;
    Vector travel=v.velocity, offset=v.origin-mark, leg=end-mark;
    if(std::fabs(offset.z)>(v.flags&FL_ONGROUND?18.f:62.f) ||
       offset.Length2D()>87.f || travel.Length2D()<155.f ||
       leg.Length2D()<1 || std::fabs(leg.z)>.34f*leg.Length2D())return false;
    travel.z=leg.z=offset.z=0;
    const auto dir=leg.Normalize();
    const float ahead=DotProduct(offset,dir);
    if(ahead< -38 || ahead>72 || (offset-dir*ahead).Length2D()>42 ||
       DotProduct(travel.Normalize(),dir)<.76f)return false;
    const auto here=mark+offset;
    const auto check=mark+(end-mark)*std::min(1.f,(std::max(0.f,ahead)+76)/leg.Length2D());
    if(DotProduct(check-here,dir)<1.f || !floorAt(b,here) ||
       VulpineHazard(here-Vector(0,0,36)))return false;
    return walkway(b,here,check);
}
// On generated paths the sweep is valid *from* the turn node. Cutting
// the last fifty units of a bend can put a player hull inside a corner.
inline bool turnRequest(bot_t *b, int next, float &radius) {
    if(VulpineAutomatic() && requestRungs(b,next))return true;
    const int id = b->current_wp;
    if (!VulpineAutomatic() || !indexOK(id) || !indexOK(next) || id == next ||
        (waypoints[id].flags | waypoints[next].flags) & W_FL_LADDER)
        return false;
    auto &t = turns[b - bots];
    const auto &v = b->pEdict->v;
    const float now = b->f_think_time;
    if (!turning(t, b) || t.src != id || t.dst != next) {
        if (turning(t, b) && t.airborne) return true;
        t = {};
        t.player = b->pEdict;
        t.graph = vulpineGraphRevision;
        t.spawn = b->last_spawn_time;
        t.src = id;
        t.dst = next;
        t.progress = now;
        t.crossing = VulpineCross(id, next);
    }
    t.tick = now;
    Vector here = standing(v), a = waypoints[id].origin, z = waypoints[next].origin;
    Vector leg = a - here, exit = z - a;
    float length = leg.Length();
    if (length + 3 < t.best) {
        t.best = length;
        t.progress = now;
    }
    if (t.crossing) {
        if (length < 86 && std::fabs(leg.z) < 20 && t.begin < 0 && (v.flags & FL_ONGROUND)) t.begin = now;
        if (t.begin >= 0) {
            if (now - t.begin > 3.6f) {
                VulpineBlocked(id, next, b->current_team, now);
                t = {};
                b->current_wp = -1;
            }
            return true;
        }
        radius = 12;
        return false;
    }
    t.corner = false;
    if (length < 112 && std::fabs(leg.z) < 25 && (v.flags & FL_ONGROUND)) {
        TraceResult tr{};
        Vector lift(0, 0, 8);
        g_engfuncs.pfnTraceHull(here + lift, z + lift, 1, 1, b->pEdict, &tr);
        t.corner = tr.fStartSolid || tr.flFraction < .999f ||
                   (length > 10 && DotProduct(leg.Normalize(), exit.Normalize()) < .64f);
        // A node already behind the player can look like a U-turn.
        // Keep the tighter radius for a real blocked or angled corner.
        if (t.corner && length < 88 && DotProduct(leg, exit)<0 && throughMarker(b,next))
            t.corner = false;
        if (t.corner) radius = 11;
    }
    return false;
}
// Reserve only the next marked crossing on the Engineer's real route.
// The movement pass runs driveTurn once, after normal job selection.
// Do not yield halfway across to local placement or a previous corner.
inline bool serviceCrossing(bot_t* b,int access){
    if(!VulpineAutomatic() || !indexOK(access))return false;
    auto& t=turns[b-bots];
    const auto& v=b->pEdict->v;
    const int at=b->current_wp;
    const float now=b->f_think_time;
    if(t.crossing && t.takeoff>=0 && now-t.takeoff<1.65f && turning(t,b) && indexOK(t.dst) &&
       (t.airborne || !(v.flags&FL_ONGROUND) || now-t.takeoff<.20f)){
        t.tick=now;return true;
    }
    if(!indexOK(at) || at==access || !(v.flags&FL_ONGROUND) || v.waterlevel ||
       v.movetype==MOVETYPE_FLY || (standing(v)-waypoints[at].origin).Length()>85)return false;
    const int next=WaypointRouteFromTo(at,access,b->current_team);
    if(!indexOK(next) || !VulpineCross(at,next) || !WaypointAvailable(next,b->current_team) ||
       !firingWalk(b,standing(v),waypoints[at].origin))return false;
    float radius=12;
    if(!turnRequest(b,next,radius))return false;
    b->goto_wp=access;b->branch_waypoint=-1;b->f_pause_time=b->f_duck_time=0;
    b->f_current_wp_deadline=now+BOT_WP_DEADLINE;b->f_bunnyHopTime=now+.32f;
    b->f_dontEvadeTime=now+.25f; b->f_side_route_time=now+1;
    b->pEdict->v.button&=~(IN_DUCK|IN_ATTACK|IN_ATTACK2|IN_JUMP);
    BotSetFacing(b,waypoints[next].origin+v.view_ofs);
    return true;
}
inline bool dryStep(const bot_t *b, Vector p) {
    return !VulpineHazard(p - Vector(0, 0, 36)) && floorAt(b, p);
}
inline bool driveTurn(bot_t *b) {
    if (!VulpineAutomatic()) return false;
    auto &t = turns[b - bots];
    auto &v = b->pEdict->v;
    if (!turning(t, b) || !indexOK(t.src) || !indexOK(t.dst) || v.movetype == MOVETYPE_FLY ||
        v.waterlevel > 1 || v.health <= 0)
        return false;
    float now = b->f_think_time;
    Vector here = standing(v), a = waypoints[t.src].origin, z = waypoints[t.dst].origin;
    Vector d = a - here;
    d.z = 0;
    float dist = d.Length2D();
    bool ground = v.flags & FL_ONGROUND;
    if (t.crossing && t.begin >= 0) {
        Vector flat = z - a;
        flat.z = 0;
        Vector axis = flat.Normalize(), left = z - here;
        left.z = 0;
        Vector vel = v.velocity;
        vel.z = 0;
        const float along = DotProduct(vel, axis);
        float span = flat.Length2D();
        const float lift = t.crossing == 1 ? 264.f : 0.f;
        const float airTime = (lift + std::sqrt(std::max(0.f, lift * lift - 1600.f * (z.z - a.z)))) / 800.f;
        float speed = std::clamp((span - (lift ? 0.f : 32.f)) / std::max(.22f, airTime), 65.f, 230.f);
        if (!ground && t.takeoff >= 0) {
            t.airborne = true;
            t.release = false;
        }
        if (t.airborne && ground) {
            if (std::fabs(here.z - z.z) < 23 && left.Length2D() < 74 && dryStep(b, here)) {
                b->current_wp = t.dst;
                b->f_current_wp_deadline = now + BOT_WP_DEADLINE;
                directSpeed(b, left.Normalize() * std::min(100.f, left.Length2D() * 4.f));
            } else {
                VulpineBlocked(t.src, t.dst, b->current_team, now);
                b->current_wp = -1;
            }
            t = {};
            return true;
        }
        if (t.airborne) {
            // A full reverse command for a few units of predicted overshoot
            // strands the player over the trench. Coast through small errors
            // and make corrections proportional to the remaining miss.
            float remaining = std::max(.035f, airTime - (now - t.takeoff));
            Vector error = left - vel * remaining;
            Vector fix = error * (1.f / std::max(.14f, remaining));
            directSpeed(b, error.Length2D() > 8 ? fix.Normalize() * std::min(fix.Length2D(), 95.f)
                                                : Vector(0, 0, 0));
            return true;
        }
        if (!ground || v.waterlevel || std::fabs(here.z - a.z) > 19) return false;
        b->f_pause_time = 0;
        if (t.takeoff >= 0 && now - t.takeoff > .22f && lift) t.takeoff = -1;
        if (!lift && t.takeoff >= 0) {
            directSpeed(b, axis * speed);
            return true;
        }
        float forward = DotProduct(d, axis);
        Vector lateral = d - axis * forward;
        // A generated takeoff can sit exactly on the dry lip. If there
        // is no runway ahead, get moving on the approach side instead.
        if(lift && t.runway==Turn::Evaluate && forward<15 && along<speed-31 && dist<30){
            Vector floor,n;
            if(!terrain(b,a+axis*12.f,floor,n) &&
               terrain(b,a-axis*21.f,floor,n) && firingWalk(b,here,floor))
                t.runway=Turn::BackUp;
        }
        if(t.runway==Turn::BackUp){
            if(forward<15){
                directSpeed(b,lateral*6.f-axis*86.f);
                return true;
            }
            t.runway=Turn::Approach;
        }
        bool onMark = dist <= (lift?24.f:15.f) && forward>=-15 && lateral.Length2D() < 10;
        bool aligned = onMark && (vel - axis * along).Length2D() < 44.f && along < speed + 38.f;
        if (!aligned) {
            Vector aim = d;
            if (dist < 17 && along > speed + 38.f) aim = -vel;
            directSpeed(b, aim.Normalize() * std::clamp(dist * 6.f, 45.f, 195.f));
            return true;
        }
        // Recheck the takeoff at run time so a closed gate can never be
        // treated as open merely because it is movable in the BSP.
        // A single chord through a rising arc would collide with the
        // far lip on uphill jumps. Trace the same arc used by flight().
        Vector start = here;
        if (!lift) start = start + axis * std::min(40.f, span * .46f);
        Vector prev = here;
        bool blocked = false;
        for (int k = lift ? 1 : 0; k <= 16; k++) {
            float frac = k / 16.f, dt = airTime * frac;
            Vector q = start + (z - start) * frac;
            q.z = k == 16 ? z.z : start.z + lift * dt - 400 * dt * dt;
            TraceResult gate{};
            g_engfuncs.pfnTraceHull(prev, q, 1, 1, b->pEdict, &gate);
            if (gate.fStartSolid || gate.fAllSolid || gate.flFraction < .999f) {
                blocked = true;
                break;
            }
            prev = q;
        }
        if (blocked || !dryStep(b, z)) {
            directSpeed(b, Vector(0, 0, 0));
            return true;
        }
        // Measure the actual run-up. Even a short crossing can come up
        // short if jump is pressed while the player is still accelerating.
        const float miss=(left-vel*airTime).Length2D();
        Vector wish=lift ? left*(1.f/airTime) : axis*speed+lateral*4.f;
        if(lift && (along>speed+20.f || (vel-axis*along).Length2D()>24.f))
            wish=wish+(wish-vel)*.75f;
        directSpeed(b,wish);
        if (t.release) {
            t.release = false;
            return true;
        }
        if (t.takeoff < 0 && (!lift || (miss<18.f && !(v.oldbuttons&IN_JUMP)))) {
            if (lift) {
                v.button |= IN_JUMP;
                t.release = true;
            }
            t.takeoff = now;
        }
        return true;
    }
    if (!ground || b->current_wp != t.src || v.waterlevel || std::fabs(here.z - a.z) > 38 ||
        b->f_pause_time > now || b->f_move_speed * b->f_move_speed + b->f_side_speed * b->f_side_speed < 25)
        return false;
    // A stall just before a corner is often a blocked diagonal. Find
    // the nearer clear shoulder before penalizing the graph link.
    if (t.until > now && (t.detour - here).Length() > 8 && walkway(b, here, t.detour)) {
        directSpeed(b, (t.detour - here).Normalize() * 145);
        return true;
    }
    if (now - t.progress > .4f && dist > 14 && dist < 210 && t.until <= now) {
        Vector dir = d.Normalize(), side(-dir.y, dir.x, 0);
        for (float k : {32.f, -32.f, 54.f, -54.f}) {
            Vector q = here + side * k - dir * 6;
            if (!dryStep(b, q) || !walkway(b, here, q) || !firingWalk(b, q, a)) continue;
            t.detour = q;
            t.until = now + .42f;
            t.progress = now;
            directSpeed(b, (q - here).Normalize() * 148);
            return true;
        }
    }
    if (t.corner && dist > 3 && dist < 112 && firingWalk(b, here, a)) {
        directSpeed(b, d.Normalize() * std::clamp(dist * 4.5f, 66.f, 213.f));
        return true;
    }
    return false;
}

// Test the actual command in world space, including momentum and the
// two shoulders. A floor between the player and liquid is a safe crossing.
// Normal water remains traversable. On an authored dry route a deep
// drop off a bank is an unintended shortcut. Preserve deliberate swims,
// shallow fords, ladder exits and paths supported by a dry deck.
inline bool exposedAcid(const bot_t* b,Vector foot,bool bank=false){
    float water=0;
    if(!VulpineBasin(foot,0,300,water)){
        if(!bank || !VulpineBasin(foot,0,300,water,true) || foot.z-water<26.f)return false;
    }
    TraceResult t{};
    UTIL_TraceLine(foot+Vector(0,0,17),Vector(foot.x,foot.y,water-1),ignore_monsters,b->pEdict,&t);
    return !t.fStartSolid && !t.fAllSolid && t.flFraction>=1.f;
}
inline bool avoidBasin(bot_t* b){
    auto& v=b->pEdict->v;
    if(v.movetype==MOVETYPE_FLY || v.waterlevel || !(v.flags&FL_ONGROUND))return false;
    auto& turn=turns[b-bots];
    if(turning(turn,b) && turn.crossing)return false;
    const auto at=standing(v),foot=at-Vector(0,0,36);
    const float yaw=v.v_angle.y*.01745329252f;
    const Vector f(std::cos(yaw),std::sin(yaw),0),right(f.y,-f.x,0);
    Vector wish=f*b->f_move_speed+right*b->f_side_speed;
    Vector vel(v.velocity.x,v.velocity.y,0);
    const float speed=vel.Length2D(),run=wish.Length2D();
    if(speed<8 && run<8)return false;
    const float step=moveSeconds[b-bots];
    const float stop=std::clamp(18.f+std::max(speed*.145f,step*std::max(run,speed)),29.f,146.f);
    const bool hop=v.button&IN_JUMP;
    const float ahead=hop?std::max(stop,std::min(360.f,.67f*std::max(speed,run))):stop;
    float top=0;
    bool bank=VulpineBasin(foot,ahead+13,300,top,true) && foot.z>=top+26;
    if(bank){
        int next=b->current_wp;
        int dest=indexOK(b->branch_waypoint)?b->branch_waypoint:b->goto_wp;
        auto wet=[&](int i){
            if(!indexOK(i))return false;
            const Vector p=waypoints[i].origin;
            float level=0;
            return VulpineBasin(p,0,64,level,true) && p.z<level+42.f;
        };
        if(wet(next) || wet(dest) ||
           (indexOK(next) && indexOK(dest) && wet(WaypointRouteFromTo(next,dest,b->current_team))))bank=false;
    }
    if(!bank && !VulpineBasin(foot,ahead+13,300,top))return false;
    auto risk=[&](Vector dir,float dist){
        if(dir.Length2D()<1)return false;
        dir=dir.Normalize();
        const Vector side(-dir.y*11,dir.x*11,0);
        for(float k=0;k<dist;k+=10){
            Vector p=foot+dir*std::min(dist,k+10);
            if(exposedAcid(b,p,bank) || exposedAcid(b,p+side,bank) || exposedAcid(b,p-side,bank))return true;
        }
        return false;
    };
    Vector flow=vel+wish*.60f;
    bool brake=speed>32 && risk(vel,stop);
    if(!brake && !risk(flow,stop) && !risk(wish,stop)){
        if(!hop || (!risk(flow,ahead) && !risk(wish,ahead)))return false;
        v.button&=~IN_JUMP;b->f_bunnyHopTime=b->f_think_time+.3f;return true;
    }
    // Counter a slide first. Otherwise steer along the nearest safe tangent
    // toward the next route node, without changing combat aim.
    Vector axis=brake?vel:run>8?wish:flow;
    if(axis.Length2D()<1){directSpeed(b,Vector(0,0,0));return true;}
    axis=axis.Normalize();
    Vector side(-axis.y,axis.x,0);
    if(indexOK(b->current_wp) && DotProduct(waypoints[b->current_wp].origin-at,side)<0)side=-side;
    for(Vector d:{side,-side,-axis}){
        Vector correction=(d-axis*(brake?1.45f:.36f)).Normalize();
        if(risk(correction,44) || !walkway(b,at,at+correction*44))continue;
        directSpeed(b,correction*std::min(b->f_max_speed,brake?310.f:164.f));
        return true;
    }
    directSpeed(b,brake?-axis*std::min(speed,240.f):Vector(0,0,0));return true;
}

// Prevent unplanned strafes, evasions and bunny hops off dry ground.
// The crossing controller owns deliberate jumps over the same volumes.
inline bool avoidSlime(bot_t *b) {
    auto &v = b->pEdict->v;
    if (!VulpineAutomatic() || !(v.flags & FL_ONGROUND) || v.movetype == MOVETYPE_FLY || v.waterlevel > 1)
        return false;
    const float yaw = v.v_angle.y * .01745329252f;
    Vector wish(b->f_move_speed * std::cos(yaw) + b->f_side_speed * std::sin(yaw),
                b->f_move_speed * std::sin(yaw) - b->f_side_speed * std::cos(yaw), 0);
    Vector vel = v.velocity;
    vel.z = 0;
    Vector along = wish + vel;
    if (along.Length2D() < 15) return false;
    Vector dir = along.Normalize(), here = standing(v);
    const float stop = std::clamp(vel.Length2D() * .16f + 16.f, 30.f, 82.f);
    const float horizon = (v.button & IN_JUMP) ? std::max(stop, vel.Length2D() * .65f) : stop;
    for (float d = 12; d <= horizon + 6; d += 12) {
        Vector q = here + dir * d;
        if ((!VulpineHazard(q - Vector(0, 0, 36)) && !VulpineHazard(q - Vector(0, 0, 72))) || dryStep(b, q))
            continue;
        v.button &= ~IN_JUMP;
        b->f_bunnyHopTime = b->f_think_time + .3f;
        if (d > stop) return true;
        if (indexOK(b->current_wp)) {
            auto point = waypoints[b->current_wp].origin;
            if ((point - here).Length2D() > 6 && (point - here).Length() < 164 && dryStep(b, point) &&
                firingWalk(b, here, point)) {
                directSpeed(b, (point - here).Normalize() * 128);
                return true;
            }
        }
        directSpeed(b, vel.Length2D() > 25 ? -vel.Normalize() * 130 : Vector(0, 0, 0));
        return true;
    }
    return false;
}
