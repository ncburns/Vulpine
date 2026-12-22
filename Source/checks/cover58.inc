// SPDX-License-Identifier: GPL-2.0-or-later
// Exercise the exact guard used before bot job arbitration. Simulate the
// arrival, not the engine's walking physics. Use each stage's real BSP.
{
    const auto save=b;
    const auto ent=b.pEdict->v;
    const auto original=pack;
    const auto prev=motion;
    auto& actor=b.pEdict->v;
    b.f_think_time=pack.placed+21;
    check(!escapeDue(&b) && pack.armed,"long pack leaves time for ordinary defense");
    check(pack.longFuse && escapeLead(&b)>=18,"allow time to clear the long charge");
    b.f_think_time=pack.until-17.9f;
    b.jobType[1]=JOB_AVOID_AREA_DAMAGE;
    motion.rolledUntil=pack.until+1;
    b.bot_has_flag=true;
    check(escapeDue(&b) && motion.mode==Plant && pack.step==LeavePack,
          "retreat precedes competing jobs, cooldowns and carrier distractions");
    const int destination=pack.cover;
    check(indexOK(destination) && route(b.current_wp,destination,1) && b.goto_wp==destination,
          "reachable escape from the actual plant");
    const auto source=blastSpot(pack);
    const auto screen=packScreen(source,wp(destination),&live);
    check(screen!=Screen::Open && !clear(source,wp(destination)-Vector(0,0,18)),
          "shelter blocks a ray from the real detpack");
    check((source-wp(destination)).Length()>=packSetback && hardShelter(source,wp(destination),&live),
          "long-fuse route clears the nominal radius with head and shoulder cover");
    const int travel=WaypointDistanceFromTo(b.current_wp,destination,1);
    std::cout<<(usesDamLayout()?"B3":"Dust")<<" "<<stage+1<<" pack escape WP "<<b.current_wp<<" to "<<destination
             <<", route "<<travel<<" units, "<<(screen==Screen::Full?"standing":"duck")<<".\n";
    check(travel>=0 && travel<b.f_max_speed*9,"escape travel budget on normal ground");
    // Walk the actual route nodes. A close wall or a stair edge must
    // not release retreat inputs while the charge is still hazardous.
    for(int at=b.current_wp,k=0;at!=destination && k<96;k++){
        actor.origin=wp(at);b.current_wp=at;
        if((actor.origin-source).Length()<packSetback)
            check(!holdScreen(&b,pack),"never settle behind a nearby lip on a long fuse");
        at=WaypointRouteFromTo(at,destination,1);
    }
    actor.origin=wp(destination);b.current_wp=destination;
    b.f_think_time+=1;actor.button=IN_FORWARD|IN_JUMP|IN_USE;
    b.f_move_speed=250;b.f_vertical_speed=42;
    check(escapeDue(&b) && b.f_move_speed==0 && b.f_side_speed==0 && !b.f_vertical_speed &&
          !(actor.button&(IN_FORWARD|IN_USE|IN_JUMP)) &&
          bool(actor.button&IN_DUCK)==(screen==Screen::Low),"settled behind physical cover");
    actor.origin=original.point;b.current_wp=original.node;
    b.f_think_time+=.15f;b.goto_wp=-1;
    check(escapeDue(&b) && indexOK(b.goto_wp),"seek cover again after displacement");
    // Walk the actual route nodes. A close wall or a stair edge must
    // not release retreat inputs while the charge is still hazardous.
    for(int at=b.current_wp,k=0;at!=destination && k<96;k++){
        actor.origin=wp(at);b.current_wp=at;
        if((actor.origin-source).Length()<packSetback)
            check(!holdScreen(&b,pack),"never settle behind a nearby lip on a long fuse");
        at=WaypointRouteFromTo(at,destination,1);
    }
    actor.origin=wp(destination);b.current_wp=destination;
    b.f_think_time=pack.until+.55f;
    check(escapeDue(&b) && !b.f_move_speed && motion.mode==Plant,"hold through a delayed blast");
    edict_t foreign{};foreign.v.origin=live.v.origin;packEnt=&foreign;
    b.f_think_time+=.11f;
    check(!escapeDue(&b) && !pack.guard.player && motion.mode==Free,
          "return after personal pack disappears even with another pack nearby");
    packEnt=&live;
    b=save;actor=ent;pack=original;motion=prev;
    b.last_spawn_time+=1;
    check(!escapeDue(&b) && pack.guard.mine(&b) && pack.armed && pack.cover<0 &&
          pack.until==original.until,"respawn retains the actual deadline and drops the old walk");
    b.f_think_time=pack.until-15.f;
    b.current_wp=original.node;actor.origin=wp(original.node);b.goto_wp=-1;
    check(escapeDue(&b) && motion.mode==Plant && indexOK(b.goto_wp),
          "respawned Demoman finds shelter again from his new location");
    {
        const auto lastLife=lives[0];
        b=save;actor=ent;pack=original;motion=prev;
        --pack.graph;lives[0].graph=pack.graph;
        syncLevel(&b);
        check(!escapeDue(&b) && pack.guard.mine(&b) && pack.armed && pack.graph==vulpineGraphRevision &&
              pack.cover<0,"a stage navigation reset cannot remove a real charge");
        lives[0]=lastLife;
    }
    for(int invalid=0;invalid<4;++invalid){
        b=save;actor=ent;pack=original;motion=prev;b.last_spawn_time+=1;
        if(invalid==0)packEnt=&foreign;
        if(invalid==1)++pack.liveSerial;
        if(invalid==2)++pack.guard.serial;
        if(invalid==3)live.v.owner=&foreign;
        check(!escapeDue(&b) && !pack.guard.player,"no stale or foreign hazard after respawn");
        packEnt=&live;live.v.owner=b.pEdict;
    }
    b=save;actor=ent;pack=original;motion=prev;
}
