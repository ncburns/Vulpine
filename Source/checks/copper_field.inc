// SPDX-License-Identifier: GPL-2.0-or-later
static void testRungsAndCannon(){
    using namespace vulpine::ai;
    int count=0;
    auto& b=bots[0];
    for(int low=0;low<num_waypoints;low++){
        if(!rung(low)||rungStep(low,-1)>=0)continue;
        int high=rungEnd(low,1);
        if(high==low)continue;
        ++count;
        for(int dir:{1,-1}){
            int i=dir>0?low:high,dest=dir>0?high:low;
            reset(0,TFC_CLASS_ENGINEER,i);autoClimbs[0]={};
            auto& v=b.pEdict->v;
            v.flags=FL_ONGROUND;b.f_max_speed=295;
            float r=20;Vector aim;
            check(turnRequest(&b,rungStep(i,dir),r)&&aimRungs(&b,aim),"enter ladder chain");
            v.flags=0;v.movetype=MOVETYPE_FLY;
            v.origin=wp(low);v.origin.z=(wp(high).z+wp(low).z)/2;
            b.f_think_time+=.3f;
            check(turnRequest(&b,i,r)&&aimRungs(&b,aim)&&aim.z*dir>20 &&
                autoClimbs[0].dir==dir,"climb persists across waypoint churn");
            v.v_angle.y=std::atan2(aim.y,aim.x)*57.29578f;
            v.button=IN_JUMP|IN_BACK|IN_DUCK;pressRungs(&b,aim);
            check((v.button&IN_FORWARD)&&!(v.button&(IN_BACK|IN_JUMP|IN_DUCK)),"directed ladder input");
            v.movetype=MOVETYPE_WALK;v.flags=FL_ONGROUND;v.origin=wp(dest);
            check(!aimRungs(&b,aim)&&!autoClimbs[0].dir && b.current_wp==dest &&
                  !requestRungs(&b,rungStep(dest,-dir)),"finish at landing without reversing");
        }
    }
    std::cout<<"  Copper ladder runs "<<count*2<<std::endl;
    check(count>=12,"Copper ladder coverage");
    autoClimbs[0]={};turns[0]={};
    const auto old=weapon_defs[TF_WEAPON_AC];flat=true;
    weapon_defs[TF_WEAPON_AC].iId=TF_WEAPON_AC;weapon_defs[TF_WEAPON_AC].iAmmo1=4;
    for(int tm:{0,1}){
        reset(0,TFC_CLASS_HWGUY,0);
        auto& v=b.pEdict->v;
        b.current_team=tm;v.team=tm+1;v.origin=Vector(0,0,36);v.flags=FL_ONGROUND;
        edict_t enemy{},mate{};mate.v.team=v.team;
        enemy.v.health=100;enemy.v.team=2-tm;enemy.v.playerclass=TFC_CLASS_SCOUT;b.enemy.ptr=&enemy;
        b.current_weapon.iId=TF_WEAPON_AC;b.m_rgAmmo[4]=130;
        state[0]=Move{};
        b.mission=tm?ROLE_DEFENDER:ROLE_ATTACKER;
        b.f_think_time=30;b.enemy.f_lastSeen=30;forwardDir=Vector(1,0,0);
        enemy.v.origin=v.origin+Vector(tm?710:755,0,0);
        check(!b.enemy.seenWithFlag && cannonBodyVisible(&b,&enemy) && advanceCannon(&b) &&
              closeHeavyFire(&b) && (v.button&IN_ATTACK),"moving Heavy engages ordinary player at extended range");
        state[0].mode=RunUp;check(!advanceCannon(&b),"do not steal jump aim");state[0]=Move{};
        for(int i=0;i<160;i++){
            b.f_think_time+=.02f;b.enemy.f_lastSeen=b.f_think_time;
            enemy.v.origin=v.origin+v.view_ofs+Vector(842+25*std::sin(i*.17f),0,0);
            forwardDir=Vector(1,i?.24f:0,0).Normalize();
            v.button=IN_RELOAD|IN_JUMP;b.f_shoot_time=b.f_think_time+.2f;
            check(trackHeavy(&b) && cannonPriority(&b) && closeHeavyFire(&b) &&
                  (v.button&IN_ATTACK) && !(v.button&(IN_RELOAD|IN_JUMP)),"sustained cannon trigger");
        }
        hit=&mate;
        check(!closeHeavyFire(&b) && !(v.button&IN_ATTACK),"release for teammate");
        hit=nullptr;shut=true;
        check(!closeHeavyFire(&b) && !(v.button&IN_ATTACK),"release at wall");
        shut=false;enemy.serialnumber++;
        check(!cannonHeld(&b),"no reuse of old player");
        check(!trackHeavy(&b),"far target cannot inherit sustained fire range");
        enemy.v.origin=v.origin+Vector(360,0,0);forwardDir=Vector(1,0,0);
        enemy.v.team=v.team;
        check(!trackHeavy(&b),"friendly fire protection");
        enemy.v.team=2-tm;v.movetype=MOVETYPE_FLY;
        check(!trackHeavy(&b),"no ladder trigger override");
        b.enemy.ptr=nullptr;v.button=IN_ATTACK;
        check(!closeHeavyFire(&b) && !(v.button&IN_ATTACK),"release trigger after target disappears");
    }
    weapon_defs[TF_WEAPON_AC]=old;flat=false;
}

