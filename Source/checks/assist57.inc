// SPDX-License-Identifier: GPL-2.0-or-later
// FG5.7. Sweep real clear lanes, with synthetic Soldier speeds and
// simple frame integration. The launch impulse is never simulated.
{
    const auto baseline=boostTeam;
    const auto old=rv;const int priorWP=runner.current_wp;
    const auto oldState=state[1];const float pace=runner.f_max_speed;
    const float savedTime=dem.f_think_time;
    const auto oldCharges=runner.grenades[0];
    rv.playerclass=TFC_CLASS_SOLDIER;rv.maxspeed=runner.f_max_speed=240;rv.armorvalue=170;rv.health=99;
    rv.v_angle.y=0;rv.oldbuttons=0;rv.flags=FL_ONGROUND;
    runner.grenades[0]=1;runner.current_wp=cap; // stale goal, direct distance zero
    runner.current_weapon.iId=TF_WEAPON_RPG;runner.current_weapon.iClip=3;
    const auto dir=lane.dir;const Vector side(-dir.y,dir.x,0);
    int jumps=0,offsets=0;
    for(int tcase=0;tcase<4;++tcase){
        boostTeam=baseline;
        boostTeam.at=dem.f_think_time;boostTeam.deadline=boostTeam.at+16;
        if(tcase==0)boostTeam.ready=boostTeam.at-.05f;
        rv.origin=lane.floor-dir*(tcase==1?12.f:99.f);
        rv.velocity=tcase==1?side*108:dir*240;
        for(float d:{55.f,-55.f,32.f,-32.f,17.f,-17.f}){
            if(tcase<2)break;
            Vector test=rv.origin+side*d;
            if(firingWalk(&runner,test,lane.floor-dir*105)){
                rv.origin=test;rv.velocity=side*(d>0?-100.f:100.f);++offsets;break;
            }
        }
        const float dt=tcase==3?.033f:.02f;
        for(int k=0;k<180;++k){
            tick(dt);
            check(teamPlay(&dem,home,cap) && command.empty(),"maintain setup without early pulse");
            bool ok=teamPlay(&runner,home,cap);
            if(!ok)std::cerr<<"lane "<<lane.node<<" case "<<tcase<<" frame "<<k<<" along "<<DotProduct(rv.origin-lane.floor,dir)<<" drift "<<DotProduct(rv.origin-lane.floor,side)<<" speed "<<rv.velocity.Length2D()<<std::endl;
            check(ok && boostTeam.runner==&runner,"Soldier accepts from a visible lane despite stale waypoint");
            if(rv.button&IN_JUMP){
                ++jumps;
                check(grounded(&runner) && !canPulse(boostTeam,dem.f_think_time),"no detonation on jump command");
                float speed=DotProduct(rv.velocity,dir);
                float left=lane.offset-DotProduct(rv.origin-lane.floor,dir);
                check(speed>145 && left>0 && left/speed<.09f,"timed run-up with momentum");
                rv.flags=0;rv.velocity.z=230;
                float elapsed=left/speed;
                rv.origin=rv.origin+rv.velocity*elapsed;
                tick(elapsed);
                check(teamPlay(&runner,home,cap) && canPulse(boostTeam,dem.f_think_time),"rising Soldier in verified pulse window");
                rv.flags=FL_ONGROUND;break;
            }
            rv.velocity=Vector(runner.f_move_speed,-runner.f_side_speed,0);
            rv.origin=rv.origin+rv.velocity*dt;
        }
    }
    check(jumps==4 && offsets==2,"all Soldier approaches and side angles");
    std::cout<<"Soldier lane "<<lane.node<<" aligned "<<jumps<<"/4, lateral "<<offsets<<std::endl;
    boostTeam=baseline;rv=old;runner.current_wp=priorWP;runner.f_max_speed=pace;
    runner.grenades[0]=oldCharges;runner.current_weapon={};state[1]=oldState;
    runner.f_think_time=dem.f_think_time=savedTime;
}
