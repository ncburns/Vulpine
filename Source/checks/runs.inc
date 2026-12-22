// SPDX-License-Identifier: GPL-2.0-or-later
// Intake, Turbines and Spillway. A failed first choice (closed gate)
// must be retried. Compute actual next hops through each selected lane.
        {
            lastLane[stage]={};
            int distinct[3]{-1,-1,-1};
            int runs=stage==1?3:2;
            for(int pass=0;pass<runs;pass++){
                setup(TFC_CLASS_MEDIC,stage,0);b.bot_has_flag=true;
                b.f_think_time+=pass*18;m.chosen=true;b.goto_wp=-1;b.branch_waypoint=-1;b.lastgoto_wp=-1;
                shut=true;runFlag(&b,m);shut=false;
                b.f_think_time+=.53f;runFlag(&b,m);
                int via=b.branch_waypoint;
                check(via>=0 && b.lastgoto_wp==stage+3 && via==m.laneVia,"commit usable lane after door opens");
                for(int k=0;k<pass;k++)check(distinct[k]!=via,"distinct consecutive route");
                distinct[pass]=via;
                // Simulate a temporary job clearing stock navigation fields.
                b.goto_wp=-1;b.lastgoto_wp=-1;b.branch_waypoint=-1;
                b.f_think_time+=.1f;runFlag(&b,m);
                check(b.branch_waypoint==via && b.lastgoto_wp==stage+3,"recover lane after task interruption");
                int n=0;
                for(int cur=stage;cur!=via && n++<96;){
                    int next=WaypointRouteFromTo(cur,via,0);
                    check(indexOK(next) && WaypointAvailable(next,0) && next!=cur,"active branch reaches named split");
                    cur=next;
                }
                check(n>0 && n<96,"bounded path to split");
                v.origin=wp(via);b.current_wp=via;b.f_think_time+=.1f;
                runFlag(&b,m);
                check(b.branch_waypoint==-1 && b.goto_wp==stage+3,"resume shortest path at split");
            }
            std::cout<<"Stage "<<stage+1<<" committed route choices";
            for(int i=0;i<runs;i++)std::cout<<" "<<distinct[i];
            std::cout<<std::endl;
        }
        {
            const int arrival=std::array<int,3>{114,245,514}[stage];
            for(int cls:{TFC_CLASS_SOLDIER,TFC_CLASS_MEDIC,TFC_CLASS_DEMOMAN,TFC_CLASS_SPY}){
                setup(cls,arrival,0);b.bot_has_flag=true;b.enemy.ptr=&other;
                b.grenades[0]=b.grenades[1]=1;
                m.chosen=true;m.cooldown=200;
                if(cls==TFC_CLASS_SOLDIER){b.current_weapon.iId=TF_WEAPON_RPG;b.current_weapon.iClip=1;}
                v.flags=0;v.velocity=Vector(220,0,-20);v.origin.z+=3;
                drive(&b);check(m.mode==Free,"no airborne takeoff");
                v.flags=FL_ONGROUND;v.oldbuttons=IN_JUMP;v.button=0;v.origin=wp(arrival);
                b.f_think_time+=.02f;drive(&b);
                check(m.mode==RunUp && m.land==stage+3 && !(v.button&IN_JUMP),"reserve ground frame after arriving by hop");
                v.oldbuttons=0;v.button=0;b.f_think_time+=.026f;
                drive(&b);
                if(cls==TFC_CLASS_SOLDIER)check(m.mode==Air && v.button&IN_JUMP,"rocket jump after held jump release");
                else check(command==(cls==TFC_CLASS_MEDIC?"+gren2":"+gren1"),"prime through visible enemy on landing");
            }
        }
        {
            entvars_t runner{};float eta=-1;
            Vector mid=wp(stage+3);
            for(int speed:{180,320,670}){
                runner.origin=mid+Vector(0,-(96.f+speed*.077f),0);runner.velocity=Vector(0,float(speed),0);
                check(entersPad(stage+3,runner,eta) && eta>.074f && eta<.08f,"predicted crossing before capture");
                runner.velocity.y*=-1;check(!entersPad(stage+3,runner,eta),"do not detonate on retreat");
                runner.origin=mid+Vector(110,-120,0);runner.velocity=Vector(0,float(speed),0);
                check(!entersPad(stage+3,runner,eta),"lateral pass outside capture zone");
            }
            runner.origin=mid+Vector(0,0,55);runner.velocity=Vector(0,0,-440);
            check(entersPad(stage+3,runner,eta) && eta>0,"predict descending runner");
        }
