// SPDX-License-Identifier: GPL-2.0-or-later
// Real B3 floors and visibility. Projectile motion is injected.
        {
            setup(TFC_CLASS_DEMOMAN,post,1);
            places[0]={};series=nullptr;seriesN=0;
            b.current_weapon.iId=TF_WEAPON_PL;b.current_weapon.iClip=5;
            job_struct j{};j.waypoint=post;
            b.current_wp=approachPad(stage+3);v.origin=wp(b.current_wp);
            holdCap(&b,j);
            auto& p=places[0];auto& r=traps[0];
            auto shoot=[&](){
                check(p.picked && (p.pose-r.base).Length2D()>=minimumSetback,"new ranged pad stance");
                v.flags=FL_ONGROUND|FL_DUCKING;v.origin=p.pose-Vector(0,0,18);v.view_ofs.z=12;
                forwardDir=Vector(0,1,0);holdCap(&b,j);
                Vector aimed=(look-v.origin-v.view_ofs).Normalize();
                forwardDir=Vector(-aimed.x,-aimed.y,aimed.z);
                holdCap(&b,j);check(!(v.button&IN_ATTACK),"reject reversed yaw even when looking down");
                forwardDir=aimed;holdCap(&b,j);
                check((v.button&IN_ATTACK) && r.shotAt>=0 && r.shot.precise,"shot submitted at matched pitch and yaw");
            };
            shoot();
            auto first=p.pose;
            float angle=r.shot.pitch;
            edict_t series51[2]{};
            auto& mis=series51[0].v;mis.owner=b.pEdict;
            mis.origin=r.shot.from+r.shot.line*602.f;mis.origin.z=r.base.z;
            mis.velocity=Vector(40,0,0);series=series51;pipes=seriesN=1;
            b.f_think_time+=1.31f;holdCap(&b,j);
            check(r.shotAt>=0 && !r.shot.measured && !(v.button&IN_ATTACK),"track moving overshoot beyond old limit");
            mis.velocity=Vector(0,0,0);b.f_think_time+=.27f;holdCap(&b,j);
            check(r.shot.measured && r.shot.reach>600 && r.failed==1 && !p.count &&
                  (p.pose-first).Length2D()>27,"carry large miss into relocated stance");
            b.f_think_time+=.3f;shoot();
            check(r.shot.pitch>angle+3,"next shot steeper after overshoot");
            auto& hit=series51[1].v;hit.owner=b.pEdict;hit.origin=r.desired;
            pipes=seriesN=2;b.f_think_time+=.51f;holdCap(&b,j);
            check(p.count==1 && r.shotAt<0 && r.shot.tracked==series51+1,"new owned pipe counts independently of prior miss");
            hit.waterlevel=1;int bits=0;
            check(pipeLayout(&b,r.base,frontOfCap(stage),8,bits,true)==0,"reject submerged round inside target radius");
            series=nullptr;pipes=seriesN=0;
            std::cout<<"B3 cap "<<stage+1<<" measured long roll, relocation, pitch correction and dry-hit check passed."<<std::endl;
        }
        if(stage==1){
            for(float delta:{-56.f,0.f,54.f}){
                setup(TFC_CLASS_DEMOMAN,245,1);
                places[0]={};b.current_weapon.iId=TF_WEAPON_PL;b.current_weapon.iClip=5;
                flag=edict_t{};flag.v.impulse=301;flag.v.origin=wp(245)+Vector(0,delta,-24);
                shootFlag=&flag;observe(&b,&flag);
                auto& j=b.job[0];auto& p=places[0];
                check(b.jobType[0]==JOB_DEFEND_FLAG && valid(&b,j),"Spillway supply landing drop assigned");
                guard(&b,j);
                check(p.picked && (p.pose-flag.v.origin).Length2D()>=flagMinimum &&
                    !(v.button&IN_ATTACK),"move off the flag by the Turbines supply bag");
                v.origin=p.pose-Vector(0,0,18);v.flags=FL_DUCKING|FL_ONGROUND;v.view_ofs.z=12;
                forwardDir=Vector(0,1,0);guard(&b,j);
                forwardDir=(look-v.origin-v.view_ofs).Normalize();guard(&b,j);
                check((v.button&IN_ATTACK) && forwardDir.z<-.94f,"steep crouched shot near the supply bag");
                flag.v.owner=&other;shootFlag=nullptr;
            }
            std::cout<<"Three Turbines supply-landing drops checked."<<std::endl;
        }
