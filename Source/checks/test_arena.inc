// SPDX-License-Identifier: GPL-2.0-or-later
// Original, in-memory hull with a center partition, twin side lanes and
// an optional two-flag rule set. No geometry or map data from TFC.
static Bytes arena(bool ctf, bool wall = false, const std::string& extras = {}) {
    std::string entities = R"ents(
{ "classname" "worldspawn" }
{ "classname" "i_p_t" "team_no" "1" "origin" "-800 140 36" }
{ "classname" "info_player_teamspawn" "team_no" "2" "origin" "800 -140 36" }
{ "classname" "info_tfgoal" "origin" "400 380 30" "mdl" "models/backpack.mdl" "ammo_cells" "200" }
)ents";
    if (ctf)
        entities += R"ents(
{ "classname" "item_tfgoal" "origin" "850 0 32" "team_no" "1" "goal_no" "8" "mdl" "models/flag.mdl" }
{ "classname" "item_tfgoal" "origin" "-850 0 32" "owned_by" "1" "goal_no" "9" "mdl" "models/flag.mdl" }
{ "classname" "info_tfgoal" "team_no" "1" "origin" "-850 0 5" "items_allowed" "8" "increase_team1" "10" }
{ "classname" "i_t_g" "team_no" "2" "origin" "850 0 5" "axhitme" "9" "frags" "10" }
)ents";
    entities+=extras;
    Bytes b(124, 0);
    auto put = [&](int offset, auto v) { std::memcpy(b.data() + offset, &v, sizeof(v)); };
    auto append = [&](auto v) {
        int start = b.size();
        b.resize(start + sizeof(v));
        put(start, v);
    };
    auto begin = [&](int lump, int size) {
        put(4 + 8 * lump, int(b.size()));
        put(8 + 8 * lump, size);
    };
    put(0, 30);
    begin(0, entities.size() + 1);
    b.insert(b.end(), entities.begin(), entities.end());
    b.push_back(0);
    begin(1, 10 * 20);
    auto plane = [&](int axis, float d) {
        append(float(axis == 0));
        append(float(axis == 1));
        append(float(axis == 2));
        append(d);
        append(axis);
    };
    plane(0, -1000);
    plane(0, 1000);
    plane(1, -560);
    plane(1, 560);
    plane(2, 36);
    plane(2, 200);
    plane(0, -64);
    plane(0, 64);
    plane(1, wall ? -600 : -275);
    plane(1, wall ? 600 : 275);
    begin(9, 10 * 8);
    auto node = [&](int id, short front, short back) {
        append(id);
        append(front);
        append(back);
    };
    node(0, 1, -2);
    node(1, -2, 2);
    node(2, 3, -2);
    node(3, -2, 4);
    node(4, 5, -2);
    node(5, -2, 6);
    node(6, 7, -1);
    node(7, -1, 8);
    node(8, 9, -1);
    node(9, -1, -2);
    begin(14, 64);
    for (float x : {-1000.f, -560.f, 0.f, 1000.f, 560.f, 240.f})
        append(x);
    for (int i = 0; i < 10; i++)
        append(int(0));
    return b;
}
static void chainTests(){
    // This fixture shares no stage numbers or trigger names with the
    // three-point BSP. Flags are out of order, 112-144 units off center,
    // and use a combination of direct, linked, and implicit handoffs.
    resetName("offset_stands");
    const std::string rules=R"ents(
{ "classname" "item_tfgoal" "origin" "430 355 36" "goal_no" "56" "team_no" "1" "mdl" "models/flag.mdl" }
{ "classname" "item_tfgoal" "origin" "-320 365 36" "goal_no" "4" "team_no" "1" "mdl" "models/flag.mdl" }
{ "classname" "item_tfgoal" "origin" "-862 170 36" "goal_no" "79" "team_no" "1" "mdl" "models/flag.mdl" }
{ "classname" "i_t_g" "origin" "-840 174 12" "items_allowed" "79" "return_item_no" "79" }
{ "classname" "i_t_g" "origin" "830 -300 12" "items_allowed" "56" "frags" "10" "target" "finish" "return_item_no" "79" }
{ "classname" "info_tfgoal" "origin" "-432 365 12" "items_allowed" "79" "increase_team1" "15" "target" "orchard" }
{ "classname" "multi_manager" "targetname" "orchard" "shift#2" "2" }
{ "classname" "trigger_relay" "targetname" "shift" "target" "deploy" }
{ "classname" "i_t_g" "targetname" "deploy" "return_item_no" "4" "delay_time" "3" }
{ "classname" "i_t_g" "origin" "286 355 12" "axhitme" "4" "frags" "20" }
{ "classname" "i_p_t" "group_no" "4" "team_no" "1" "origin" "-505 241 36" }
{ "classname" "i_p_t" "group_no" "56" "team_no" "1" "origin" "505 220 36" }
)ents";
    bsp=arena(false,false,rules);
    VulpineMapStart();
    assert(VulpineRelayStage()==0 && sequence.size()==3 && generated.staged);
    for(int i=0;i<3;++i){
        const auto& j=generated.objectives[i];
        assert(j.group==(i==0?79:i==1?4:56));
        assert(vulpine::profiles::available() && vulpine::profiles::map.destination(0)==j.cap && vulpine::profiles::map.defend(1)==j.cap);
        route(j.flag,j.cap,0);
        if(i==0){
            VulpineScored("orchard");VulpineScored("orchard");
            VulpineFollowFlag(0,-1);VulpineFollowFlag(0,0);
            assert(VulpineRelayStage()==1);
            VulpineFollowFlag(1,0);
            VulpineSpawn(0,waypoints[generated.starts[0].index].origin);
            assert(VulpineRelayStage()==1);
        }else if(i==1){
            edict_t fresh{};
            fresh.v.origin=waypoints[generated.objectives[2].flag].origin;
            fresh.v.solid=SOLID_TRIGGER;fresh.v.impulse=339;
            vulpine::profiles::HandoffScan pass;pass.observe(&fresh,-1);pass.finish();
            assert(VulpineRelayStage()==2 && vulpine::profiles::waiting.dropped());
            vulpine::profiles::waiting={};
        }
    }
    VulpineScored("finish");VulpineFollowFlag(0,-1);
    assert(VulpineRelayStage()==0);
    const int before=cached;
    VulpineMapStart();assert(cached==before+1 && sequence.size()==3 && sequence[1].item==4);
    // Reused flag, unrelated goal numbers, and explicit scoring links.
    auto shared=arena(false,false,R"ents(
{ "classname" "item_tfgoal" "origin" "-800 150 36" "team_no" "1" "goal_no" "79" "targetname" "standard" "mdl" "models/flag.mdl" }
{ "classname" "i_t_g" "origin" "820 350 12" "goal_no" "6" "items_allowed" "79" "frags" "10" "target" "out" }
{ "classname" "info_tfgoal" "origin" "-432 365 12" "goal_no" "72" "items_allowed" "79" "frags" "10" "restore_goal_no" "6" "target" "in" }
)ents");
    auto legs=vulpine::readRelay(shared.data(),shared.size());
    assert(legs.size()==2 && legs.front().signal=="in" && legs.back().stand.x==-432);
    resetName("same_flag");
    bsp=shared;VulpineMapStart();
    assert(VulpineRelayStage()==0 && VulpineNamedStage("standard")==0 && VulpineNamedStage("other")==-1);
    edict_t flag{},player{};flag.v.solid=SOLID_TRIGGER;flag.v.impulse=79;
    auto see=[&](){
        vulpine::profiles::HandoffScan scan;scan.observe(&flag,flag.v.owner?0:-1);scan.finish();
    };
    flag.v.origin=waypoints[generated.objectives[0].flag].origin;see();
    flag.v.owner=&player;see();
    flag.v.origin=waypoints[generated.objectives[0].cap].origin;see();
    flag.v.owner=nullptr;see();
    assert(VulpineRelayStage()==0); // a drop on the pad is not enough
    flag.v.effects=EF_NODRAW;see();
    flag.v.effects=0;see();
    assert(VulpineRelayStage()==1 && VulpineNamedStage("standard")==1 &&
           vulpine::profiles::map.destination(0)==generated.objectives[1].cap && vulpine::profiles::waiting.dropped());
    flag.v.owner=&player;see();VulpineScored("in");
    assert(VulpineRelayStage()==1 && vulpine::profiles::map.defend(1)==generated.objectives[1].cap);
    vulpine::profiles::waiting={};vulpine::profiles::carried[0]={};
    const auto forced=arena(false,false,rules+R"ents(
{ "classname" "i_t_g" "targetname" "deploy" "goal_result" "32" }
)ents");
    assert(vulpine::readRelay(forced.data(),forced.size()).empty());
    // Explicit returns can move the stand across the map. Test a different
    // ordering, side, and number of legs, with no English messages.
    std::string far=R"ents(
{ "classname" "i_t_g" "origin" "760 330 12" "axhitme" "25" "target" "end" "return_item_no" "66" "goal_result" "32" }
{ "classname" "item_tfgoal" "origin" "-700 -240 36" "goal_no" "25" "team_no" "2" "goal_state" "3" }
{ "classname" "item_tfgoal" "origin" "-520 330 36" "goal_no" "66" "team_no" "2" "goal_state" "2" }
{ "classname" "i_t_g" "origin" "720 -200 12" "items_allowed" "66" "target" "advance" "frags" "3" }
{ "classname" "multi_manager" "targetname" "advance" "move" "20" }
{ "classname" "info_tfgoal" "targetname" "move" "return_item_no" "25" }
)ents";
    auto distant=arena(false,false,far);
    auto order=vulpine::readRelay(distant.data(),distant.size());
    assert(order.size()==2 && order[0].item==66 && order[1].item==25 && order[1].team==1);
    auto ambiguous=arena(false,false,far+R"ents(
{ "classname" "i_t_g" "origin" "330 -200 12" "items_allowed" "66" "target" "advance" "frags" "3" }
)ents");
    assert(vulpine::readRelay(ambiguous.data(),ambiguous.size()).empty());
    const std::string dormant="\"goal_state\" \"3\"";
    far.replace(far.find(dormant),dormant.size(),"\"goal_state\" \"2\"");
    auto cycle=arena(false,false,far);
    assert(vulpine::readRelay(cycle.data(),cycle.size()).empty());
    std::cout<<"Unordered and reused IDs, offset stands, implicit handoff, delayed output, and reset checks passed.\n";
}
// The two extra brushes describe an enemy flag shield and a separate
// player button. The server exposes actual state through solid, not a timer.
static void securityTest(){
    resetName("guarded_room");
    bsp=arena(true,false,R"ents(
{ "classname" "func_button" "model" "*1" "target" "request" }
{ "classname" "multi_manager" "targetname" "request" "disable" "0" "disable#2" "25" }
{ "classname" "trigger_relay" "targetname" "disable" "target" "barrier" }
{ "classname" "trigger_hurt" "model" "*2" "targetname" "barrier" "team_no" "1" "dmg" "10000" }
)ents");
    int bytes=192;
    std::memcpy(bsp.data()+8+8*14,&bytes,4);
    for(float x:{-424.f,822.f}){
        float bounds[6]={x-10, -24, 0, x+10, 24, 76};
        auto start=bsp.size();bsp.resize(start+64,0);
        std::memcpy(bsp.data()+start,bounds,sizeof(bounds));
    }
    static edict_t live[2]{};
    auto& button=live[0];auto& beam=live[1];
    button.v.absmin=Vector(-434,-24,0);button.v.absmax=Vector(-414,24,76);
    beam.v.absmin=Vector(812,-24,0);beam.v.absmax=Vector(832,24,76);
    beam.v.dmg=10000;
    const char* strings="guarded_room\0func_button\0trigger_hurt\0";
    world.pStringBase=strings;
    button.v.classname=sizeof("guarded_room");
    beam.v.classname=sizeof("guarded_room")+sizeof("func_button");
    auto original=g_engfuncs;
    g_engfuncs.pfnEntOffsetOfPEntity=[](const edict_t* p){return int(p!=nullptr);};
    g_engfuncs.pfnFindEntityByString=[](edict_t* prev,const char* field,const char* stamp)->edict_t*{
        if(prev)return nullptr;
        if(!std::strcmp(field,"targetname") && !std::strcmp(stamp,"barrier"))return &live[1];
        if(!std::strcmp(field,"target") && !std::strcmp(stamp,"request"))return &live[0];
        return nullptr;
    };
    int prior=cached;
    for(int pass=0;pass<2;++pass){
        VulpineMapStart();
        assert(VulpineHasControls() && generated.switches.size()==1 && cached==prior+pass);
        assert(vulpine::profiles::available() && vulpine::profiles::map.kind==vulpine::profiles::Capture);
        Vector target;int via=-1;
        auto control=[&](int t){
            return VulpineControl(t,generated.starts[t].index,vulpine::profiles::map.home[t],target,via);
        };
        beam.v.solid=SOLID_TRIGGER;
        assert(control(1)==nullptr);
        assert(control(0)==&button && via>=0 && std::abs(target.x+424)<1);
        route(generated.starts[0].index,via,0);
        beam.v.solid=SOLID_NOT;
        assert(!control(0) && via<0);
        route(vulpine::profiles::map.home[0],vulpine::profiles::map.goal[0],0);
        beam.v.solid=SOLID_TRIGGER;
        assert(control(0)==&button);
    }
    g_engfuncs=original;
    std::cout<<"Team-specific button, active, disabled, rearmed, and cache checks passed.\n";
}

