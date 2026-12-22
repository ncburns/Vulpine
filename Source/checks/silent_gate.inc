// SPDX-License-Identifier: GPL-2.0-or-later
// A directly scheduled door, no warning cue, and no known map name.
{
    const auto profile=vulpine::profiles::map;
    auto previous=gateTime::clock;
    const auto base=world.pStringBase;
    world.pStringBase="lane5\0gallery_shutter";
    edict_t door{};testDoors=&door;exitCount=1;
    door.v.targetname=6;door.v.solid=SOLID_BSP;
    door.v.absmin=Vector(300,-85,0);door.v.absmax=Vector(320,85,156);
    door.v.size=door.v.absmax-door.v.absmin;
    door.v.speed=156;door.v.movedir=Vector(0,0,1);
    int manager=1;
    for(int tm:{0,1}){
        setup(TFC_CLASS_DEMOMAN,10,tm);
        gateTime::beginMap("lane5");
        vulpine::profiles::map.kind=vulpine::profiles::Assault;vulpine::profiles::map.attacker=1-tm;
        vulpine::profiles::map.home[1-tm]=1;vulpine::profiles::map.goal[1-tm]=12;
        gateTime::timing(&manager,"gallery_shutter#1","44.5");
        gateTime::timing(&manager,"side_room","12");
        gateTime::think("launch",50,&manager);gateTime::think("launch",59,&manager);
        door.v.absmin.y=65;confirmOpening(&b);
        check(gateTime::clock.opening<0,"unrelated side door cannot start an opening");
        b.f_think_time+=1;door.v.absmin.y=-85;confirmOpening(&b);
        const float open=gateTime::clock.opening;
        const float lag=gateLag(-1,door);
        check(open==94.5f && gateTime::scheduledDoor("gallery_shutter") &&
              !gateTime::scheduledDoor("side_room") &&
              std::fabs(gateSetAt(open,lag)+3.f+5.f-open-1.62f)<.001f,
              "direct-output gate uses the same plant, fuse, and door travel calculation");
        gateTime::think("launch",120,&manager);b.f_think_time=120;confirmOpening(&b);
        check(gateTime::clock.opening==open,"a spent silent countdown does not restart");
    }
    testDoors=nullptr;exitCount=0;world.pStringBase=base;
    gateTime::clock=previous;vulpine::profiles::map=profile;
}