// Start each device at its routed waypoint. Model a normal server metal
// debit and a subsequent owned entity. No changes to the map or inventories
// are made by the live plugin.
static void fieldDeviceChain(bot_t& b){
    using namespace vulpine::ai;
    auto save=b;auto& v=b.pEdict->v;auto pos=v;
    edict_t units[3]{};
    b.f_think_time+=7;
    for(int k=0;k<(fieldBuilder(&b)?3:2);k++){
        const bool tele=k<2;
        b.m_rgAmmo[3]=200;
        check(queueDevice(&b,true) && b.jobType[0]==(tele?JOB_BUILD_TELEPORT:JOB_BUILD_DISPENSER),"field device offer");
        auto& dev=b.job[0];
        check((tele?assess_JobBuildTeleport(&b,dev):assess_JobBuildDispenser(&b,dev))>680,"accept real device job");
        std::cout<<"Field device "<<k<<" team "<<b.current_team<<" wp "<<dev.waypoint<<std::endl;
        b.current_wp=dev.waypoint;v.origin=wp(b.current_wp);v.velocity=Vector(0,0,0);
        v.button=0;command.clear();builds[0]={};
        for(int i=0;i<120 && !dev.phase;i++){
            check(placeDevice(&b,dev,tele)==JOB_UNDERWAY,"device setup");
            forwardDir=(look-v.origin-v.view_ofs).Normalize();
            v.origin=v.origin+Vector(b.f_move_speed,-b.f_side_speed,0)*.04f;
            b.f_think_time+=.04f;
        }
        check(dev.phase==1 && command=="build" && cmdArg==(tele?(k?"5":"4"):"1") &&
              !VulpineHazard(dev.origin-Vector(0,0,36)), "dry entrance, exit, and depot commands");
        b.m_rgAmmo[3]=tele?75:100;
        check(placeDevice(&b,dev,tele)==JOB_UNDERWAY && dev.phase==2,"device debit");
        auto& part=units[k];part.v.origin=dev.origin-Vector(0,0,25);
        part.v.owner=b.pEdict;part.v.team=b.current_team+1;part.v.health=100;
        if(tele)teleEnt=&part;else dispEnt=&part;
        b.f_think_time+=5.3f;
        check(placeDevice(&b,dev,tele)==JOB_TERMINATED &&
              (tele?(k?b.tpExit:b.tpEntrance):b.dispenser_edict)==&part,"confirmed owned device");
        b.jobType[0]=JOB_NONE;teleEnt=dispEnt=nullptr;
    }
    b=save;v=pos;builds[0]={};command.clear();
}
static void copperShot(bot_t& b){
    using namespace vulpine::ai;
    auto& v=b.pEdict->v;
    auto& w=watch[0];auto& p=w.place;auto at=p.pose;
    int prev=b.current_wp;
    auto old=v;
    if(indexOK(p.via))b.current_wp=p.via;
    v.origin=at;v.velocity=Vector(0,0,0);bool shot=false;
    if(w.flag){
        auto& item=vulpine::profiles::carried[1-b.current_team];
        item.spotted=b.f_think_time-4.2f;
        item.pos.x+=4;
        check(guardOther(&b) && w.flag==item.e && (p.pose-at).Length()<1,
              "minor drop jitter and brief sighting gaps preserve post");
    }
    for(int j=0;j<20 && !shot;j++){
        v.button=0;b.f_think_time+=.04f;
        check(guardOther(&b),"keep firing assignment");
        check(p.picked && (p.pose-at).Length()<1,"steady Copper firing position");
        if(j==0){
            v.flags|=FL_DUCKING;v.origin.z-=18;v.view_ofs.z=12;
            v.origin.x+=3;
        }
        forwardDir=(look-v.origin-v.view_ofs).Normalize();
        shot=v.button&IN_ATTACK;
    }
    check(shot,"crouched Copper pipe command");
    b.current_wp=prev;v=old;
}
// Follow local movement from the last route leg. Do not snap to the
// placement or landing mark, and cap changes in speed per ground step.
static void copperRun(bot_t& b){
    using namespace vulpine::ai;
    auto& v=b.pEdict->v;
    auto delta=Vector(b.f_move_speed,-b.f_side_speed,0)-v.velocity;
    v.velocity=v.velocity+delta.Normalize()*std::min(77.f,delta.Length2D());
    Vector feet,n;
    check(terrain(&b,v.origin+v.velocity*.04f,feet,n) &&
          !VulpineHazard(feet-Vector(0,0,36)),"running approach stays dry");
    v.origin=feet;
}
static void copperBuildApproach(bot_t& b,int spot){
    using namespace vulpine::ai;
    auto& v=b.pEdict->v;auto& j=b.job[0];
    auto saved=b;auto initial=v;auto wr=windows[0];auto local=builds[0];
    auto old=turns[0];auto prev=forwardDir;auto receipt=receipts[0];
    int from=b.current_wp;
    for(int i=0;i<num_waypoints;++i){
        int nx=WaypointRouteFromTo(from,spot,b.current_team);
        if(nx==spot || !indexOK(nx) || nx==from)break;
        from=nx;
    }
    Vector axis=wp(spot)-wp(from),n;axis.z=0;axis=axis.Normalize();
    check(terrain(&b,wp(spot)-axis*100,v.origin,n),"approach gate from actual route");
    b.current_wp=spot;v.v_angle.y=0;v.velocity=axis*245+Vector(axis.y,-axis.x,0)*40;
    float begin=b.f_think_time;command.clear();
    for(int i=0;i<35 && !j.phase;i++){
        b.f_think_time+=.04f;v.button=0;
        check(buildWindow(&b,j)==JOB_UNDERWAY,"moving Copper sentry approach");
        if(j.phase)break;
        forwardDir=(look-v.origin-v.view_ofs).Normalize();
        copperRun(b);
    }
    std::cout<<"  running SG setup "<<b.f_think_time-begin<<" seconds"<<std::endl;
    check(j.phase==1 && command=="build" && cmdArg=="2" && !windows[0].attempt,
          "first sentry command from running start without pacing");
    if(generated.objectives[0].cap==vulpine::profiles::map.goal[vulpine::profiles::map.attacker]){
        auto first=windows[0].expected;
        constructionReply("#Build_noroom");command.clear();
        for(int i=0;i<30 && command!="build";++i){
            b.f_think_time+=.04f;v.button=0;
            check(buildWindow(&b,j)==JOB_UNDERWAY,"preserve active post on rejection");
            if(command=="build")break;
            forwardDir=(look-v.origin-v.view_ofs).Normalize();
            copperRun(b);
        }
        check(command=="build" && cmdArg=="2" && j.phase==1 &&
              (windows[0].expected-first).Length2D()>32,"retry clear of rejected gun footprint");
    }
    b=saved;v=initial;windows[0]=wr;builds[0]=local;turns[0]=old;receipts[0]=receipt;
    forwardDir=prev;command.clear();
}
static void copperPad(bot_t& b,int cap){
    using namespace vulpine::ai;
    auto& v=b.pEdict->v;auto& job=b.job[0];
    int from=b.current_wp,to=-1;
    for(int i=0;i<num_waypoints && from!=job.waypoint;++i){
        int nx=WaypointRouteFromTo(from,job.waypoint,b.current_team);
        if(!indexOK(nx)||nx==from)break;
        if(nx==job.waypoint && VulpineCross(from,nx)==1){to=nx;break;}
        from=nx;
    }
    if(cap!=generated.objectives[2].cap)check(to>=0,"acid crossing on actual cap approach");
    if(to>=0){
        auto saved=b;auto initial=v;auto pad=pads[0];auto old=turns[0];auto prev=forwardDir;
        auto receipt=receipts[0];
        turns[0]={};b.current_wp=from;v.origin=wp(from);v.v_angle.y=0;
        v.velocity=Vector(0,0,0);v.flags=FL_ONGROUND;v.movetype=MOVETYPE_WALK;
        v.button=IN_JUMP;command.clear();
        int jumps=0;float miss=999,begin=b.f_think_time;
        for(int i=0;i<75 && !job.phase;++i){
            b.f_think_time+=.04f;v.oldbuttons=v.button;v.button=0;
            check(placePad(&b,job)==JOB_UNDERWAY,"cap job survives acid crossing");
            if(job.phase)break;
            forwardDir=(look-v.origin-v.view_ofs).Normalize();
            if(!driveTurn(&b))avoidSlime(&b);
            if(v.button&IN_JUMP){
                check((v.flags&FL_ONGROUND) && !(v.oldbuttons&IN_JUMP),"single clean takeoff");
                v.velocity.z=264;v.flags&=~FL_ONGROUND;++jumps;
            }
            if(v.flags&FL_ONGROUND){copperRun(b);continue;}
            Vector wish(b.f_move_speed,-b.f_side_speed,0);
            float add=std::min(30.f,wish.Length2D())-DotProduct(wish.Normalize(),v.velocity);
            if(wish.Length2D()>0)v.velocity=v.velocity+wish.Normalize()*std::clamp(add,0.f,.4f*wish.Length2D());
            v.origin=v.origin+v.velocity*.04f;v.origin.z-=.64f;v.velocity.z-=32;
            if(v.velocity.z<0 && v.origin.z<=wp(to).z){
                Vector feet,n;
                check(terrain(&b,v.origin,feet,n) && dryStep(&b,feet),"lands on dry cap");
                v.origin=feet;v.flags=FL_ONGROUND;v.velocity.z=0;
                miss=(v.origin-wp(to)).Length2D();
            }
        }
        std::cout<<"  acid jump to build "<<b.f_think_time-begin<<" seconds, landing error "<<miss<<std::endl;
        check(jumps==1 && miss<22 && job.phase==1 && command=="build" && cmdArg=="1" &&
              !pads[0].attempt,"one dry jump into first dispenser command");
        b=saved;v=initial;pads[0]=pad;turns[0]=old;receipts[0]=receipt;forwardDir=prev;command.clear();
    }
    // Arrive at the middle, moving the wrong way. Follow the real
    // commands with bounded acceleration and a 25 Hz movement step.
    v.origin=wp(cap);b.current_wp=job.waypoint;
    Vector away=v.origin-pads[0].stand;away.z=0;
    v.velocity=away.Normalize()*109;
    float begin=b.f_think_time;command.clear();
    for(int i=0;i<34 && !job.phase;i++){
        b.f_think_time+=.04f;v.button=0;
        check(placePad(&b,job)==JOB_UNDERWAY,"Copper dispenser approach");
        if(job.phase)break;
        forwardDir=(look-v.origin-v.view_ofs).Normalize();
        auto diff=Vector(b.f_move_speed,-b.f_side_speed,0)-v.velocity;
        v.velocity=v.velocity+diff.Normalize()*std::min(96.f,diff.Length());
        v.origin=v.origin+v.velocity*.04f;
        Vector feet,n;
        check(terrain(&b,v.origin,feet,n),"dry dispenser approach");
        v.origin=feet;
    }
    std::cout<<"  pad setup "<<b.f_think_time-begin<<" seconds, attempt "<<pads[0].attempt+1<<std::endl;
    check(command=="build" && cmdArg=="1" && job.phase==1 && !pads[0].attempt,
          "first stance issued cap dispenser command");
}
static void copperPack(bot_t& b,int cap){
    using namespace vulpine::ai;
    auto& v=b.pEdict->v;b.current_wp=cap;v.origin=wp(cap);
    for(int i=0;i<num_waypoints;i++)if(vulpine::profiles::usable(i,b.current_team) && (v.origin-wp(i)).Length()<4){
        b.current_wp=i;break;
    }
    b.detpack=2;packs[0]={};Move& m=state[0];m.team=b.current_team;m.player=b.pEdict;
    planPack(&b,m);
    auto& q=packs[0];
    // The middle cap drops into a confined sector. Independently
    // measure the farthest reachable node before accepting a refusal.
    float farthest=0;
    for(int i=0;i<num_waypoints;++i)if(WaypointAvailable(i,b.current_team) &&
        WaypointDistanceFromTo(b.current_wp,i,b.current_team)>=0)
        farthest=std::max(farthest,(wp(i)-wp(cap)).Length());
    if(farthest+140<packSetback){
        check(m.mode==Free && !q.armed && command.empty(),"no suicide plant on a one-way cap");
        std::cout<<"  confined cap, farthest reachable exit "<<farthest<<", keep pipes"<<std::endl;
        packs[0]={};m={};return;
    }
    check(m.mode==Plant && !q.canal && q.goal==cap && indexOK(q.cover) &&
          hardShelter(q.point-Vector(0,0,25),wp(q.cover),nullptr) &&
          route(q.node,q.cover,b.current_team),"Copper defender pack with escape");
    v.origin=q.point;b.current_wp=q.node;
    check(packRun(&b,m),"settle at Copper pack post");b.f_think_time+=.16f;
    check(packRun(&b,m) && q.step==HoldPack && command=="detstart" && cmdArg=="50",
          "Copper long defensive fuse");
    packs[0]={};m={};command.clear();
}

