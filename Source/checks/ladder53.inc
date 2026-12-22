// SPDX-License-Identifier: GPL-2.0-or-later
// Feed the actual route and measured locations to the two steering phases.
// The harness provides the origin and ladder contact normally supplied by TFC.
if(stage==1){
    reset(0,TFC_CLASS_ENGINEER,95);auto& v=b.pEdict->v;v.team=2;
    b.f_max_speed=300;supply[0]={};climbs[0]={};
    check(bag(&b)==270 && WaypointRouteFromTo(95,270,1)==267 &&
           WaypointRouteFromTo(267,270,1)==269 && WaypointRouteFromTo(270,95,1)==269 &&
           WaypointRouteFromTo(269,95,1)==267,"stock SG 95 uses ladder to resupply");
    Vector aim;int samples=0;
    auto frame=[&](float x,float z,bool climbing,bool up){
        v.origin=Vector(x,-1280,z);v.movetype=climbing?MOVETYPE_FLY:MOVETYPE_WALK;
        v.flags=climbing?0:FL_ONGROUND;v.button=IN_DUCK|IN_BACK;
        b.f_think_time+=.055f;
        check(hullFree(b.pEdict,v.origin,v.origin+Vector(0,0,.1f)),"ladder frame BSP clearance");
        if(!ladderExit(&b,aim))return false;
        check(up?aim.x>0:aim.x<0,"consistent direction");
        v.v_angle.y=up?0.f:180.f;
        ladderInput(&b,aim);
        check((v.button&(IN_FORWARD|IN_JUMP)) && !(v.button&(IN_BACK|IN_DUCK)),"ladder inputs");
        samples++;return true;
    };
    for(bool turn:{false,true}){
        b.current_wp=267;b.goto_wp=270;
        check(frame(-1140,-86,false,true),"approach rung");
        for(int z=-80;z<=34;z+=6){
            if(z>=-62)b.current_wp=269;
            if(turn && z>=-26)b.goto_wp=95;
            check(frame(-1111,z,true,true) && aim.z>=0,"keep climbing past waypoint");
        }
        check(frame(-1109,37,false,true),"walk across upper lip");
        check(!frame(-1095,37,false,true) && b.current_wp==269,"upper handoff");
        b.goto_wp=95;b.current_wp=267;
        check(frame(-1096,37,false,false),"enter descent");
        for(int z=32;z>=-76;z-=6)check(frame(-1111,z,true,false) && aim.z<=0,"descent");
        check(!frame(-1140,-90,false,false) && b.current_wp==267,"lower handoff");
    }
    b.current_wp=269;b.goto_wp=270;
    check(frame(-1111,-25,true,true),"fresh climb");
    b.f_think_time+=.28f;
    for(int i=0;i<7;i++){check(frame(-1111,-25,true,i<6),"blocked ladder fallback");b.f_think_time+=.14f;}
    check(supply[0].avoid==270 && supply[0].until>b.f_think_time,"avoid blocked depot");
    climbs[0]={};supply[0]={};
    b.current_team=0;check(!ladderExit(&b,aim),"Blue unaffected");
    std::cout<<"Dustbowl 2 SG 95 to metal 270 and back. "<<samples<<" ladder inputs, job switch and blocked exit."<<std::endl;
}
