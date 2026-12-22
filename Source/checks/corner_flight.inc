// SPDX-License-Identifier: GPL-2.0-or-later
// Flight starts with an injected impulse. Integrate ordinary air-acceleration
// inputs and check the footprint each tick. Never teleport around the wall.
{
    int turnsDone=0;float maxMiss=0;
    for(int side:{-1,1})for(auto boost:{Rocket,HandFrag,HandConc,Combo})for(int hz:{30,60,100}){
        bool rocket=boost==Rocket || boost==Combo;
        setup(rocket?TFC_CLASS_SOLDIER:boost==HandConc?TFC_CLASS_MEDIC:TFC_CLASS_SPY,4,0);
        b.bot_has_flag=true;b.grenades[0]=b.grenades[1]=1;v.armorvalue=200;
        b.current_weapon={TF_WEAPON_RPG,4,15,0};
        m=Move{};m.goal=8;m.team=0;lastRocket[0]={};
        float height=boost==Combo?290.f:155.f;
        curveWall=2;
        check(!take(&b,m,4,8,boost,height,true) && !m.held,"never prime at a sealed wall");
        curveWall=side;
        check(!arcClear(&b,wp(4),wp(8),height) && take(&b,m,4,8,boost,height,true) &&
              m.bow.y*side>48,"full hull follows the open side of the corner");
        Vector heading=(launchAim(m,wp(8))-wp(4)).Normalize();
        v.velocity=heading*runningSpeed(&b);
        if(boost!=Rocket)b.f_think_time=m.prime+concTime(wp(8)-wp(4))+.01f;
        check(jumpRun(&b,m) && m.mode==Air && (v.button&IN_JUMP),"valid corner takeoff");
        const float dt=1.f/hz,time=2*std::sqrt(m.peak/400.f);
        const float length=std::hypot(480.f,m.bow.Length2D()*2.3f);
        v.flags=0;v.origin=m.start;v.velocity=heading*(length/time);v.velocity.z=time*400;
        m.shot=rocket;release(&b,m);
        int bends=0;
        for(int tick=1;tick<=int(time*hz);tick++){
            b.f_think_time=m.jump+.13f+tick*dt;
            v.button=0;
            if(followBend(&b,m,wp(8)))++bends;
            else airSteer(&b,wp(8),true);
            float yaw=v.v_angle.y*.017453293f;
            Vector input=Vector(std::cos(yaw),std::sin(yaw),0)*b.f_move_speed+
                         Vector(std::sin(yaw),-std::cos(yaw),0)*b.f_side_speed;
            const float speed=std::min(input.Length2D(),b.f_max_speed);
            if(speed>.01f){
                auto unit=input.Normalize();
                const float accel=std::min(speed*10.f*dt,std::min(30.f,speed)-DotProduct(unit,v.velocity));
                v.velocity=v.velocity+unit*std::max(0.f,accel);
            }
            Vector next=v.origin+v.velocity*dt-Vector(0,0,400*dt*dt);
            check(v.velocity.x>0 && hullFree(b.pEdict,v.origin+Vector(0,0,2),next+Vector(0,0,2)),
                  "banked flight clears the corner with forward momentum");
            v.origin=next;v.velocity.z-=800*dt;
            v.v_angle.y=std::atan2(v.velocity.y,v.velocity.x)*57.29578f;
        }
        float miss=(v.origin-wp(8)).Length2D();
        if(miss>34)std::cerr<<"Landing error "<<miss<<" type "<<boost<<" rate "<<hz<<" s "<<side<<std::endl;
        maxMiss=std::max(miss,maxMiss);
        check(bends>hz/2 && miss<=34,"turn toward the pad, finish within its footprint");
        ++turnsDone;curveWall=0;
    }
    m=Move{};curveWall=0;
    std::cout<<"Banked trajectories "<<turnsDone<<" max landing error "<<maxMiss<<" units."<<std::endl;
}
