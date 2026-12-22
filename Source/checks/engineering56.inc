// Modified for FoXBot FG5.7 Universal on 2026-12-19. See the accompanying change notes.
// SPDX-License-Identifier: GPL-2.0-or-later
// FG5.6. Walk the actual B3 tool rooms with controlled frames and replies.
{
    const auto saved=recentBuilds[0];
    auto names=world.pStringBase;
    world.pStringBase="floodgate_b3\0models/sentry1.mdl\0building_dispenser\0models/sentry3.mdl";
    setup(TFC_CLASS_ENGINEER,stage==2?628:room,1);
    windows[0]={};serviceTrips[0]={};b.currentJob=0;b.jobType[0]=JOB_BUILD_SENTRY;
    b.m_rgAmmo[3]=200;weapon_defs[TF_WEAPON_SPANNER].iAmmo1=3;
    auto& task=b.job[0];task.waypoint=room;
    v.flags=FL_ONGROUND;v.v_angle.y=0;forwardDir=Vector(1,0,0);
    auto moveFrame=[&](){
        const Vector delta=Vector(b.f_move_speed,-b.f_side_speed,0)*.04f;
        auto p=v.origin+delta;
        check(walkway(&b,v.origin,p),"each room stride has clearance and a floor");
        v.origin=p;forwardDir=(look-v.origin-v.view_ofs).Normalize();
        v.button=0;b.f_think_time+=.04f;
    };
    auto ray=wp(WaypointFindNearestAiming(wp(room)))-wp(room);ray.z=0;
    Vector at=stage?station(room,0,ray.Normalize()):bayStand(-1,0);
    if(stage==2){
        edict_t lift{};
        lift.v.solid=SOLID_BSP;
        lift.v.absmin=Vector(2250,-1822,-1900);
        lift.v.absmax=Vector(2614,-1806,-1452);
        closedBrush=&lift;
        // Use a real obstructing gate for the entire window approach.
        const Vector muzzle=at+spillwayAim()*64.f+Vector(0,0,8);
        check(!clear(muzzle,Vector(2432,-1664,-1712)) &&
               clear(muzzle,Vector(2432,-1862,-1712)),
               "closed gate screens the old target but leaves its approach visible");
        // Exercise the full stop with momentum, a turn, and delayed
        // acknowledgement. The ordinary walk below assumes instant turns.
        const auto initial=b;
        const auto fields=v;
        const auto oldBuild=builds[0];
        const auto oldReceipt=receipts[0];
        const auto oldLook=look;
        const Vector dir=spillwayAim();
        // Accept a lateral offset but correct the angle before sending.
        const Vector across(-dir.y,dir.x,0);
        v.origin=at+across*4.9f;
        forwardDir=(dir+across*.087f).Normalize();
        for(int i=0;i<2;++i){
            check(buildWindow(&b,task)==JOB_UNDERWAY && !task.phase && !windows[0].attempt &&
                  !b.f_move_speed && !b.f_side_speed,"turn in place on a clear strip of floor");
            b.f_think_time+=.2f;
        }
        for(const char* reason:{"#Build_stop","#Build_air"}){
            b=initial;v=fields;windows[0]={};builds[0]={};command.clear();
            v.origin=at+across*14.f;
            forwardDir=dir;
            buildWindow(&b,task);
            b.f_think_time+=.08f;
            check(buildWindow(&b,task)==JOB_UNDERWAY && command=="build" && cmdArg=="2" &&
                  task.phase==1 && !windows[0].attempt,"valid off-center first command");
            const Vector base=windows[0].expected;
            command.clear();constructionReply(reason);
            v.velocity=dir*28.f;
            b.f_think_time+=.2f;
            check(buildWindow(&b,task)==JOB_UNDERWAY && command.empty() && !b.f_move_speed &&
                  !b.f_side_speed && task.phase==1,"brake without leaving the cleared station");
            v.velocity=Vector(0,0,0);b.f_think_time+=.04f;
            check(buildWindow(&b,task)==JOB_UNDERWAY && command=="build" && cmdArg=="2" &&
                  windows[0].repeated && !windows[0].attempt && (windows[0].expected-base).Length()<.1f,
                  "retry once on the same clear footprint after a movement refusal");
            command.clear();constructionReply("#Engineer_building");b.f_think_time+=.1f;
            check(buildWindow(&b,task)==JOB_UNDERWAY && command.empty() && task.phase==2,
                  "movement refusal cannot override the accepted retry");
        }
        float slowest=0;
        for(float dt:{.04f,.1f})for(float side:{-1.f,1.f}){
            b=initial;v=fields;windows[0]={};builds[0]={};command.clear();
            v.origin=at+Vector(28,60,0)*side;
            v.velocity=Vector(48,178,0)*(-side);
            v.v_angle.y=side*18;
            auto face=[&](){
                const float yaw=v.v_angle.y*.01745329252f;
                forwardDir=Vector(std::cos(yaw),std::sin(yaw),0);
            };
            face();
            for(int i=0;i*dt<2.f && !task.phase;i++){
                check(buildWindow(&b,task)==JOB_UNDERWAY && !windows[0].attempt,
                      "settle at the first Spillway mark");
                if(task.phase)break;
                const auto target=look-v.origin-v.view_ofs;
                const float turn=std::atan2(target.y,target.x)*57.29578f-v.v_angle.y;
                const float before=v.v_angle.y;
                v.v_angle.y+=std::clamp(turn,-240.f*dt,240.f*dt);
                reproject(&b,before);
                face();
                Vector wish=forwardDir*b.f_move_speed+Vector(forwardDir.y,-forwardDir.x,0)*b.f_side_speed;
                Vector change=wish-v.velocity;
                v.velocity=v.velocity+change.Normalize()*std::min(1600.f*dt,change.Length2D());
                check(walkway(&b,v.origin,v.origin+v.velocity*dt),"stop before hitting the window");
                v.origin=v.origin+v.velocity*dt;
                b.f_think_time+=dt;
            }
            check(task.phase==1 && command=="build" && cmdArg=="2" && v.velocity.Length2D()<=6 &&
                  std::fabs(windows[0].expected.x-2624.f)<19 &&
                  std::fabs(windows[0].expected.y+3070.f)<6 && DotProduct(forwardDir,dir)>.999f,
                  "first request from steady feet with the gun facing the landing");
            slowest=std::max(slowest,b.f_think_time-initial.f_think_time);
            command.clear();
            b.f_think_time+=.48f;
            check(buildWindow(&b,task)==JOB_UNDERWAY && command.empty() && task.phase==1,
                  "wait for server confirmation at the same station");
            constructionReply("#Engineer_building");
            b.f_think_time+=.22f;
            check(buildWindow(&b,task)==JOB_UNDERWAY && command.empty() && task.phase==2,
                  "honor delayed acknowledgement before the base appears");
        }
        std::cout<<"Spillway first request from four moving starts within "<<slowest<<" s.\n";
        b=initial;v=fields;windows[0]={};builds[0]=oldBuild;receipts[0]=oldReceipt;
        look=oldLook;forwardDir=Vector(1,0,0);command.clear();
        int frames=0;
        const int nav=navCalls;
        while(!task.phase && ++frames<145){
            check(buildWindow(&b,task)==JOB_UNDERWAY && navCalls==nav,"take doorway before turning to window");
            if(!task.phase)moveFrame();
        }
        check(task.phase==1 && command=="build" && cmdArg=="2" && std::fabs(v.origin.x-at.x)<=16.f &&
              std::fabs(v.origin.y-at.y)<=5.f,
              "real walk to Spillway build stance");
        closedBrush=nullptr;
        command.clear();b.f_think_time+=.62f;
        check(buildWindow(&b,task)==JOB_UNDERWAY && command=="build" && windows[0].repeated,
              "window accepts a single in-place retry");
        command.clear();b.m_rgAmmo[3]=70;b.f_think_time+=.12f;
        check(buildWindow(&b,task)==JOB_UNDERWAY && task.phase==2 && command.empty(),
              "never duplicate a paid sentry");
        std::cout<<"Spillway approach from doorway in "<<frames<<" simulated frames.\n";
    }
    edict_t sg{};
    sg.v.health=sg.v.max_health=100;sg.v.model=13;
    sg.v.origin=stage==2?windows[0].expected:at+(stage?ray.Normalize():Vector(-1,0,0))*64;
    sg.v.absmin=sg.v.origin-Vector(13,13,24);sg.v.absmax=sg.v.origin+Vector(13,13,24);
    if(stage==2){
        gunEnt=&sg;b.f_think_time+=5.2f;
        check(buildWindow(&b,task)==JOB_TERMINATED && b.sentry_edict==gunEnt,"register built gun");gunEnt=nullptr;
    }else{b.has_sentry=true;b.sentry_edict=&sg;b.sentryWaypoint=room;}
    b.jobType[0]=JOB_NONE;b.m_rgAmmo[3]=70;b.current_weapon.iId=TF_WEAPON_SPANNER;
    v.origin=sg.v.origin+rearOfGun(&b,sg.v.origin)*42.f;
    v.button=IN_ATTACK|IN_DUCK;v.flags=FL_ONGROUND|FL_DUCKING;v.origin.z-=18;v.view_ofs.z=12;
    check(upkeep(&b) && b.jobType[0]==JOB_GET_AMMO && task.waypoint==bagID,
          "local metal job at active room");
    check(collectRoomMetal(&b,task) && !(v.button&(IN_DUCK|IN_ATTACK)),"release the wrench and stand up");
    v.flags=FL_ONGROUND;v.origin.z+=18;v.view_ofs.z=28;
    for(int n=0;n<130 && !task.phase;n++){
        check(collectRoomMetal(&b,task),"direct path to room supply");
        moveFrame();
    }
    check(task.phase==1 && (v.origin-wp(bagID)).Length2D()<12 &&
          task.phase_timer>b.f_think_time+5.1f,"wait through a full bag respawn");
    b.f_think_time+=5.05f;b.m_rgAmmo[3]=200;b.jobType[0]=JOB_NONE;
    check(upkeep(&b) && b.jobType[0]==JOB_MAINTAIN_OBJECT,"return with upgrade budget");
    int n=0;
    while(++n<158){
        check(wrench(&b,task)==JOB_UNDERWAY,"keep maintenance on return");
        if(v.button&IN_ATTACK)break;
        moveFrame();
    }
    check((v.origin-sg.v.origin).Length2D()<62 && n<158,"wrench after returning to own gun");
    std::cout<<"Tool room "<<stage+1<<" returned to the sentry after resupply.\n";
    if(stage){
        sg.v.model=sizeof("floodgate_b3\0models/sentry1.mdl\0building_dispenser");
        edict_t unit{};unit.v.classname=sizeof("floodgate_b3\0models/sentry1.mdl");
        unit.v.health=29;unit.v.max_health=150;unit.v.team=2;unit.v.owner=b.pEdict;
        unit.v.origin=wp(bagID);b.dispenser_edict=&unit;unit.v.origin.x+=420;
        b.f_think_time+=2;v.button=0;
        check(guardGun(&b) && !fieldRepair(&b),"no distant service trip during late guard");
        unit.v.origin=v.origin+Vector(0,-39,-13);b.f_think_time+=1;
        forwardDir=(unit.v.origin+Vector(0,0,6)-v.origin-v.view_ofs).Normalize();
        check(fieldRepair(&b) && v.button&IN_ATTACK,"local repair while on guard");
    }
    recentBuilds[0]=saved;world.pStringBase=names;serviceTrips[0]={};command.clear();
}
