// SPDX-License-Identifier: GPL-2.0-or-later
// Repeat a missed waypoint, followed by a second lateral displacement.
    {
        int trials=0,reach=0,back=0,stopped=0,steps=0,backRuns=0;
        for(int tm:{0,1})for(int cls=1;cls<=9;cls++)for(int speed:{220,275,370})
        for(int offset:{-76,-44,0,44,76}){
            int sign=tm?-1:1,start=tm?11:2,goal=tm?1:12;
            setup(cls,start,tm);b.goto_wp=b.lastgoto_wp=goal;
            b.f_current_wp_deadline=b.f_shortcutCheckTime=b.f_side_route_time=120;
            b.f_think_time+=cls*.37f;
            b.f_max_speed=v.maxspeed=speed;
            v.origin=wp(start)+Vector(121*sign,offset,0);
            v.velocity=Vector(speed*sign,0,0);v.v_angle.y=tm?180:0;
            bool shoved=false,backwards=false;
            ++trials;
            for(int i=0;i<260 && (wp(goal).x-v.origin.x)*sign>130;++i){
                ++steps;
                b.f_think_time+=.04f;v.button=0;
                auto radians=v.v_angle.y*.01745329252f;
                forwardDir=Vector(std::cos(radians),std::sin(radians),0);
                if(!shoved && (v.origin.x-wp(start).x)*sign>=512){
                    v.origin.y+=offset;shoved=true;
                }
                if(!NavigateRelay(&b,false)){++stopped;continue;}
                if(std::cos(v.ideal_yaw*.01745329252f)*sign<-.06f){
                    ++back;backwards=true;
                }
                if(b.f_move_speed<10)++stopped;
                // Kinematic driver only. Bounded yaw change, no engine acceleration.
                v.v_angle.y+=std::clamp(std::remainder(v.ideal_yaw-v.v_angle.y,360.f),-18.f,18.f);
                auto yaw=v.v_angle.y*.01745329252f;
                v.velocity=Vector(b.f_move_speed*std::cos(yaw)+b.f_side_speed*std::sin(yaw),
                                  b.f_move_speed*std::sin(yaw)-b.f_side_speed*std::cos(yaw),0);
                v.origin=v.origin+v.velocity*.04f;
            }
            if((wp(goal).x-v.origin.x)*sign<=130)++reach;
            if(backwards)++backRuns;
        }
        std::cout<<"Controlled overshoots "<<trials<<" runs, "<<reach<<" finished, "
            <<backRuns<<" commanded a reversal, "<<back<<" backward aim ticks, "<<stopped
            <<" stops, "<<steps<<" total ticks.\n";
        check(trials==270 && reach==trials && !back && !stopped,"forward progress despite off-center waypoints");
    }
