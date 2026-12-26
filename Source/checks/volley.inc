// SPDX-License-Identifier: GPL-2.0-or-later
// Two independent shooters. Keep the support angle stable while the fuse
// runs. Give the survivor a fresh check if the first grenade misses.
{
    enter(TFC_CLASS_MEDIC,tm);
    reset(1,TFC_CLASS_SOLDIER,0);
    auto& wing=bots[1];auto& w=wing.pEdict->v;
    state[1]={};state[1].team=tm;state[1].player=wing.pEdict;
    wing.current_team=tm;w.team=tm+1;w.origin=Vector(0,44,36);w.flags=FL_ONGROUND;
    wing.grenades[0]=2;wing.f_think_time=60.03f;wing.f_max_speed=w.maxspeed=240;
    wing.current_wp=-1;wing.current_weapon.iId=TF_WEAPON_RPG;wing.current_weapon.iClip=4;
    wing.current_weapon.iAmmo1=10;
    check(considerSentryThrow(&b) && pendingThrow(&wing,&gun),"leader claims a real throw");
    command.clear();
    check(!considerSentryThrow(&wing) && command.empty(),"ally withholds duplicate grenade");
    GunAim aim{&gun,gun.serialnumber,gun.v.origin,true};
    check(keepGunRange(&wing,aim) && volleys[0].partner==1 && volleys[0].angle.y>w.origin.y+60 &&
          std::fabs(wing.f_side_speed)>50,"ally moves to a different safe firing angle");
    auto angle=volleys[0].angle;
    w.origin=angle;wing.f_think_time+=.14f;
    check(keepGunRange(&wing,aim) && (volleys[0].angle-angle).Length()<1 &&
          std::fabs(wing.f_side_speed)<1,"hold selected angle without drifting");
    wing.bot_has_flag=true;
    check(!crossfire(&wing,aim,w.origin,Vector(1,0,0)),"never divert carrier for a supporting angle");
    wing.bot_has_flag=false;
    b.f_think_time=63.4f;BotReleasePrimedGrenade(&b);v.health=0;
    wing.f_think_time=63.92f;command.clear();
    check(!volleyFull(&wing,&gun),"second shooter can lob at a healthy gun after stagger");
    gun.v.health=90;
    check(!considerSentryThrow(&wing) && command.empty(),"grenade in flight survives thrower death");
    wing.f_think_time=64.17f;gun.v.health=0;
    check(!considerSentryThrow(&wing) && command.empty(),"no grenade needed on a destroyed gun");
    gun.v.health=50;wing.f_think_time+=.12f;forwardDir=(gun.v.origin-w.origin-w.view_ofs).Normalize();
    check(considerSentryThrow(&wing) && command=="+gren1","a fresh angle can finish a surviving gun");
    w.health=0;v.health=100;b.f_think_time=64.3f;
    check(!pendingThrow(&b,&gun),"loss before release frees this target");
    gun.v.health=150;wing.is_used=false;state[1]={};volleys[0]=volleys[1]={};
    std::cout<<"Sentry support angle, fuse, and follow-up checks passed for team "<<tm+1<<".\n";
}
