// SPDX-License-Identifier: GPL-2.0-or-later
// Use the original 2fort graph, with synthetic flat flag room collision,
// straight box sightlines, and simulated player/pipe entities.
static void fortDefenseChecks(){
    using namespace vulpine::ai;
    const bool oldFlat=flat,oldWalk=canWalk,oldShut=shut;
    int clientsBefore=world.maxClients;
    auto oldOther=other;auto oldFlag=flag;
    flat=canWalk=true;shut=hole=shutHull=botdontshoot=false;hit=nullptr;
    gunEnt=boxGun=pipeEnt=series=nullptr;seriesN=pipes=world.maxClients=0;
    const float offset=36.125f-wp(vulpine::profiles::map.defend(0)).z;
    for(int i=0;i<num_waypoints;i++)waypoints[i].origin.z+=offset;
    for(int tm:{0,1}){
        int home=vulpine::profiles::map.defend(tm),stand=-1;
        for(int i=0;i<num_waypoints;i++){
            auto d=wp(i)-wp(home);
            if(vulpine::profiles::usable(i,tm) && d.Length2D()>=185 && d.Length2D()<455 &&
               std::fabs(d.z)<8 && normal(i)){stand=i;break;}
        }
        check(stand>=0,"2fort defender near own pedestal");
        reset(0,TFC_CLASS_DEMOMAN,stand);auto& b=bots[0];auto& v=b.pEdict->v;
        b.current_team=tm;v.team=tm+1;v.flags=FL_ONGROUND;
        b.f_max_speed=v.maxspeed=280;b.f_think_time=32;
        b.current_weapon.iId=TF_WEAPON_PL;b.current_weapon.iClip=5;
        b.branch_waypoint=b.goto_wp=-1;lives[0]={};syncLevel(&b);
        traps[0]={};watch[0]={};pipeTeamHold[0]=-1;state[0]={};
        flag={};flag.v.origin=wp(home)-Vector(0,0,26);
        vulpine::profiles::remember(&flag,1-tm);
        check(vulpine::profiles::defenseItem(&b,&flag),"2fort home flag confirmed");
        edict_t laid[8]{};series=laid;seriesN=pipes=8;
        for(int k=0;k<8;k++){
            float a=.78539816f*k;
            // All eight cover the pickup, outside the preferred 32-unit circle.
            laid[k].v.origin=flag.v.origin+Vector(54*std::cos(a),54*std::sin(a),-5);
            laid[k].v.owner=b.pEdict;laid[k].v.flags=FL_ONGROUND;
        }
        auto& u=watch[0];auto& r=traps[0];command.clear();
        check(guardOther(&b) && r.full && u.place.retreat && u.place.count==0 &&
              command.empty(),"2fort keep useful off-center ring and retreat");
        check(!retireOld(&b,r,true) && command.empty(),"2fort reject cleanup detonation");
        for(int k=0;k<95;k++){
            b.f_think_time+=.25f;v.button=0;
            v.origin=u.place.hide;b.current_wp=u.place.cover;
            bool watchNow=guardOther(&b);
            check(watchNow && u.live && r.full && u.place.retreat &&
                  (v.button&IN_DUCK) && !(v.button&IN_ATTACK) && trapCheck(&b) &&
                  command.empty(),"2fort hold in cover beyond retry deadline");
        }
        // A thief crossing the pedestal can turn the flag into an owned
        // item between two consecutive scans and before the next job tick.
        other={};other.v.team=2-tm;other.v.health=90;other.v.solid=SOLID_SLIDEBOX;
        other.v.playerclass=TFC_CLASS_SPY;other.v.view_ofs=Vector(0,0,28);
        other.v.origin=r.base+Vector(22,0,26);world.maxClients=1;
        flat=false;spyScene=2;
        v.origin=Vector(wp(home).x>0?100.f:330.f,wp(home).y,18);v.view_ofs.z=12;
        v.flags|=FL_DUCKING;
        check(!clear(v.origin+v.view_ofs,other.v.origin),"observer behind solid screen");
        flag.v.owner=&other;vulpine::profiles::remember(&flag,1-tm);
        r.nextScan=b.f_think_time+.045f;
        check(trapCheck(&b) && command.empty(),"2fort hidden pickup cannot bypass sight");
        check(!stopFlagTheft(&b),"no shooting through cover");
        spyScene=0;flat=true;v.origin=r.base+Vector(305,0,27);v.flags=FL_ONGROUND;v.view_ofs.z=28;
        check(trapCheck(&b) && command=="detpipe","visible pickup bypasses scan delay");
        command.clear();check(trapCheck(&b) && command.empty(),"no repeated trigger");
        series=nullptr;pipes=seriesN=0;spyScene=0;flat=true;
        v.flags=FL_ONGROUND;v.origin=other.v.origin-Vector(94,0,0);v.view_ofs.z=28;
        v.weapons=1<<TF_WEAPON_SHOTGUN;v.button=IN_JUMP;selections.clear();
        check(stopFlagTheft(&b) && !selections.empty() && selections.back()=="tf_weapon_shotgun" &&
              !(v.button&IN_JUMP),"switch from pipes to shotgun for close thief");
        b.current_weapon.iId=TF_WEAPON_SHOTGUN;b.current_weapon.iClip=4;
        forwardDir=(look-v.origin-v.view_ofs).Normalize();
        check(stopFlagTheft(&b) && b.enemy.ptr==&other && (v.button&IN_ATTACK),
              "2fort fire on the revealed Spy");
        flag.v.owner=nullptr;check(!stopFlagTheft(&b),"drop ends pursuit");
        world.maxClients=0;vulpine::profiles::carried[1-tm]={};watch[0]={};traps[0]={};b.is_used=false;
    }
    for(int i=0;i<num_waypoints;i++)waypoints[i].origin.z-=offset;
    other=oldOther;flag=oldFlag;flat=oldFlat;canWalk=oldWalk;shut=oldShut;
    world.maxClients=clientsBefore;command.clear();
    std::cout<<"2fort authored graph, both flag rooms, sustained defense, and pickup response passed.\n";
}
