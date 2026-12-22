// SPDX-License-Identifier: GPL-2.0-or-later
{
    int trials=0,ticks=0;bool left=false,right=false;
    for(int tm:{0,1})for(int cls=1;cls<=9;cls++)for(int speed:{0,220,390}){
        int sign=tm?-1:1,start=tm?11:2,goal=tm?1:12;
        setup(cls,start,tm);b.goto_wp=b.lastgoto_wp=goal;
        b.f_current_wp_deadline=70;b.f_shortcutCheckTime=b.f_side_route_time=70;
        b.f_think_time+=cls*.37f;
        v.origin=wp(start)+Vector(122*sign,tm?-59:59,0);
        v.velocity=Vector(speed*sign,0,0);
        v.v_angle.y=tm?180:0;
        forwardDir=Vector(sign,0,0);walks[0]={};turns[0]={};
        ++trials;
        for(int i=0;i<100 && std::fabs(v.origin.x-wp(goal).x)>145;++i){
            b.f_think_time+=.05f;v.button=0;
            if(speed==390)v.origin.z=36.125f+37*std::sin((i%10)*.314159f);
            v.flags=(speed==390 && i%10)?0:FL_ONGROUND;
            int prev=b.current_wp;
            check(NavigateRelay(&b,false),"long path keeps the job");
            Vector p=walkingAim(&b);
            left|=p.y< -2;right|=p.y>2;
            const float yaw=v.ideal_yaw*.01745329252f;
            check((b.current_wp-prev)*sign>=0 && (p.x-v.origin.x)*sign>0 &&
                  std::cos(yaw)*sign>.55f && b.f_move_speed>0,
                  "no backward steering or stops after an off-center pass");
            ++ticks;
            Vector dir=p-v.origin;dir.z=0;
            v.velocity=dir.Normalize()*float(speed?speed:250);
            v.origin=v.origin+v.velocity*.05f;
        }
        check(std::fabs(v.origin.x-wp(goal).x)<=145 && b.goto_wp==goal,"keeps the destination");
    }
    check(left && right,"varied lines without changing the graph");
    auto prepare=[&](){
        setup(TFC_CLASS_SOLDIER,2,0);b.goto_wp=b.lastgoto_wp=12;
        v.origin=wp(2)+Vector(105,0,0);walks[0]={};turns[0]={};
    };
    for(int flag:{W_FL_LADDER,W_FL_WALK,W_FL_LIFT,W_FL_PATHCHECK,W_FL_JUMP,W_FL_CROUCH,W_FL_TFC_JUMP}){
        prepare();waypoints[3].flags=flag;flowRoute(&b);
        check(b.current_wp==2,"preserve required actions");
        waypoints[3].flags=0;
    }
    prepare();hole=true;flowRoute(&b);hole=false;check(b.current_wp==2,"no unsupported shortcut");
    prepare();shutHull=true;flowRoute(&b);shutHull=false;check(b.current_wp==2,"no sweep through wall");
    prepare();b.branch_waypoint=4;flowRoute(&b);check(b.current_wp==4,"preserve chosen branch");
    prepare();b.jobType[0]=JOB_CONCUSSION_JUMP;flowRoute(&b);check(b.current_wp==2,"preserve run-up");
    prepare();b.f_current_wp_deadline=b.f_think_time-.01f;b.f_shortcutCheckTime=b.f_side_route_time=95;
    check(NavigateRelay(&b,false) && b.current_wp>2,"a timed-out missed marker can recover forward");
    const auto p=walkingAim(&b);b.f_think_time+=.02f;flowRoute(&b);
    check((walkingAim(&b)-p).Length()<.01f,"steady lane across ticks");
    std::cout<<"Open lanes "<<trials<<" passes, "<<ticks<<" steering ticks, both directions.\n";
    walks[0]={};turns[0]={};
}