static void arenaTests() {
    securityTest();
    chainTests();
    resetName("twolanes");
    bsp = arena(true);
    VulpineMapStart();
    assert(VulpineAutomatic() && vulpine::profiles::available() && vulpine::profiles::map.kind == vulpine::profiles::Capture);
    assert(!generated.staged && generated.objectives.size() == 2);
    int stations = 0;
    for (auto &j : generated.objectives) {
        assert(vulpine::profiles::map.goal[j.team] == j.cap && vulpine::profiles::map.home[j.team] == j.flag);
        route(j.flag, j.cap, j.team);
        assert(WaypointDistanceFromTo(j.flag, j.cap, 1 - j.team) < 0);
    }
    for (auto &p : generated.nodes) {
        if (p.flags & vulpine::ammo)
            ++stations;
        if (p.flags & vulpine::aim)
            continue;
        for (int i : p.links) {
            auto a = p.pos, b = generated.nodes[i].pos;
            assert(std::abs(a.z - 36.75f) < 1);
            for (int k = 0; k <= 128; k++) {
                auto t = a + (b - a) * (float(k) / 128);
                assert(std::abs(t.x) >= 64 || std::abs(t.y) >= 275);
            }
        }
    }
    assert(stations == 1);
    // An unwritable/missing cache parent must still allow an in-memory graph.
    vulpine::Graph scratch;
    auto p = root + "/missing/test";
    assert(vulpine::load((p + ".fwp").c_str(), (p + ".wpt").c_str(), (p + ".vnav").c_str(), bsp.data(),
                         bsp.size(), scratch) == vulpine::Result::Generated);
    assert(!scratch.nodes.empty() && access((p + ".vnav").c_str(), F_OK) != 0);
    resetName("freeplay");
    bsp = arena(false);
    VulpineMapStart();
    assert(VulpineAutomatic() && generated.objectives.empty() && !vulpine::profiles::available());
    route(generated.starts[0].index, generated.starts[1].index, 0);
    bool gun = false;
    for (const auto &a : generated.nodes)
        if (a.flags & vulpine::sentry)
            gun = true;
    assert(gun);
    resetName("twolanes");
    bsp = arena(true, true);
    VulpineMapStart();
    assert(VulpineAutomatic() && generated.objectives.empty());
    assert(WaypointDistanceFromTo(generated.starts[0].index, generated.starts[1].index, 0) == -1);
    for (size_t i : {0u, 2u, 50u, 123u, 150u, 250u})
        assert(!vulpine::build(bsp.data(), i, scratch));
    int wrong = INT_MAX;
    std::memcpy(bsp.data() + 4 + 9 * 8, &wrong, 4);
    assert(!vulpine::build(bsp.data(), bsp.size(), scratch));
    // Corrupt clip trees must stop instead of recursing indefinitely.
    bsp = arena(true);
    int offset;
    std::memcpy(&offset, bsp.data() + 4 + 9 * 8, 4);
    short self = 0;
    std::memcpy(bsp.data() + offset + 4, &self, 2);
    assert(!vulpine::build(bsp.data(), bsp.size(), scratch));
    std::cout << "Two-flag routes, barrier, free play, isolated rooms, no cache access, truncated map and "
                 "malformed hull checks passed.\n";
}
