// SPDX-License-Identifier: GPL-2.0-or-later
// Run the real prime, turn, and release functions with no usable waypoint.
{
    const auto base=world.pStringBase;
    world.pStringBase="lane5\0building_sentrygun";
    edict_t gun{};
    gun.v.classname=6;gun.v.health=150;gunEnt=boxGun=&gun;
    auto locate=[&](float distance){
        gun.v.origin=Vector(distance,0,46);
        gun.v.absmin=gun.v.origin-Vector(16,16,20);
        gun.v.absmax=gun.v.origin+Vector(16,16,20);
        forwardDir=(gun.v.origin-v.origin-v.view_ofs).Normalize();
    };
    auto enter=[&](int cls,int tm){
        volleys[0]=volleys[1]={};
        setup(cls,0,tm);b.current_wp=-1;v.origin=Vector(0,0,36);
        b.grenades[0]=1;gun.v.team=2-tm;locate(320);
        b.disguise_state=DISGUISE_COMPLETE;costume=1-tm;
        b.enemy.ptr=&other;spyFrags[0]={};charges[0]={};
    };
    for(int tm:{0,1}){
#include "volley.inc"
        for(int cls:{TFC_CLASS_SNIPER,TFC_CLASS_SOLDIER,TFC_CLASS_DEMOMAN,TFC_CLASS_MEDIC,
                    TFC_CLASS_HWGUY,TFC_CLASS_PYRO,TFC_CLASS_SPY,TFC_CLASS_ENGINEER}){
            enter(cls,tm);
            check(considerSentryThrow(&b) && command=="+gren1" && b.sentryThrow.gun==&gun,
                  "in-range frag independent of class, graph, or weapon target");
            command.clear();
            check(!considerSentryThrow(&b) && command.empty(),"no double prime");
            const float release=b.primeTime+4.f-b.sentryThrow.flight;
            b.f_think_time=release-.19f;
            BotCheckPrimedGrenade(&b);aimSentryThrow(&b);
            check(b.sentryThrow.steering && look.z>gun.v.origin.z &&
                  !b.sentryThrow.disposal,"aim above gun before release");
            forwardDir=(look-v.origin-v.view_ofs).Normalize();
            releaseSentryThrow(&b);
            check(command.empty() && b.nadePrimed,"keep fuse during aim");
            b.f_think_time=release+.01f;BotCheckPrimedGrenade(&b);aimSentryThrow(&b);
            releaseSentryThrow(&b);
            check(!b.nadePrimed && !b.sentryThrow.gun && command=="-gren2" &&
                  !considerSentryThrow(&b),"release grenade once, then cool down");
        }
        for(int cls:{TFC_CLASS_CIVILIAN,TFC_CLASS_SCOUT}){
            enter(cls,tm);b.grenades[1]=2;
            check(!considerSentryThrow(&b) && command.empty(),"no invented payload");
        }
        for(int cls:{TFC_CLASS_ENGINEER,TFC_CLASS_HWGUY,TFC_CLASS_DEMOMAN,TFC_CLASS_PYRO,TFC_CLASS_SOLDIER}){
            enter(cls,tm);b.grenades[0]=0;b.grenades[1]=1;
            if(cls==TFC_CLASS_DEMOMAN || cls==TFC_CLASS_HWGUY)locate(409);
            check(considerSentryThrow(&b) && command=="+gren2","secondary damage grenade");
            b.f_think_time+=3.71f;BotCheckPrimedGrenade(&b);
            check(!b.nadePrimed && !b.sentryThrow.gun,"suspended controller fuse deadline");
        }
        enter(TFC_CLASS_MEDIC,tm);b.grenades[0]=0;b.grenades[1]=1;
        check(!considerSentryThrow(&b),"preserve conc");
        enter(TFC_CLASS_SPY,tm);b.grenades[0]=0;b.grenades[1]=1;
        check(!considerSentryThrow(&b),"preserve gas");
        enter(TFC_CLASS_SOLDIER,tm);b.bot_has_flag=true;
        v.velocity=Vector(250,0,0);b.f_move_speed=250;
        check(considerSentryThrow(&b),"carrier toss against a sentry ahead");
        aimSentryThrow(&b);forwardDir=(look-v.origin-v.view_ofs).Normalize();
        releaseSentryThrow(&b);
        check(!b.nadePrimed && b.f_move_speed==250,"running throw preserves momentum");
        enter(TFC_CLASS_SOLDIER,tm);b.bot_has_flag=true;v.velocity=Vector(0,250,0);
        check(!considerSentryThrow(&b),"do not break route to throw sideways");
        enter(TFC_CLASS_SPY,tm);
        b.disguise_state=DISGUISE_NONE;costume=-1;
        check(considerSentryThrow(&b),"undisguised Spy starts a lob");
        b.f_think_time+=.20f;aimSentryThrow(&b);
        forwardDir=(look-v.origin-v.view_ofs).Normalize();command.clear();
        releaseSentryThrow(&b);
        check(command.empty() && b.nadePrimed,"unhurt Spy times fuse even when exposed");
        b.f_think_time=b.primeTime+4.f-b.sentryThrow.flight+.01f;
        aimSentryThrow(&b);releaseSentryThrow(&b);
        check(!b.nadePrimed,"unhurt Spy releases on time");
        enter(TFC_CLASS_SPY,tm);
        gun.v.origin.z+=113;gun.v.absmin.z+=113;gun.v.absmax.z+=113;
        forwardDir=(gun.v.origin-v.origin-v.view_ofs).Normalize();
        check(considerSentryThrow(&b),"raised sentry");
        v.origin.y+=36;v.velocity.y=128;
        b.f_think_time+=.65f;aimSentryThrow(&b);releaseSentryThrow(&b);
        check(!b.sentryThrow.disposal && b.nadePrimed && std::hypot(b.f_move_speed,b.f_side_speed)>60,
            "strafe during the fuse");
        b.f_think_time=b.primeTime+4.f-b.sentryThrow.flight+.09f;
        forwardDir=Vector(1,0,0);aimSentryThrow(&b);releaseSentryThrow(&b);
        check(b.nadePrimed && look.z>gun.v.origin.z,"never snap a late throw into a ledge");
        forwardDir=(look-v.origin-v.view_ofs).Normalize();
        releaseSentryThrow(&b);
        check(!b.nadePrimed && std::hypot(b.f_move_speed,b.f_side_speed)>60,"moving release");
        enter(TFC_CLASS_MEDIC,tm);locate(158);
        check(!considerSentryThrow(&b),"self blast range");
        enter(TFC_CLASS_MEDIC,tm);locate(477);
        check(considerSentryThrow(&b),"near-side splash reaches a sentry beyond the direct arc");
        command.clear();b.f_think_time+=.45f;BotReleasePrimedGrenade(&b);
        b.f_think_time+=.5f;b.grenades[0]=1;
        check(!considerSentryThrow(&b),"an early release still has a live fuse");
        b.f_think_time+=3.25f;
        check(considerSentryThrow(&b),"safe repeat throw against surviving sentry");
        enter(TFC_CLASS_MEDIC,tm);locate(651);
        check(!considerSentryThrow(&b),"unreachable gun");
        enter(TFC_CLASS_MEDIC,tm);overhead=true;
        Vector exposed;
        check(exposedGun(&b,&gun,exposed) && !considerSentryThrow(&b),
              "low ceiling rejects both arcs despite direct sight");overhead=false;
        enter(TFC_CLASS_MEDIC,tm);shut=true;
        check(!considerSentryThrow(&b),"gun behind a wall");shut=false;
        enter(TFC_CLASS_MEDIC,tm);gun.v.team=tm+1;
        check(!considerSentryThrow(&b),"friendly sentry");
        enter(TFC_CLASS_MEDIC,tm);team_allies[tm]=1<<(1-tm);
        check(!considerSentryThrow(&b),"allied sentry");team_allies[tm]=0;
        enter(TFC_CLASS_SOLDIER,tm);bot_use_grenades=0;
        check(!considerSentryThrow(&b),"server disables throwing");bot_use_grenades=2;
        enter(TFC_CLASS_SOLDIER,tm);m.held=1;
        check(!considerSentryThrow(&b),"preserve jump grenade");m.held=0;
        enter(TFC_CLASS_SOLDIER,tm);
        auto old=other;other={};other.v.team=tm+1;other.v.health=100;
        other.v.origin=gun.v.origin;world.maxClients=1;
        check(!considerSentryThrow(&b),"teammate in blast radius");
        world.maxClients=0;other=old;
        enter(TFC_CLASS_SOLDIER,tm);
        check(considerSentryThrow(&b),"setup for late teammate");
        other={};other.v.team=tm+1;other.v.health=100;
        other.v.origin=gun.v.origin;world.maxClients=1;
        b.f_think_time+=.18f;aimSentryThrow(&b);
        check(b.sentryThrow.disposal && std::fabs(look.y)>200,"redirect away from late teammate");
        world.maxClients=0;other=old;
        enter(TFC_CLASS_SOLDIER,tm);
        check(considerSentryThrow(&b),"throw setup before slot reuse");
        ++gun.serialnumber;b.f_think_time+=.2f;
        aimSentryThrow(&b);
        check(b.sentryThrow.disposal && std::fabs(look.y)>200,"safe diversion after target lost");
        forwardDir=(look-v.origin-v.view_ofs).Normalize();
        releaseSentryThrow(&b);check(!b.nadePrimed,"release diverted grenade");
    }
    gunEnt=boxGun=nullptr;costume=-1;spyFrags[0]={};world.pStringBase=base;
    std::cout<<"Both teams, eight frag classes, secondary payloads, and blocked throws passed.\n";
}
