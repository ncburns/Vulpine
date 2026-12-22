CWaypointVisibilityTable g_WaypointVisibility;
void UTIL_BotLogPrintf(const char *, ...) {}
// SPDX-License-Identifier: GPL-2.0-or-later
// Copper, 2026-12-20. Uses the caller's map. No bundled routes or game files.
#include "copper_field.inc"
static void barrierChecks(const char *file,bool ostargh=false) {
    using namespace vulpine::ai;
    in.close();
    in.clear();
    in.open(file, std::ios::binary);
    int len = get<int>();
    assert(len > 124 && len < (128 << 20));
    std::vector<unsigned char> raw(len);
    in.read((char *)raw.data(), len);
    assert(in);
    lump(planes);
    lump(nodes);
    lump(leaves);
    lump(roots);
    lump(clips);
    lump(hulls);
    in.close();
    num_waypoints = 0;
    // Supply the three stock barrier bounds, as exposed to a server
    // plugin. The BSP collision replay itself omits moving obstacles.
    constexpr char ids[]="copper\0models/sentry3.mdl\0building_dispenser\0models/flag.mdl\0building_sentrygun";
    const std::string prefix=ostargh?std::string("ostargh",8):std::string(ids,sizeof ids);
    const std::string names=prefix+"zone1barrier"+char(0)+"zone2barrier"+char(0)+"zone3barrier";
    world.pStringBase=names.c_str();door=edict_t{};
    edict_t barriers[3]{};
    const Vector lo[]={{592,-784,-64},{2648,1936,-64},{-960,590,248},
                       {1216,2208,-128},{-1800,-384,-128},{900,496,-16}};
    const Vector hi[]={{848,-768,80},{2664,2240,128},{-768,782,272},
                       {1472,2224,16},{-1784,48,96},{1204,512,156}};
    int managers[3]{},announcer=0;
    gateTime::beginMap(world.pStringBase);
    gateTime::timing(&announcer,"countdown10","20.0");
    for(int k=0;k<3;k++){
        const int n=k+(ostargh?3:0);
        barriers[k].v.absmin=lo[n];barriers[k].v.absmax=hi[n];
        barriers[k].v.size=hi[n]-lo[n];
        barriers[k].v.targetname=prefix.size()+13*k;
        gateTime::timing(managers+k,k==0?"zone1barriermm":k==1?"zone2barriermm":"zone3barriermm",k?"35.0":"30");
    }
    toggles=barriers;toggleCount=3;
    world.mapname = 0;
    max_teams = 2;
    RoleStatus[0] = RoleStatus[1] = 50;
    botdontshoot = flat = shut = shutHull = hole = testWall = false;
    canWalk = true;
    spyScene = 0;
    world.maxClients = 0;
    bot_use_grenades = 2;
    gunEnt = teleEnt = shootFlag = rocketEnt = dispEnt = sgBase = hit = pipeEnt = series = nullptr;
    pipes = seriesN = 0;
    for (auto &x : bots)
        x.is_used = false;
    vulpine::Graph graph;
    check(vulpine::build(raw.data(), raw.size(), graph) && VulpineInstall(std::move(graph)),
          "compile barrier map without waypoints");
    check(generated.objectives.size() == 3 && generated.switching, "three stages with a team swap");
    for(int i=0;i<num_waypoints;i++)if(generated.nodes[i].refill>=0)
        std::cout<<"Supply defence "<<generated.nodes[i].phase+1<<" site "<<i
                 <<" metal "<<generated.nodes[i].refill<<std::endl;
    auto &b = bots[0];
    if(!ostargh)testRungsAndCannon();
    int boost[2][3]{};
    for (int turn : {0, 1})
        for (int step = 0; step < 3; step++) {
            auto pair = generated.objectives[step];
            gateTime::think(step==0?"zone1startmm":step==1?"zone2startmm":"zone3startmm",39,managers+step);
            gateTime::think("countdownmm",step?44:39,&announcer);
            check(gateTime::clock.zone && gateTime::clock.stage==step &&
                  gateTime::clock.opening==(step?74.f:69.f),"countdown stays with its numbered barrier");
            for (int bank : {0, 1}) {
                int tm = turn ^ bank;
                int start = -1;
                for (auto s : generated.starts)
                    if (s.team == bank && s.group == pair.group) {
                        start = s.index;
                        break;
                    }
                check(start >= 0, "active spawn bank");
                VulpineSpawn(tm, wp(start));
                check(vulpine::profiles::available() && vulpine::profiles::map.attacker == turn && vulpine::profiles::map.goal[turn] == pair.cap,
                      "live stage");
                if(!turn && !bank)attackTrials(step,start,pair.cap);
                if(!ostargh && !turn && bank)fieldLaunches(step,tm,start,pair.flag,TFC_CLASS_SOLDIER);
                if(!ostargh && !turn && !bank)for(int cls:{TFC_CLASS_MEDIC,TFC_CLASS_DEMOMAN,TFC_CLASS_SOLDIER})
                    fieldLaunches(step,tm,start,pair.cap,cls);
                auto setup = [&](int cls) {
                    reset(0, cls, start);
                    b.current_team = tm;
                    auto &v = b.pEdict->v;
                    v.team = tm + 1;
                    v.flags = FL_ONGROUND;
                    v.maxspeed = b.f_max_speed = 295;
                    b.mission = ROLE_ATTACKER;
                    b.branch_waypoint = -1;
                    b.currentJob = 0;
                    v.health = 100;
                    v.armorvalue = 100;
                    b.f_think_time = 40;
                    weapon_defs[TF_WEAPON_SPANNER].iAmmo1 = 3;
                    b.m_rgAmmo[3] = 130;
                    builds[0] = {};
                    windows[0] = {};
                    reviews[0] = {};
                    waves[0] = {};
                    supply[0] = {};
                    pads[0] = {};
                    condition[0] = {};
                    watch[0] = {};
                    traps[0] = {};
                    lives[0] = {};
                    state[0] = {};
                    scopes[0] = {};
                    command.clear();
                    forwardDir = Vector(1, 0, 0);
                };
                if(bank){
                    setup(TFC_CLASS_DEMOMAN);
                    int phase=step;bool hatchMap=true;
#include "opening_pack.inc"
                }
                if(ostargh)continue;
                setup(TFC_CLASS_ENGINEER);
                auto &v = b.pEdict->v;
                int aa=authored(&b,W_FL_TFC_TELEPORTER_ENTRANCE);
                check(aa>=0 && authored(&b,W_FL_TFC_TELEPORTER_EXIT,aa)>=0,"usable teleporter pair");
                if(bank){
                    b.f_think_time=gateTime::clock.opening+2;
                    int first=authored(&b,W_FL_TFC_SENTRY);
                    check(first>=0 && VulpineRefill(first,tm)>=0 && !stagePost(&b,first),
                          "late defender starts by cap metal, not the opening gate");
                    if(step<2){
                        auto skip=reviews[0];reviews[0].avoid=first;reviews[0].until=b.f_think_time+10;
                        int next=authored(&b,W_FL_TFC_SENTRY);
                        check(next>=0 && next!=first && VulpineRefill(next,tm)>=0,
                              "a refused cap gun has another angle with metal");
                        reviews[0]=skip;
                    }
                    b.f_think_time=40;
                }
                int spot = authored(&b, W_FL_TFC_SENTRY);
                std::cout << "Copper " << step + 1 << " team " << tm << " role " << bank << " build "
                          << spot << " bag " << bag(&b) << std::endl;
                check(spot >= 0 && VulpinePost(spot, tm) && route(start, spot, tm), "reachable SG");
                const auto* gate=stagePost(&b,spot);
                check(bank ? (gate && gateClaim(&b)) : !gate,"only the active defenders select a forward gate");
                auto &j = b.job[0];
                b.jobType[0] = JOB_BUILD_SENTRY;
                j.waypoint = spot;
                check(assess_JobBuildSentry(&b, j) > 0, "accepted SG");
                if(bank && (v.origin-gate->base).Length2D()>285){
                    b.f_think_time=gateTime::clock.opening+1;
                    check(buildWindow(&b,j)==JOB_TERMINATED && j.phase==0,
                          "late arrival releases a distant unstarted opening");
                    b.f_think_time=40;
                }
                if(bank)copperBuildApproach(b,spot);
                v.origin = wp(spot);
                b.current_wp = spot;
                for (int i = 0; i < 128 && !j.phase; i++) {
                    b.f_think_time += .04f;
                    v.button = 0;
                    check(buildWindow(&b, j) == JOB_UNDERWAY, "settle on Copper");
                    if (!j.phase) {
                        v.origin = v.origin + Vector(b.f_move_speed, -b.f_side_speed, 0) * .04f;
                        forwardDir = (look - v.origin - v.view_ofs).Normalize();
                    }
                }
                check(command == "build" && cmdArg == "2" && j.phase == 1, "issue SG command");
                edict_t mine{};
                mine.v.owner = b.pEdict;
                mine.v.team = tm + 1;
                mine.v.health = 180;
                mine.v.origin = windows[0].expected;
                gunEnt = &mine;
                b.f_think_time += 5;
                command.clear();
                check(buildWindow(&b, j) == JOB_TERMINATED && b.has_sentry, "own Copper SG");
                if(gate){
                    check(command.empty() && gateDuty(&b) && !b.SGRotated,"Copper waits on either defence");
                    b.f_think_time=step?63.99f:58.99f;
                    rotateGateGun(&b);check(command.empty(),"Copper pre-warning");
                    b.f_think_time+=.02f;rotateGateGun(&b);
                    check(command=="rotatesentry180" && gate->spent &&
                          DotProduct(gate->line(),forwardDir)>.99f && clear(mine.v.origin+Vector(0,0,7),gate->target),
                          "temporary forward position covers the first attack lane");
                    std::cout<<"  gate at "<<gate->base.x<<","<<gate->base.y<<" lane "<<gate->target.x<<","<<gate->target.y
                             <<" cap distance "<<(wp(pair.cap)-gate->base).Length()<<std::endl;
                }else check((command=="rotatesentry180")==bool(waypoints[spot].flags&W_FL_TFC_SENTRY_180),
                          "preserve normal Copper attack rotation");
                gunEnt = nullptr;
                mine.v.model = 7;
                b.jobType[0] = JOB_NONE;
                b.m_rgAmmo[3] = 200;
                observeWave(&b);
                b.f_think_time += 4;
                if(bank){
                    check(!queueDevice(&b,true) && !queuePad(&b),"keep Copper gate SG");
                    auto& h=recentBuilds[0];
                    h.gate=false;fieldDeviceChain(b);h.gate=true; // ordinary gun still permits devices
                    noteLoss(&b);b.has_sentry=false;b.sentry_edict=nullptr;
                    int fallback=authored(&b,W_FL_TFC_SENTRY);
                    std::cout<<"Fallback "<<step+1<<" team "<<tm<<" site "<<fallback
                             <<" refill "<<VulpineRefill(fallback,tm)<<std::endl;
                    const int refill=VulpineRefill(fallback,tm);
                    {
                        check(refill>=0 && route(fallback,refill,tm) && route(refill,fallback,tm) &&
                              VulpineRefill(fallback,1-tm)<0,"defender can return from cap metal supply");
                        const auto saved=b;const auto savedPlayer=*b.pEdict;
                        const auto savedWin=windows[0];const auto savedBuild=builds[0];
                        v.origin=wp(fallback);v.velocity=Vector(0,0,0);b.current_wp=fallback;
                        command.clear();job_struct field{};field.waypoint=fallback;
                        for(int i=0;i<64 && !field.phase;i++){
                            b.f_think_time+=.04f;v.button=0;
                            check(buildWindow(&b,field)==JOB_UNDERWAY,"approach supply gun");
                            if(!field.phase){
                                v.origin=v.origin+Vector(b.f_move_speed,-b.f_side_speed,0)*.04f;
                                forwardDir=(look-v.origin-v.view_ofs).Normalize();
                            }
                        }
                        const auto base=windows[0].expected;
                        check(command=="build" && cmdArg=="2" && field.phase==1 &&
                              (base-wp(refill)).Length()<(step<2?385:1100) && !VulpineHazard(base-Vector(0,0,36)) &&
                              coversObjective(&b,fallback,base,forwardDir) &&
                              !coversObjective(&b,fallback,base,forwardDir*(-1)),
                              "supply gun must face the flag area, clear the cap, and be near metal");
                        b.has_sentry=true;b.sentryWaypoint=fallback;
                        check(bag(&b)==refill,"service the new gun from its own bag");
                        b=saved;*b.pEdict=savedPlayer;windows[0]=savedWin;builds[0]=savedBuild;
                        std::cout<<"  protected gun "<<(base-wp(pair.cap)).Length()<<" to cap, "
                                 <<(base-wp(refill)).Length()<<" to metal"<<std::endl;
                    }
                }else fieldDeviceChain(b);
                if (bank) {
                    check(defendedPad(&b) == pair.cap && queuePad(&b), "dispenser on active Copper cap");
                    check(padPriority(&b, b.job[0]) > 765 && route(spot, b.job[0].waypoint, tm),
                          "dispenser priority and access");
                    check(!VulpineHazard(pads[0].stand - Vector(0, 0, 36)) &&
                              (b.job[0].origin - wp(pair.cap)).Length2D() < 39,
                          "dry pad stance");
                    copperPad(b,pair.cap);
                    setup(TFC_CLASS_DEMOMAN);
                    copperPack(b,pair.cap);
                    setup(TFC_CLASS_DEMOMAN);
                    b.current_weapon.iId = TF_WEAPON_PL;
                    b.current_weapon.iClip = 6;
                    check(guardOther(&b) && watch[0].live && !watch[0].flag, "unseen flag fallback");
                    std::cout << "  guard post " << watch[0].post << " on pad " << pair.cap << " ring "
                              << watch[0].ring << std::endl;
                    edict_t flag{};
                    flag.v.origin = wp(watch[0].post) - Vector(0, 0, 26);
                    flag.v.model = 45;
                    copperShot(b);
                    check(vulpine::profiles::defenseItem(&b, &flag), "recognize already dropped flag");
                    b.f_think_time += .1f;
                    check(guardOther(&b) && watch[0].flag == &flag, "move trap to observed drop");
                    copperShot(b);
                    {
                        auto p=watch[0].place;
                        // copperShot restores the caller to the spawn.
                        // Check the retreat from the actual firing spot.
                        b.current_wp=p.via;v.origin=p.pose;
                        int via=defendFromCover(&b,p,watch[0].post,watch[0].entry);
                        check(route(b.current_wp,via,tm) && walkway(&b,wp(via),p.hide) &&
                            !VulpineHazard(p.hide-Vector(0,0,36)), "reachable dry retreat on a generated graph");
                        if(tm==1)check(!VulpineSpawnRoom(wp(via)) && !VulpineSpawnRoom(p.hide),
                                       "generated Red watch stays outside both spawns");
                        std::cout<<"  guarded drop "<<step+1<<" via "<<via<<" corner "<<p.corner
                                 <<" hidden "<<crouchHidden(p.hide,p.watch)<<std::endl;
                        check(p.screen && crouchHidden(p.hide,p.watch) && postView(&b,p,p.hide),
                              "conceal from the incoming lane within observation range");
                    }
                    vulpine::profiles::carried[turn] = {};
                } else {
                    check(defendedPad(&b) < 0, "attackers skip pad trap");
                    int k = -1;
                    for (int cls : {TFC_CLASS_MEDIC, TFC_CLASS_DEMOMAN, TFC_CLASS_SOLDIER}) {
                        ++k;
                        for (int i = 0; i < num_waypoints; i++) {
                            auto delta = wp(pair.cap) - wp(i);
                            if (delta.Length2D() < 200 || delta.Length2D() > 790 ||
                                std::fabs(delta.z) > 136 || !normal(i) || !route(start, i, tm) ||
                                !route(i, pair.cap, tm))
                                continue;
                            setup(cls);
                            b.current_wp = i;
                            v.origin = wp(i);
                            b.bot_has_flag = true;
                            b.grenades[0] = b.grenades[1] = 1;
                            b.current_weapon.iClip = 2;
                            if (cls == TFC_CLASS_SOLDIER) b.current_weapon.iId = TF_WEAPON_RPG;
                            Move &m = state[0];
                            m.team = tm;
                            m.goal = pair.cap;
                            if (!directCap(&b, m)) continue;
                            check(m.land == pair.cap && m.carrying, "commit to active pad");
                            check(cls == TFC_CLASS_SOLDIER
                                      ? m.boost == Rocket
                                      : command == (cls == TFC_CLASS_MEDIC ? "+gren2" : "+gren1"),
                                  "class boost input");
                            ++boost[tm][k];
                            break;
                        }
                    }
                }
                if(bank){
                    setup(TFC_CLASS_SPY);
                    b.current_team=1-tm;
                    for(auto s:generated.starts)if(s.team==0 && s.group==pair.group){
                        b.current_wp=s.index;break;
                    }
                    copperSpy(b,mine.v.origin);
                }
                setup(TFC_CLASS_SNIPER);
                int posts = 0;
                for (int i = 0; i < num_waypoints; i++)
                    if ((waypoints[i].flags & W_FL_SNIPER) && VulpinePost(i, tm)) {
                        check(route(start, i, tm), "reachable post");
                        int aim = WaypointFindNearestAiming(wp(i));
                        check(aim >= 0, "sniper facing");
                        auto dir = (wp(aim) - wp(i)).Normalize();
                        check(clear(wp(i), wp(i) + dir * 360), "sniper has an open lane");
                        ++posts;
                    }
                check(posts > 0, "has a vantage point");
            }
        }
    if(ostargh){
        releasePaths();num_waypoints=0;toggles=nullptr;toggleCount=0;
        world.pStringBase="ostargh";VulpineClear();return;
    }
    for (int who : {0, 1}) {
        std::cout << "  Copper assaults " << who << " conc/frag/RPG " << boost[who][0] << " "
                  << boost[who][1] << " " << boost[who][2] << std::endl;
        for (int attempts : boost[who])
            check(attempts == 3, "boost on an automatically generated approach");
    }
    check(!generated.crossings.empty(), "Copper has distinct landings");
    // Walking into slime or randomly hopping over it is unsafe.
    {
        reset(0, TFC_CLASS_SCOUT, generated.crossings.front().from);
        auto &v = b.pEdict->v;
        v.flags = FL_ONGROUND;
        v.v_angle = Vector(0, 0, 0);
        v.button = IN_JUMP;
        v.velocity = Vector(220, 0, 0);
        b.f_move_speed = 270;
        const Vector pt = v.origin;
        generated.acids.push_back({{pt.x + 8, pt.y - 24, pt.z - 96}, {pt.x + 48, pt.y + 24, pt.z - 26}});
        check(avoidSlime(&b) && !(v.button & IN_JUMP), "suppress blind jump into acid");
        generated.acids.pop_back();
    }
    int leaps = 0, drops = 0;
    for (const auto &link : generated.crossings) {
        reset(0, TFC_CLASS_ENGINEER, link.from);
        auto &v = b.pEdict->v;
        b.current_team = 0;
        b.current_wp = link.from;
        b.f_think_time = 60;
        b.f_max_speed = v.maxspeed = 275;
        v.flags = FL_ONGROUND;
        v.health = 80;
        v.origin = wp(link.from);
        v.movetype = MOVETYPE_WALK;
        v.waterlevel = 0;
        Vector d = wp(link.to) - v.origin;
        d.z = 0;
        float takeoff = link.leap ? 264.f : 0.f;
        float t = (takeoff + std::sqrt(takeoff * takeoff - 1600.f * (wp(link.to).z - v.origin.z))) / 800.f;
        float launch = (d.Length2D() - (link.leap ? 0.f : 32.f)) / t;
        v.velocity = d.Normalize() * std::clamp(launch, 65.f, 230.f);
        v.button = 0;
        turns[0] = {};
        float radius = 48;
        check(turnRequest(&b, link.to, radius) && driveTurn(&b), "reserve directed crossing");

        std::cout << "  crossing " << link.from << " to " << link.to << " span " << d.Length2D() << " leap "
                  << link.leap << std::endl;
        check(bool(v.button & IN_JUMP) == link.leap && turns[0].takeoff >= 0, "jump or controlled descent");
        if (link.leap)
            ++leaps;
        else
            ++drops;
        v.flags = 0;
        b.f_think_time += .25f;
        v.origin = (wp(link.from) + wp(link.to)) * .5f;
        check(driveTurn(&b) && turns[0].airborne && !(v.button & IN_JUMP), "release jump in flight");
        v.flags = FL_ONGROUND;
        v.origin = wp(link.to);
        b.f_think_time += .43f;
        check(driveTurn(&b) && b.current_wp == link.to && turns[0].src < 0, "resume on dry landing");
    }
    check(leaps > 0 && drops > 0, "Copper needs both kinds of traversal");
    releasePaths();
    num_waypoints = 0;
    toggles=nullptr;toggleCount=0;world.pStringBase="copper";
    VulpineClear();
}
