// SPDX-License-Identifier: GPL-2.0-or-later
// Test the release clock with both real route graphs under a map name
// that has no registered shortcuts and with an empty gate assembly.
{
 world.pStringBase="no_tunnels";gateTime::beginMap(world.pStringBase);
 assembly=GateGroup{};door=edict_t{};toggles=nullptr;toggleCount=0;
 pressureClock={};vulpine::profiles::map={};
 for(auto& it:bots)it.is_used=false;
 for(int stage=0;stage<3;stage++){
    mask(1<<stage);if(dust)blue_av[7]=stage==2;
    assert(vulpine::profiles::available());
    auto& p=vulpine::profiles::map;
    int home=p.home[0],goal=p.destination(0);
    assert(indexOK(home) && indexOK(goal));
    make(0,TFC_CLASS_SOLDIER,home,0);
    auto& b=bots[0];state[0]={};
    b.currentJob=0;b.jobType[0]=JOB_ROAM;
    constexpr float times[]={420,900,1260};
    const float deadline=times[stage];
    check(pushStage(&b)==stage,"three scripted goals sorted by phase");
    b.f_think_time=deadline-.02f;
    check(!attackWindow(&b,stage),"no early push");
    b.f_think_time=deadline;
    check(attackWindow(&b,stage),"deadline includes equality");
    gateTime::start(stage,deadline+35);
    check(!attackWindow(&b,stage),"overdue wave respects setup");
    b.f_think_time+=35;
    check(attackWindow(&b,stage),"late start releases at gate");
    check(!attackWindow(&b,(stage+1)%3),"no early next leg");
    b.current_team=1;check(!attackWindow(&b,stage),"defenders keep orders");b.current_team=0;
    b.bot_has_flag=true;check(!advanceBlue(&b),"existing carrier keeps plan");b.bot_has_flag=false;
    b.jobType[0]=JOB_AVOID_AREA_DAMAGE;check(!advanceBlue(&b),"emergency job wins");
    b.jobType[0]=JOB_ROAM;int calls=navCalls;
    check(advanceBlue(&b) && b.goto_wp==goal && navCalls>calls,"mobile Blue advances to active goal");
    if(!route(home,goal,0)){
        int via=b.branch_waypoint;
        check(indexOK(via) && route(home,via,0) && route(via,goal,0),"valid fork around inactive post");
    }
    auto tmp=p.kind;p.kind=vulpine::profiles::Capture;
    check(pushStage(&b)<0,"exclude CTF");
    p.kind=tmp;p.attacker=1;check(pushStage(&b)<0,"exclude defending Blue");p.attacker=0;
 }
 mask(1);blue_av[7]=false;vulpine::profiles::available();
 auto& b=bots[0];b.f_think_time=1540;
 check(!attackWindow(&b,0),"same-map restart clears last-leg pressure");
 b.f_think_time+=420;check(attackWindow(&b,0),"new round deadline");
 gateTime::beginMap("no_tunnels");b.f_think_time=4;
 check(!attackWindow(&b,0),"map reset");
 puts("No-bypass attack deadlines, transitions, role exclusions and navigation requests passed.");
}
// Existing bypass maps continue to read their physical shutters.
{
 for(int stage=0;stage<3;stage++){
    std::string label=dust?"dustbowl":"floodgate_b4";
    const int off=label.size()+1;
    label.push_back(0);label+=tracks[stage%2].door;
    world.pStringBase=label.c_str();gateTime::beginMap(world.pStringBase);
    mask(1<<stage);if(dust)blue_av[7]=stage==2;
    assert(vulpine::profiles::available());
    make(0,TFC_CLASS_MEDIC,vulpine::profiles::map.home[0],0);auto& b=bots[0];
    check(pushStage(&b)==stage,"native attack phase");
    edict_t panels[2]{};toggles=panels;toggleCount=stage?1:2;
    for(auto& e:panels){e.v.targetname=off;e.v.solid=SOLID_BSP;}
    testDoors=nullptr;door=edict_t{};door.v.targetname=off;door.v.absmin.z=tracks[stage%2].openZ-1;
    b.f_think_time=1259.9f;
    check(!attackWindow(&b,stage),"named map waits for actual tunnel or last push");
    for(auto& e:panels){e.v.solid=SOLID_NOT;e.v.effects|=EF_NODRAW;}
    door.v.absmin.z+=2;b.f_think_time=1260.2f;
    check(attackWindow(&b,stage),"native activation");
    if(stage==2){
        b.f_think_time=1560.f;
        check(!attackWindow(&b,stage),"end of known map clock");
    }
    toggles=nullptr;toggleCount=0;door=edict_t{};
 }
 puts("Native bypass and last-stage checks passed.");
}
// Automatic graph only. The same test runs for each side, with a
// teammate's real entity, intended job, and not-yet-confirmed command.
{
 world.pStringBase="empty\0building_sentrygun";gateTime::beginMap(world.pStringBase);
 for(auto& it:bots)it.is_used=false;
 opening=StageDefence{};currentPhase=0;flipped=false;generated.nodes.resize(num_waypoints);
 waypoints[0].flags=W_FL_TFC_SENTRY;waypoints[0].origin=Vector(6000,6000,36);
 waypoints[1].flags=W_FL_AIMING;waypoints[1].origin=Vector(6048,6000,36);
 waypoints[2].origin=Vector(5500,6000,36);
 generated.nodes[0].flags=vulpine::sentry;
 ++vulpineGraphRevision;
 check(VulpineAutomatic(),"generated nodes active");
 for(int tm:{0,1}){
    make(0,9,0,tm);make(1,9,0,tm);auto& b=bots[0];auto& mate=bots[1];
    auto& post=generated.nodes[0];post.inbound=3;
    Vector base;
    check(plannedBase(&mate,0,base) && base.x==(tm?5936:6064),"signed base projection");
    if(tm){
        check(turnSentry(&mate,0),"turn when building toward Blue");
        post.inbound=-3;
        check(!turnSentry(&mate,0) && plannedBase(&mate,0,base) && base.x==6064,"no turn in reverse stance");
        post.inbound=0;check(!VulpinePost(0,1) && VulpinePost(0,0),"reject blind Red site only");
        post.inbound=3;assert(plannedBase(&mate,0,base));
    }
    auto test=base+Vector(tm?-319:319,0,0);
    auto far=base+Vector(tm?-320:320,0,0);
    check((test-mate.pEdict->v.origin).Length()>320,"builder alone would miss conflict");
    mate.currentJob=0;mate.jobType[0]=JOB_BUILD_SENTRY;mate.job[0].waypoint=0;
    check(gunSpaceTaken(&b,test) && !gunSpaceTaken(&b,far),"queued claim and exact threshold");
    mate.jobType[0]=JOB_NONE;
    pendingSentries[1]={mate.pEdict,mate.pEdict->serialnumber,tm,0,0,vulpineGraphRevision,mate.last_spawn_time,b.f_think_time,base};
    check(gunSpaceTaken(&b,test),"outstanding command reserves base");
    b.f_think_time+=10;check(!gunSpaceTaken(&b,test),"failed build expires");
    pendingSentries[1]={};
    edict_t gun{};gun.v.classname=6;gun.v.team=tm+1;gun.v.colormap=tm?0x04FA:0xA096;
    gun.v.health=130;gun.v.origin=base;
    mate.has_sentry=true;mate.sentry_edict=&gun;
    check(gunSpaceTaken(&b,test),"other bot owns active sentry");
    mate.is_used=false;gunEnt=&gun;
    check(gunSpaceTaken(&b,test) && !gunSpaceTaken(&b,far),"friendly human gun protects radius");
    gun.v.colormap=tm?0xA096:0x04FA;gun.v.team=2-tm;
    check(!gunSpaceTaken(&b,test),"enemy gun is not a teammate reservation");
    gunEnt=nullptr;
 }
 puts("Both teams passed base spacing, pending command, friendly, hostile and approach checks.");
}
