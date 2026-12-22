// SPDX-License-Identifier: GPL-2.0-or-later
{
    const auto base=world.pStringBase;
    world.pStringBase="lane5\0building_sentrygun";
    edict_t gun{},screen{};
    gun.v.classname=6;gun.v.health=150;gunEnt=boxGun=&gun;
    gun.v.origin=Vector(330,0,46);
    gun.v.absmin=gun.v.origin-Vector(16,16,20);
    gun.v.absmax=gun.v.origin+Vector(16,16,20);
    screen.v.solid=SOLID_BSP;
    for(int tm:{0,1}){
        for(auto& team:contacts)for(auto& report:team)report={};
        auto enter=[&](int cls){
            setup(cls,0,tm);b.grenades[0]=1;gun.v.team=2-tm;
            m=Move{};m.team=tm;m.player=b.pEdict;peeks[0]={};charges[0]={};
            v.velocity=Vector(0,0,0);v.button=0;
            b.disguise_state=DISGUISE_COMPLETE;costume=1-tm;
        };
        enter(TFC_CLASS_SPY);Ambush q{};
        closedBrush=&screen;
        screen.v.absmin=Vector(155,-220,0);screen.v.absmax=Vector(180,220,86);
        check(!planAmbush(&b,m,q) && !considerSentryThrow(&b) && !seekAngle(&b),
              "no sighting means no plan through the wall");
        reset(1,TFC_CLASS_MEDIC,0);auto& ally=bots[1];
        ally.pEdict->v.team=tm+1;ally.current_team=tm;ally.f_think_time=59;
        ally.pEdict->v.origin.y=550;
        Vector sample;
        check(visibleSentry(&ally,sample)==&gun && gunReport(&b,&gun),"share verified gun without chat");
        ally.is_used=false;
        enter(TFC_CLASS_MEDIC);
        check(!gunSpot(&b,&gun,sample) && considerSentryThrow(&b) && b.sentryThrow.sheltered,
              "teammate can throw from behind a low screen");
        aimSentryThrow(&b);
        check(b.sentryThrow.steering && !b.sentryThrow.disposal,"line up over cover early");
        forwardDir=(look-v.origin-v.view_ofs).Normalize();
        b.f_think_time=b.primeTime+4.01f-b.sentryThrow.flight;
        releaseSentryThrow(&b);check(!b.nadePrimed,"release timed covered throw");
        enter(TFC_CLASS_SPY);q={};
        check(planAmbush(&b,m,q) && q.target==&gun && q.via<0 &&
              (q.post-v.origin).Length2D()<8,"Spy prefers a covered lane");
        check(spyRun(&b,m,q),"line up Spy throw");
        forwardDir=(look-v.origin-v.view_ofs).Normalize();
        check(spyRun(&b,m,q) && m.held==1 && command=="+gren1","prime Spy frag");
        b.f_think_time=q.release+.02f;
        check(spyRun(&b,m,q) && !m.held && m.mode==SpyEscape,"release and withdraw");
        enter(TFC_CLASS_SPY);
        const auto savedCount=num_waypoints;num_waypoints=0;b.current_wp=-1;
        check(universal(&b) && ambush[0].via<0 && m.mode==SpyApproach,
              "a local Spy can approach a reported gun without a navigation graph");
        num_waypoints=savedCount;ambush[0]={};
        screen.v.absmin=Vector(155,-32,0);screen.v.absmax=Vector(180,32,610);
        enter(TFC_CLASS_SPY);q={};
        check(planAmbush(&b,m,q) && std::fabs(q.post.y)>50,"move around a full-height obstruction");
        enter(TFC_CLASS_SOLDIER);
        check(!considerSentryThrow(&b) && seekAngle(&b),"take a side angle when splash is blocked");
        walkAngle(&b);
        check(std::fabs(b.f_side_speed)>50 && !(v.button&IN_ATTACK),"strafe to the opening without blind fire");
        v.origin=peeks[0].post;b.f_think_time+=.3f;
        check(!seekAngle(&b) && gunSpot(&b,&gun,sample),"contact after clearing the corner");
        enter(TFC_CLASS_MEDIC);b.bot_has_flag=true;
        check(!seekAngle(&b),"carrier stays on route");
        enter(TFC_CLASS_SOLDIER);shutHull=true;
        check(!seekAngle(&b),"cannot peek through solid terrain");
        shutHull=false;
        screen.v.absmin.y=-800;screen.v.absmax.y=800;
        enter(TFC_CLASS_SPY);q={};
        Toss probe{};
        check(!sentrySolution(&b,&gun,GRENADE_FRAGMENTATION,probe) &&
              !considerSentryThrow(&b),"no shot through a full-height wall");
        // The abstract graph still connects to the other side. Traveling
        // around is fine, but the bot may not fire through the brush.
        if(planAmbush(&b,m,q)){
            check(q.via>=0 && q.post.x>screen.v.absmax.x && !m.held &&
                  m.mode==SpyApproach,"must route around the wall before priming");
        }
        enter(TFC_CLASS_SPY);q={};shutHull=true;
        check(!planAmbush(&b,m,q),"unreachable firing lanes are rejected");
        shutHull=false;
        b.f_think_time=82;
        check(!gunReport(&b,&gun),"expire stale contact");
        b.f_think_time=61;gun.v.team=tm+1;check(!gunReport(&b,&gun),"ignore allied emplacement");
        gun.v.team=2-tm;++gun.serialnumber;
        check(!gunReport(&b,&gun),"discard reused entity");
    }
    for(auto& team:contacts)for(auto& report:team)report={};
    closedBrush=gunEnt=boxGun=nullptr;costume=-1;spyFrags[0]={};world.pStringBase=base;
    std::cout<<"Shared sightings, screened throws, flanks, stale targets, and blocked fire passed.\n";
}
