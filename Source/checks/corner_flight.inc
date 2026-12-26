// Modified for Vulpine on 2026-12-24.
// SPDX-License-Identifier: GPL-2.0-or-later
// Flight starts with an injected impulse. Integrate ordinary air-acceleration
// inputs and check the footprint each tick. Never teleport around the wall.
{
    const Vector flat(600,0,0), up(600,0,165);
    check(handReleaseAge(HandFrag,flat,155)<handReleaseAge(HandFrag,flat,300),
        "a low frag uses more lead than an uphill frag");
    check(handReleaseAge(HandConc,flat,155)<handReleaseAge(HandConc,up,245),
        "an elevated landing requires a later conc");
    check(handReleaseAge(Combo,up,310)<=3.69f,"combo retains rocket margin");
    for(float s:{-1.f,1.f}){
        Vector d=bankHeading(Vector(1,0,0),Vector(1,s*2,0));
        check(d.x>.99f && d.y*s>.07f && d.y*s<.09f,
              "smooth view follows the current tangent on either side");
    }
    auto saved=shortLandings[TFC_CLASS_MEDIC];
    shortLandings[TFC_CLASS_MEDIC]={vulpineGraphRevision,flat,8,30};
    check(recentShortLanding(TFC_CLASS_MEDIC,8,flat,41) &&
        !recentShortLanding(TFC_CLASS_MEDIC,8,flat,111) &&
        !recentShortLanding(TFC_CLASS_MEDIC,8,flat,29) &&
        !recentShortLanding(TFC_CLASS_MEDIC,7,flat,41) &&
        !recentShortLanding(TFC_CLASS_MEDIC,8,flat*2,41),
        "retry memory is local and expires on time or clock reset");
    shortLandings[TFC_CLASS_MEDIC]=saved;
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
        check(!arcClear(&b,wp(4),wp(8),height) && !take(&b,m,4,8,boost,height,true) &&
              !m.held,"no Blue class primes around a blind corner");
        curveWall=0;
        check(take(&b,m,4,8,boost,height,true),"clear flight to the pad");
        curveWall=side;
        v.velocity=Vector(260,0,0);
        if(boost!=Rocket)b.f_think_time=m.prime+concTime(wp(8)-wp(4))+.01f;
        check(!jumpRun(&b,m) && !(v.button&IN_JUMP),"recheck obstruction at takeoff");
        curveWall=0;m={};m.goal=8;m.team=0;command.clear();v.button=0;
        lastRocket[0]={};b.grenades[0]=b.grenades[1]=1;
        check(take(&b,m,4,8,boost,height,true),"reopen the same lane");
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
        check(miss<=34,"turn toward the pad, finish within its footprint");
        ++turnsDone;curveWall=0;
    }
    m=Move{};curveWall=0;
    std::cout<<"Checked pad trajectories "<<turnsDone<<" max landing error "<<maxMiss<<" units."<<std::endl;
}
