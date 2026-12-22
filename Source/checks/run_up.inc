// SPDX-License-Identifier: GPL-2.0-or-later
{
    int launches=0;
    for(int tm:{0,1})for(auto kind:{HandConc,HandFrag}){
        const int cls=kind==HandConc?TFC_CLASS_MEDIC:TFC_CLASS_SPY;
        auto prepare=[&](){
            setup(cls,6,tm);b.grenades[0]=b.grenades[1]=1;
            m=Move{};m.goal=10;m.team=tm;
            check(take(&b,m,6,10,kind,155,true),"prime on a level running lane");
        };
        for(int rate:{10,20,50,100}){
            prepare();v.velocity=Vector(260,0,0);
            float jumped=0;
            for(int tick=3*rate;tick<4*rate;++tick){
                float age=float(tick)/rate;b.f_think_time=m.prime+age;v.button=0;
                check(jumpRun(&b,m),"stay committed through impulse");
                if(v.button&IN_JUMP){
                    check(!jumped && age>=3.58f && age<3.77f,"one early pulse");
                    v.flags=0;v.velocity.z=240;jumped=age;
                }
                if(jumped)check(b.f_move_speed>0,"continue carrying speed into impulse");
            }
            check(jumped>0 && m.mode==Air,"valid running takeoff");
            ++launches;
        }
        for(Vector speed:{Vector(0,0,0),Vector(-260,0,0),Vector(50,250,0),Vector(260,0,0)}){
            prepare();v.velocity=speed;b.f_think_time=m.prime+(speed.x>200?3.81f:3.68f);
            jumpRun(&b,m);check(!(v.button&IN_JUMP),"reject stalled, backward, sideways, or late impulse");
        }
        setup(TFC_CLASS_MEDIC,6,tm);b.currentJob=0;b.jobType[0]=JOB_CONCUSSION_JUMP;
        auto& job=b.job[0];job.phase=1;job.waypoint=6;job.waypointTwo=10;
        b.primeTime=b.f_think_time-3.65f;
        JobConcussionJump(&b);
        check(job.phase==1 && !(v.button&IN_JUMP) && b.current_wp==6,"stock job waits for speed");
        b.f_think_time+=.02f;v.velocity=Vector(270,0,0);JobConcussionJump(&b);
        check(job.phase==2 && (v.button&IN_JUMP),"stock job uses running takeoff");
    }
    std::cout<<"Handheld timing "<<launches<<" forward takeoffs at 10 to 100 Hz.\n";
    m=Move{};
}
