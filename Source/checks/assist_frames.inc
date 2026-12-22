// SPDX-License-Identifier: GPL-2.0-or-later
// Discrete ticks instead of moving directly to the ideal detonation point.
{
    const auto pair=boostTeam;
    const auto savedRunner=runner;const auto savedView=rv;
    const auto oldState=state[1];const auto demoTime=dem.f_think_time;
    int pulses=0,cases=0;
    for(float rate:{20.f,30.f,60.f})for(int order:{0,1})for(float pace:{240.f,285.f}){
        ++cases;boostTeam=pair;rv=savedView;runner=savedRunner;
        dem.f_think_time=runner.f_think_time=demoTime;
        runner.bot_has_flag=true;state[1]=Move{};runner.current_wp=lane.node;
        rv.flags=FL_ONGROUND;rv.velocity=lane.dir*pace;rv.oldbuttons=0;
        rv.playerclass=pace<250?TFC_CLASS_SOLDIER:TFC_CLASS_MEDIC;
        rv.maxspeed=runner.f_max_speed=pace;
        rv.origin=lane.floor-lane.dir*(order?102.f:99.f);
        const float dt=1/rate;
        for(int step=0;step<rate*1.45f;step++){
            tick(dt);
            if(order)teamPlay(&dem,home,cap);
            teamPlay(&runner,home,cap);
            if(!order)teamPlay(&dem,home,cap);
            if(boostTeam.fire>=0){
                check(command=="detpipe" && boostTeam.jump>=0 && rv.velocity.z>70 &&
                      !(rv.flags&FL_ONGROUND),"only pulse after the runner leaves the ground");
                ++pulses;break;
            }
            check(command.empty(),"no early pipe command");
            if(rv.button&IN_JUMP){rv.flags=0;rv.velocity.z=248;}
            rv.oldbuttons=rv.button;
            rv.origin=rv.origin+rv.velocity*dt;
            if(!(rv.flags&FL_ONGROUND))rv.velocity.z-=800*dt;
        }
        if(boostTeam.fire<0)std::cerr<<"Assist miss node "<<lane.node<<" hz "<<rate<<" order "<<order<<" pace "<<pace<<"\n";
    }
    std::cout<<"Staggered pair "<<lane.node<<" pulse "<<pulses<<"/"<<cases<<std::endl;
    check(pulses==cases,"paired takeoff at different think rates");
    boostTeam=pair;runner=savedRunner;rv=savedView;state[1]=oldState;
    dem.f_think_time=demoTime;command.clear();pipeTeamHold[0]=demoTime+.2f;
}
