// SPDX-License-Identifier: GPL-2.0-or-later
// Vulpine on the B3 world and traced brush hulls. No TFC server is emulated.
        if(stage==0){
            setup(TFC_CLASS_ENGINEER,190,1);
            reset(1,TFC_CLASS_ENGINEER,190);
            for(int i=0;i<2;i++){
                auto& x=bots[i];
                x.jobType[0]=JOB_BUILD_SENTRY;x.currentJob=0;x.job[0].waypoint=190;
                x.pEdict->v.flags=FL_ONGROUND;x.m_rgAmmo[3]=200;
                windows[i]={};intake[i]={};builds[i]={};
            }
            for(int i=0;i<2;i++){
                int side=i?1:-1;auto& x=bots[i];auto& gate=x.job[0];
                Vector dir(float(side),0,0);
                for(int k=0;k<5;k++){
                    auto s=bayStand(side,k);
                    check(walkway(&x,s,s+dir*64),"Intake window has a dry support footprint");
                    check(clear(s,s+dir*170),"Intake gun sightline exits through opening");
                }
                forwardDir=dir;command.clear();
                buildWindow(&x,gate);
                check(intake[i].side==side && command.empty() &&
                      std::hypot(x.f_move_speed,x.f_side_speed)>0,"claim separate Intake windows and leave shared marker");
                x.pEdict->v.origin=bayStand(side,0);x.f_think_time+=.2f;
                buildWindow(&x,gate);x.f_think_time+=.21f;buildWindow(&x,gate);
                check(command=="build" && cmdArg=="2" && gate.phase==1 &&
                  (windows[i].expected-bayStand(side,0)-dir*64).Length()<1,"dispatch the build at the correct window");
                command.clear();x.f_think_time+=.56f;buildWindow(&x,gate);
                check(command=="build" && windows[i].repeated,"retry unacknowledged command once");
                command.clear();x.f_think_time+=.24f;buildWindow(&x,gate);
                check(command.empty(),"no repeated command spam");
            }
            check(freeBay(&bots[2])==0,"both windows reserved");
            bots[1].is_used=false;windows[0]={};windows[1]={};intake[0]={};intake[1]={};
        }
        {
            setup(TFC_CLASS_DEMOMAN,approachPad(stage+3),1);
            places[0]=Placement{};traps[0]=Trap{};
            v.origin=wp(stage+3);
            b.current_weapon.iId=TF_WEAPON_PL;b.current_weapon.iClip=5;
            job_struct cap{};cap.waypoint=post;
            holdCap(&b,cap);
            check(!(v.button&IN_ATTACK) && (places[0].pose-wp(stage+3)).Length2D()>=minimumSetback &&
                std::hypot(b.f_move_speed,b.f_side_speed)>0,"leave centre of capture point before firing");
        }
