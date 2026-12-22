// SPDX-License-Identifier: GPL-2.0-or-later
// FG5.3. Repeat one real landing from different approaches, headings and
// spawn times. The destination and the path used to get there are distinct.
{
    const int node=std::array<int,3>{90,244,478}[stage];
    for(int dropAt:{node,stage+3,stage==1?245:-1}){
        if(dropAt<0)continue;
        Vector chosen,backup;
        int runs=0,retries=0;
        for(int start:{node,post,room,spawn,approachPad(stage+3)}){
            setup(TFC_CLASS_DEMOMAN,start,1);
            flag=edict_t{};flag.v.impulse=stage+300;flag.v.origin=wp(dropAt)-Vector(0,0,24);
            places[0]={};b.last_spawn_time=float(runs+1);v.v_angle.y=runs*73;
            auto& p=placement(&b,stage,flag.v.origin,&flag);
            auto& r=traps[0];
            bool pad=dropAt==stage+3;
            auto choose=[&](){return (pad&&padPosition(&b,p,r,stage+3))||pickPosition(&b,p);};
            check(choose(),"reachable firing lane from each start");
            if(!runs)chosen=p.pose;
            check((chosen-p.pose).Length()<.05f,"first flag stance independent of arrival");
            check((p.pose-flag.v.origin).Length2D()>=flagMinimum && floorAt(&b,p.pose),
                  "repeatable flag stance has dry support and enough setback");
            ++runs;
            if(!pad){
                p.picked=true;
                resetAim(p,r,&b);
                bool ok=choose();
                if(node==dropAt)check(ok,"retry available after a miss");
                if(ok){
                    if(!retries)backup=p.pose;
                    check((backup-p.pose).Length()<.05f && (chosen-backup).Length2D()>=32,
                          "retry avoids failed spot, irrespective of arrival");
                    ++retries;
                }
            }
            p.picked=true;
            flag.v.origin.x+=10;
            placement(&b,stage,flag.v.origin,&flag);
            check(!p.picked && !p.tries && (p.origin-flag.v.origin).Length()<.1f,"recompute for a small move");
        }
        std::cout<<"B3 stage "<<stage+1<<" drop "<<dropAt<<", "<<runs<<" starts, one post at "
            <<(chosen-wp(dropAt)).Length2D()<<" units, "<<retries<<" retries checked."<<std::endl;
    }
    places[0]={};traps[0]={};
}
if(stage==1){
    int launched=0;
    for(int flight:{0,1})for(int i=0;i<17;i++){
        // Resolve the actual tread under each off-node drop, including
        // the lower and upper landings. These are the two Turbines flights.
        Vector x=flight?Vector(2368-i*28,-976,-1330):Vector(2496,-172-i*28,-1510);
        TraceResult tr{};UTIL_TraceLine(x,x-Vector(0,0,450),ignore_monsters,b.pEdict,&tr);
        check(tr.flFraction<1 && tr.vecPlaneNormal.z>.99f,"tread or level landing");
        Vector pt=tr.vecEndPos+Vector(0,0,12),chosen;
        for(int start:{439,243}){
            setup(TFC_CLASS_DEMOMAN,start,1);
            b.current_weapon.iId=TF_WEAPON_PL;b.current_weapon.iClip=5;
            places[0]={};flag=edict_t{};flag.v.impulse=301;flag.v.origin=pt;shootFlag=&flag;
            observe(&b,&flag);
            if(!valid(&b,b.job[0]))std::cerr<<"Unassigned drop "<<flight<<" "<<i<<" from "<<start<<std::endl;
            check(b.jobType[0]==JOB_DEFEND_FLAG && valid(&b,b.job[0]),"stair drop assigned");
            auto tick=[&](){b.f_think_time+=.026f;v.button=0;guard(&b,b.job[0]);};
            tick();
            auto& p=places[0];auto& r=traps[0];
            if(start==439)chosen=p.pose;
            check(p.picked && (chosen-p.pose).Length()<.05f && !(v.button&IN_ATTACK),"same post from above and below");
            check(indexOK(p.via) && route(start,p.via,1) && firingWalk(&b,wp(p.via),p.pose),
                  "active route and supported approach to stair post");
            check((p.pose-pt).Length2D()>=flagMinimum && (p.pose-pt).Length2D()<=maximumSetback,
                  "stair distance remains in firing band");
            b.current_wp=p.via;
            v.origin=p.pose-Vector(0,0,18);v.flags|=FL_DUCKING;v.view_ofs.z=12;
            forwardDir=Vector(0,0,1);tick();
            forwardDir=(look-v.origin-v.view_ofs).Normalize();tick();
            if(!(v.button&IN_ATTACK))std::cerr<<"Stair launch failed "<<flight<<" "<<i<<" from "<<start<<std::endl;
            check((v.button&IN_ATTACK) && r.shotAt>=0 && (r.desired-r.base).Length()<.1f,
                  "crouched shot aimed at stair drop");
            ++launched;
        }
    }
    std::cout<<"Turbines stairs, 34 drop locations, two approaches each, "<<launched<<" first-shot commands."<<std::endl;
    places[0]={};traps[0]={};shootFlag=nullptr;
}