static void copperSpy(bot_t& b,Vector turret){
    using namespace vulpine::ai;
    // Use the projected position of an actual opposing SG candidate.
    // No sentry color or builder is provided, only its team.
    auto& v=b.pEdict->v;int start=b.current_wp;
    edict_t gun{},foe{};gun.v.classname=sizeof("copper\0models/sentry3.mdl\0building_dispenser\0models/flag.mdl");
    gun.v.team=2-b.current_team;gun.v.health=180;gun.v.origin=turret;
    gun.v.absmin=turret-Vector(16,16,20);gun.v.absmax=turret+Vector(16,16,20);
    gunEnt=boxGun=&gun;
    foe.v.health=100;foe.v.team=gun.v.team;foe.v.playerclass=TFC_CLASS_SOLDIER;
    v.team=1+b.current_team;b.enemy.ptr=&foe;b.grenades[PrimaryGrenade]=2;
    b.disguise_state=DISGUISE_COMPLETE;costume=1-b.current_team;
    bool ready=false;
    for(int i=0;i<num_waypoints && !ready;i++){
        float d=(wp(i)-turret).Length2D();
        if(d<272 || d>604 || !normal(i) || !route(start,i,b.current_team))continue;
        b.current_wp=i;v.origin=wp(i);foe.v.origin=v.origin+Vector(80,0,0);
        forwardDir=(turret-v.origin-v.view_ofs).Normalize();
        Vector aim;
        if(visibleSentry(&b,aim)!=&gun)continue;
        check(challengeGun(&b,&gun,aim),"Spy favors a visible gun over another player");
        Move m{};m.team=b.current_team;Ambush a{};
        if(!planAmbush(&b,m,a))continue;
        check(a.target==&gun && m.mode==SpyApproach,"Spy selects Copper SG for grenades");
        v.origin=a.post;
        for(int k=0;k<3 && m.mode==SpyApproach;k++){
            spyRun(&b,m,a);forwardDir=(look-v.origin-v.view_ofs).Normalize();
        }
        ready=m.mode==SpyThrow && command=="+gren1";
    }
    check(ready,"disguised Spy primes a frag against a Copper SG");
    b.enemy.ptr=b.lastEnemySentryGun=gunEnt=boxGun=nullptr;
    costume=-1;command.clear();
}
