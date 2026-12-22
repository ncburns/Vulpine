// SPDX-License-Identifier: GPL-2.0-or-later
// Approach the first objective's reachable gun positions with residual
// speed and a changing view angle. Do not start on the build marker.
            if(!stage && tm){
                auto original=b;auto view=v;auto aim=forwardDir,oldLook=look;
                auto oldAck=receipts[0];int issued=0,total=0,worst=0;
                for(int id:{96,496,505}){
                    pathProbe(1,id);
                    for(int k=0;k<8;++k){
                        b=original;v=view;
                        float angle=k*.78539816f;
                        Vector approach(std::cos(angle),std::sin(angle),0);
                        Vector start=wp(id)+approach*82.f;
                        if(!dryCorridor(&b,start,wp(id)))continue;
                        ++total;v.origin=start;b.current_wp=id;b.goto_wp=id;
                        b.jobType[0]=JOB_BUILD_SENTRY;auto& task=b.job[0];task={};task.waypoint=id;
                        auto& win=windows[0];win={};builds[0]={};walks[0]={};turns[0]={};
                        v.velocity=approach*(-190.f);v.v_angle.y=angle*57.29578f;
                        forwardDir=approach;command.clear();
                        int tick=0;
                        for(;tick<60 && !task.phase;tick++){
                            b.f_think_time+=.04f;v.button=0;
                            flowRoute(&b);
                            check(buildTrip(&b) && closeBuild(&b) && (walkingAim(&b)-wp(id)).Length()<1,
                                   "no lane drift on a build approach");
                            float yaw=v.v_angle.y;
                            if(buildWindow(&b,task)!=JOB_UNDERWAY)break;
                            if(task.phase)break;
                            auto ray=look-v.origin-v.view_ofs;
                            float turn=std::remainder(std::atan2(ray.y,ray.x)*57.29578f-yaw,360.f);
                            v.v_angle.y+=std::clamp(turn,-14.f,14.f);
                            reproject(&b,yaw);
                            float rad=v.v_angle.y*.017453293f;
                            forwardDir=Vector(std::cos(rad),std::sin(rad),0);
                            auto cmd=forwardDir*b.f_move_speed+Vector(forwardDir.y,-forwardDir.x,0)*b.f_side_speed;
                            v.velocity=v.velocity*.44f+cmd*.56f;
                            v.origin=v.origin+v.velocity*.04f;
                        }
                        worst=std::max(worst,tick);
                        if(task.phase==1 && command=="build" && cmdArg=="2" && win.attempt==0 &&
                           v.velocity.Length2D()<=15 && (win.expected-v.origin).Length2D()>63)++issued;
                        else std::cerr<<"SG miss "<<id<<" input "<<k<<" t "<<tick<<" tries "<<win.attempt<<std::endl;
                    }
                }
                std::cout<<"Moving Engineer first cap "<<issued<<"/"<<total<<" max ticks "<<worst<<std::endl;
                check(issued==total && total>=6,"moving Engineer aligns and issues first command without a retry");
                b=original;v=view;forwardDir=aim;look=oldLook;receipts[0]=oldAck;
                command.clear();windows[0]={};builds[0]={};walks[0]={};turns[0]={};
            }
