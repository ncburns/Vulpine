// SPDX-License-Identifier: GPL-2.0-or-later
// Test a real trigger with two eye heights and a timed observation.
// Set the eye-to-flag screen independently of the pipe's blast path.
{
    setup(TFC_CLASS_DEMOMAN,1,1);
    const auto priorOther=other;
    const auto oldFlag=flag;
    const auto oldItem=vulpine::profiles::carried[0];
    const auto oldWatch=watch[0];
    const auto oldTrap=traps[0];
    auto& r=traps[0];r={};
    auto& u=watch[0];u={};
    flag={};flag.v.origin=Vector(435,0,10);vulpine::profiles::remember(&flag,0);
    u.live=true;u.key=vulpine::profiles::map.serial;u.team=1;u.last=b.f_think_time;
    u.player=b.pEdict;u.spawn=b.last_spawn_time;u.flag=&flag;u.serial=flag.serialnumber;
    r.player=b.pEdict;r.ctf=r.full=r.drop=true;r.flag=&flag;r.base=flag.v.origin;
    r.spawn=b.last_spawn_time;r.refreshed=b.f_think_time;
    auto& p=u.place;p.item=&flag;p.origin=r.base;p.hide=wp(1);p.cover=1;p.check=b.f_think_time;
    p.watch=Vector(810,0,64);
    edict_t shot{};shot.v.owner=b.pEdict;shot.v.origin=r.base;shot.v.flags=FL_ONGROUND;
    series=&shot;pipes=seriesN=1;world.maxClients=1;
    other={};other.v.team=1;other.v.health=100;other.v.solid=SOLID_SLIDEBOX;
    other.v.origin=Vector(415,0,36);other.v.view_ofs.z=28;
    v.origin=wp(1)-Vector(0,0,18);v.flags|=FL_DUCKING;v.view_ofs.z=12;
    flagWall=49;
    check(postView(&b,p,wp(1))==StandingView,"low screen permits standing view");
    check(!postView(&b,p,Vector(-210,0,36)),"reject distant hide");
    holdPost(&b,p,r.base);
    check((v.button&IN_DUCK) && trapCheck(&b) && command.empty(),"no invisible crouched trigger");
    b.f_think_time+=.41f;holdPost(&b,p,r.base);
    check((v.button&IN_DUCK),"maintain concealment instead of rapid peeking");
    b.f_think_time+=1.31f;u.last=b.f_think_time;r.refreshed=b.f_think_time;holdPost(&b,p,r.base);
    check(!(v.button&IN_DUCK) && trapCheck(&b) && command.empty(),"stand command alone does not reveal a runner");
    v.origin=wp(1);v.flags=FL_ONGROUND;v.view_ofs.z=28;b.f_think_time+=.055f;
    check(trapCheck(&b) && command=="detpipe","standing peek sees an actual touch");
    command.clear();flagWall=120;b.f_think_time+=.20f;
    check(!postView(&b,p,wp(1)) && trapCheck(&b) && command.empty(),"reject full wall and no recent glimpse");
    flagWall=0;other.v.origin.x=325;other.v.velocity.x=250;b.f_think_time+=.06f;
    check(trapCheck(&b) && command.empty(),"remember closing runner outside trigger radius");
    flagWall=120;other.v.origin.x=430;other.v.velocity.x=0;b.f_think_time+=.07f;
    check(trapCheck(&b) && command.empty(),"hidden position cannot accelerate the prediction");
    b.f_think_time+=.17f;u.last=b.f_think_time;
    check(trapCheck(&b) && command=="detpipe","recent observed sprint predicts imminent flag touch");
    command.clear();flagWall=0;other.v.origin.x=325;other.v.velocity.x=250;b.f_think_time+=.25f;
    check(trapCheck(&b) && command.empty(),"second glimpse");
    flagWall=120;other.v.origin.x=435;b.f_think_time+=.41f;u.last=b.f_think_time;
    check(trapCheck(&b) && command.empty(),"stale glimpse expires");
    flagWall=0;series=nullptr;pipes=seriesN=world.maxClients=0;
    other=priorOther;flag=oldFlag;vulpine::profiles::carried[0]=oldItem;u=oldWatch;r=oldTrap;
    std::cout<<"Flag observation, actual peek, predicted touch, and stale glimpse checks passed.\n";
}
{
    for(int side:{0,1}){
        setup(TFC_CLASS_HWGUY,3,side);
        v.velocity=Vector(220,0,0);v.maxspeed=230;m.team=side;m.goal=6;
        b.bot_has_flag=true;b.grenades[0]=2;
        check(take(&b,m,3,6,HandFrag,315,true) && m.peak==82 && m.bow.Length2D()==0,
              "straight Heavy boost on flat ground");
        b.f_think_time=m.prime+concTime(wp(6)-v.origin)+.01f;
        check(jumpRun(&b,m) && m.mode==Air && (v.button&IN_JUMP),"Heavy forward impulse");
        release(&b,m);m.mode=Free;v.button=0;command.clear();
        Vector original=wp(6);
        waypoints[6].origin.z+=60;
        check(!take(&b,m,3,6,HandFrag,315,true) && command.empty(),"no Heavy jump up");
        waypoints[6].origin=original;
        v.velocity=Vector(0,230,0);
        check(!take(&b,m,3,6,HandFrag,315,true) && command.empty(),"no lateral Heavy jump");
        v.velocity=Vector(230,0,0);curveWall=1;
        check(!take(&b,m,3,6,HandFrag,315,true) && command.empty(),"no banked Heavy jumps");curveWall=0;
        v.health=30;
        check(!take(&b,m,3,6,HandFrag,315,true) && command.empty(),"Heavy preserves health");
    }
    m={};std::cout<<"Both Heavies limited to forward, low grenade boosts.\n";
}
