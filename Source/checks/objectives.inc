// Modified for Vulpine on 2026-12-19.
// Exercise the same decision and command functions used
// on the server. Only the fixture supplies the player, weapon and map state.
static void objectiveTests(){
    using namespace vulpine::ai;
    auto& b=bots[0];auto& m=state[0];
    auto start=[&](int cls,int node,int tm) {
        reset(0,cls,node);
        b.current_team=tm;b.f_max_speed=310;
        auto& v=b.pEdict->v;
        v.flags=FL_ONGROUND;v.armorvalue=195;v.team=tm+1;
        v.weapons=1<<TF_WEAPON_RPG;
        b.current_weapon.iId=TF_WEAPON_RPG;b.current_weapon.iClip=4;
        b.grenades[0]=b.grenades[1]=2;
        m=Move{};m.team=tm;m.stage=stage;m.player=b.pEdict;m.last=b.f_think_time;
        b.enemy.ptr=&other;b.enemy.f_seenDistance=100;
        other=edict_t{};other.v.team=2-tm;other.v.health=100;other.v.solid=SOLID_SLIDEBOX;
        charges[0]=Charge{};traps[0]=Trap{};evasions[0]=Evasion{};builds[0]=Builder{};
        for(int i=1;i<5;i++)bots[i].is_used=false;
        command.clear();gunEnt=pipeEnt=rocketEnt=hit=nullptr;canWalk=true;shut=shutHull=hole=false;
        gpGlobals->maxClients=0;
    };
    redShift=0;
    for(stage=0;stage<3;++stage){
        scriptState();
        for(auto x:exits)if(stage==x.stage){
            start(TFC_CLASS_SOLDIER,x.from,1);
            planJump(&b,m);
            check(m.mode==RunUp && m.rollout && m.land==x.to,"Red door launch lane");
            check(jumpRun(&b,m) && (b.pEdict->v.button&IN_JUMP) &&
              b.pEdict->v.idealpitch>=-68,"shallow angle or raised exit");
            start(TFC_CLASS_SOLDIER,x.from,1);
            b.pEdict->v.armorvalue=95;planJump(&b,m);
            check(m.mode==Free,"skip low armor rollout");
        }
        int from=std::array<int,3>{114,245,514}[stage];
        start(TFC_CLASS_SOLDIER,from,0);
        b.bot_has_flag=true;
        b.pEdict->v.origin.x+=5;
        check(drive(&b)&&m.direct&&m.land==stage+3&&(b.pEdict->v.button&IN_JUMP),"jump straight to cap under fire");
        start(TFC_CLASS_SOLDIER,from,0);
        b.bot_has_flag=true;b.current_weapon.iClip=0;b.grenades[PrimaryGrenade]=0;
        check(drive(&b)&&m.mode==Free&&b.goto_wp==stage+3,"empty launcher keeps running");
        start(TFC_CLASS_MEDIC,from,0);b.bot_has_flag=true;
        b.f_pause_time=99;
        check(drive(&b)&&b.goto_wp==stage+3&&b.f_pause_time==0&&m.boost==HandConc&&m.land==stage+3,"nearby enemy cannot distract runner");
        start(TFC_CLASS_SCOUT,from,0);b.bot_has_flag=true;
        b.jobType[0]=JOB_AVOID_AREA_DAMAGE;
        check(!drive(&b),"normal hazard avoidance still runs");
        if(stage<2) {
            start(TFC_CLASS_MEDIC,stage?238:0,0);
            b.enemy.ptr=nullptr;b.grenades[SecondaryGrenade]=0;
            getConc(&b,m);
            check(m.mode==Resupply&&m.from==(stage?14:6),"scout or Medic considers an actual grenade bag");
            b.pEdict->v.origin=wp(m.from);
            check(resupply(&b,m),"allow pickup");
            b.f_think_time+=.5f;
            check(!resupply(&b,m)&&m.mode==Free&&b.grenades[SecondaryGrenade]==0,"missing pack timeout without granting ammo");
        }
        int room=std::array<int,3>{190,371,638}[stage];
        start(TFC_CLASS_ENGINEER,room,1);
        auto& v=b.pEdict->v;
        Vector stand=wp(room);
        Vector face=(wp(WaypointFindNearestAiming(stand))-stand).Normalize();
        if(room==638){face=spillwayAim();stand=station(room,0,face);}
        v.origin=stand+face*21;
        check(settle(&b,room)==Align&&std::hypot(b.f_move_speed,b.f_side_speed)<85 &&
            std::hypot(b.f_move_speed,b.f_side_speed)>1,"brake near stand");
        v.origin=stand;v.velocity=face*60;forwardDir=face;
        check(settle(&b,room)==Align&& !b.f_move_speed && !b.f_side_speed,"no build while sliding");
        v.velocity=Vector(0,0,0);forwardDir=face*(-1);
        check(settle(&b,room)==Align,"hold to turn");
        forwardDir=face;
        check(settle(&b,room)==Align,"start settling");
        b.f_think_time+=.18f;
        check(settle(&b,room)==Ready,"stationary aligned tool room build");
        for(int i=0;i<10;i++) {
            b.f_think_time+=.48f;
            if(i<9)settle(&b,room);
        }
        check(settle(&b,room)==Stalled,"bounded setup time");
        failedSite(&b,room);check(sentry(&b).id!=room,"alternate after failed build");
        int post=std::array<int,3>{198,439,734}[stage];
        start(TFC_CLASS_DEMOMAN,post,1);
        b.enemy.ptr=nullptr;
        v.flags=FL_ONGROUND;
        b.current_weapon.iId=TF_WEAPON_PL;b.current_weapon.iClip=5;
        job_struct job{};job.waypoint=post;
        places[0]=Placement{};
        check(holdCap(&b,job)==JOB_UNDERWAY && !(v.button&IN_ATTACK) && (b.goto_wp==pipeApproach(stage+3) || (firingWalk(&b,standing(v),places[0].pose) && std::hypot(b.f_move_speed,b.f_side_speed)>0)),"leave side post for dry approach");
        b.current_wp=approachPad(stage+3);
        v.origin=capPose(stage+3,0)-Vector(0,0,81);
        holdCap(&b,job);
        check(!(v.button&IN_ATTACK),"no shots from below the lip");
        v.origin=capPose(stage+3,0);
        check(holdCap(&b,job)==JOB_UNDERWAY && (v.button&IN_DUCK) && !(v.button&IN_ATTACK),"crouch on dry pad before piping");
        v.flags|=FL_DUCKING;v.origin.z-=18;v.view_ofs.z=12;
        b.f_think_time+=.2f;
        holdCap(&b,job);
        forwardDir=(look-v.origin-v.view_ofs).Normalize();
        holdCap(&b,job);
        check((v.button&IN_DUCK)&&(v.button&IN_ATTACK),"settled crouched shot on each cap");
        check(forwardDir.z<-.935f && forwardDir.z>-.99999f && (v.origin-wp(stage+3)).Length2D()>=minimumSetback,"angled shot from dry setback");
        v.origin=wp(post)-Vector(0,0,18);b.current_wp=post;
        // Simulate a new drop coinciding with the pad, then a Blue player
        // crossing the circle without touching it, with another combat target.
        const Vector base=wp(stage+3)-Vector(0,0,24);
        flag=edict_t{};flag.v.origin=base;flag.v.impulse=300+stage;
        v.origin=base+Vector(215,0,0);
        v.button=0;
        check(!lay(&b,base,v.origin,8,&flag) && !(v.button&IN_ATTACK),"veto formerly accepted near-flag range");
        v.origin=capPose(stage+3,0,firstFlagRange)-Vector(0,0,18);
        check(lay(&b,base,v.origin,8,&flag),"refresh on a dropped flag");
        edict_t mine{};pipeEnt=&mine;mine.v.origin=base+Vector(48,0,0);mine.v.owner=b.pEdict;
        b.enemy.ptr=&people[1];
        gpGlobals->maxClients=1;
        auto visitor=[&](Vector rel){
            command.clear();b.f_think_time+=.1f;other.v.origin=base+rel;
            check(trapCheck(&b),"monitor drop");
            return command=="detpipe";
        };
        check(!visitor(Vector(73,0,15)),"do not fire outside ring");
        check(!visitor(Vector(30,0,-110)),"different level");
        shut=true;check(!visitor(Vector(65,0,12)),"blocked trigger");shut=false;
        other.v.team=2;check(!visitor(Vector(65,0,10)),"no friendly trigger");other.v.team=1;
        mine.v.owner=&other;check(!visitor(Vector(65,0,10)),"not our pipe");mine.v.owner=b.pEdict;
        check(visitor(Vector(71,0,12)),"pre-touch entry triggers owner's detpipe");
        check(!visitor(Vector(62,0,12)),"no det command spam");
        flag.v.owner=&other;b.f_think_time+=.6f;
        check(!trapCheck(&b),"old flag position expires");
        gpGlobals->maxClients=0;pipeEnt=nullptr;
        std::cout<<"Stage "<<stage+1<<" carrier, rollout, settled SG, crouch and pre-touch checks passed.\n";
    }
}
static void sniperTests(){
    using namespace vulpine::ai;
    auto& b=bots[0];
    stage=0;redShift=0;scriptState();
    const char names[]=VULPINE_DAM_MAP "\0building_sentrygun";
    world.pStringBase=names;
    for(int tm:{0,1}){
        reset(0,TFC_CLASS_SNIPER,899);
        auto& v=b.pEdict->v;
        v.team=tm+1;v.flags=FL_ONGROUND;
        b.current_team=tm;b.current_weapon.iId=TF_WEAPON_SNIPERRIFLE;
        weapon_defs[TF_WEAPON_SNIPERRIFLE].iAmmo1=0;
        b.m_rgAmmo[0]=30;b.f_max_speed=300;
        edict_t gun{},rocket{};
        gunEnt=&gun;hit=nullptr;
        gun.v.classname=damEntityOffset;gun.v.health=150;
        gun.v.colormap=tm?0x04FA:0xA096;
        Vector eye=v.origin+v.view_ofs;
        forwardDir=(wp(74)+Vector(0,0,19)-eye).Normalize();
        gun.v.origin=wp(74)+Vector(0,0,19);
        gun.v.absmin=gun.v.origin-Vector(13,13,17);
        gun.v.absmax=gun.v.origin+Vector(13,13,17);
        b.enemy.ptr=&other;
        check(!sniperTarget(&b),"skip allied gun");
        gun.v.colormap=tm?0xA096:0x04FA;
        shut=true;check(!sniperTarget(&b),"hidden gun");shut=false;
        check(sniperTarget(&b)==gunEnt,"enemy gun overrides player target");
        b.enemy.ptr=nullptr;
        check(sniperTarget(&b)==gunEnt,"no owner in sight needed");
        forwardDir=forwardDir*(-1);
        check(!sniperTarget(&b),"rear gun not spotted");
        forwardDir=forwardDir*(-1);
        b.enemy.ptr=&gun;
        hit=&gun;
        charges[0]=Charge{};v.button=0;
        for(int i=0;i<50;i++){
            b.f_think_time=10+i*.1f;
            v.button=0;
            rifleInput(&b,false);
            check((v.button&IN_ATTACK)!=0,"no early shot despite short stock timer");
        }
        b.f_think_time=15;rifleInput(&b,true);
        check(v.button&IN_ATTACK,"do not release while dodging");
        b.f_think_time+=.1f;hit=&other;rifleInput(&b,false);
        check(v.button&IN_ATTACK,"player crosses aim, hold");
        hit=&gun;b.f_think_time+=.1f;rifleInput(&b,false);
        check(!(v.button&IN_ATTACK)&&b.f_shoot_time>b.f_think_time,"release on clear gun at full time");
        v.button=IN_ATTACK;b.f_think_time+=.1f;rifleInput(&b,false);
        check(!(v.button&IN_ATTACK),"rearm interval");
        hit=nullptr;gunEnt=nullptr;rocketEnt=&rocket;
        b.enemy.ptr=nullptr;
        rocket.v.owner=&other;other.v.team=2-tm;
        Vector d=Vector(forwardDir.x,forwardDir.y,0).Normalize();
        rocket.v.origin=v.origin+d*800;
        rocket.v.velocity=d*900;
        evasions[0]=Evasion{};
        auto tryEvade=[&](){
            evasions[0]=Evasion{};b.f_think_time+=.15f;
            check(!dodge(&b),"reaction time");
            b.f_think_time+=.11f;return dodge(&b);
        };
        check(!tryEvade(),"ignore receding rocket");
        rocket.v.velocity=d*(-900);
        shut=true;check(!tryEvade(),"reject unseen rocket");shut=false;
        other.v.team=v.team;
        check(!tryEvade(),"ignore friendly projectile");other.v.team=2-tm;
        hole=true;check(!tryEvade(),"perch edge veto");hole=false;
        shutHull=true;check(!tryEvade(),"no step into solid");shutHull=false;
        check(tryEvade() && std::hypot(b.f_side_speed,b.f_move_speed)>80,"sidestep a visible inbound rocket");
        check(std::fabs(DotProduct(d,evasions[0].goal-v.origin))<1,"move across projectile path");
        gunEnt=rocketEnt=hit=nullptr;b.enemy.ptr=nullptr;
        std::cout<<(tm?"Red":"Blue")<<" sniper targeting, continuous charge, obstruction, rearm and rocket checks passed.\n";
    }
    world.pStringBase=VULPINE_DAM_MAP;
}
static void timingTests(){
    using namespace vulpine::ai;
    auto& b=bots[0];auto& m=state[0];auto& q=packs[0];
    auto resetAt=[&](int cls,int id,int team){
        reset(0,cls,id);b.current_team=team;
        b.pEdict->v.flags=FL_ONGROUND;
        b.pEdict->v.team=team+1;
        b.f_max_speed=280;
        b.detpack=2;
        b.f_think_time=50;
        m=Move{};m.player=b.pEdict;m.team=team;m.stage=stage;m.last=50;
        q=Pack{};traps[0]=Trap{};reviews[0]=Review{};
        for(int i=1;i<=4;++i)bots[i].is_used=false;
        canWalk=true;command.clear();hit=gunEnt=pipeEnt=rocketEnt=grateEnt=packEnt=nullptr;
        shut=shutHull=hole=false;
    };
    stage=0;redShift=0;scriptState();
    auto& v=people[0].v;
    for(int tm=0;tm<2;tm++)for(int cls=1;cls<=9;cls++){
        resetAt(cls,102,tm);
        hops[0]=Hop{};
        v.velocity=Vector(0,280,0);v.ideal_yaw=v.v_angle.y=90;
        b.f_move_speed=280;b.goto_wp=-1;
        hole=true;
        check(!hop(&b,true,800,10),"edge veto");
        hole=false;shutHull=true;b.f_think_time+=.08f;
        check(!hop(&b,true,800,10),"low ceiling veto");
        shutHull=false;b.f_think_time+=.08f;
        check(hop(&b,true,800,10)&&(v.button&IN_JUMP),"all classes take off in open lane");
        v.flags=0;v.button=0;v.oldbuttons=IN_JUMP;
        b.f_think_time+=.04f;
        check(hop(&b,true,800,10)&&!(v.button&IN_JUMP)&&std::fabs(b.f_side_speed)>1 && std::fabs(b.f_side_speed)<45 && !b.f_move_speed,
              "release jump and ease into the first strafe");
        v.button=0;v.velocity.z=166;b.f_think_time+=.09f;
        check(hop(&b,true,800,10) && !(v.button&(IN_DUCK|IN_JUMP)),"first hop upright");
        v.button=0;v.flags=0;v.velocity.z=-85;b.f_think_time+=.25f;
        check(hop(&b,true,800,10) && !(v.button&(IN_JUMP|IN_DUCK)),"no crouch on descent");
        v.velocity.z=0;v.flags=FL_ONGROUND;v.oldbuttons=0;b.f_think_time+=.18f;b.f_move_speed=280;
        v.velocity.x=18;
        check(hop(&b,true,800,10)&&(v.button&IN_JUMP),"new grounded input without random cooldown");
        check(std::fabs(hops[0].lane.x-v.origin.x)<1,"recenter a chained hop between route targets");
    }
    // Decode RunPlayerMove in world space, including the rear-facing
    // launch and subsequent view rotation. Passing a waypoint is allowed.
    for(int tm:{0,1})for(float yaw:{0.f,83.f,-179.f}){
        resetAt(TFC_CLASS_SOLDIER,102,tm);
        m.mode=Air;m.shot=true;m.boost=Rocket;m.land=102;m.limit=55;m.jump=49.75f;
        m.start=wp(102)-Vector(360,0,0);m.rollout=tm==1;
        v.flags=0;v.velocity=Vector(465,0,-80);
        for(float x:{240.f,35.f,0.f,-60.f}){
            v.v_angle.y=yaw;v.origin=wp(102)-Vector(x,80,-60);
            v.button=IN_BACK;
            check(jumpRun(&b,m) && !(v.button&IN_BACK),"keep the launch active through the marker");
            v.v_angle.y=37;reproject(&b,yaw);
            const float angle=v.v_angle.y*.01745329252f;
            float push=std::cos(angle)*b.f_move_speed+std::sin(angle)*b.f_side_speed;
            check(push>0 && look.x>v.origin.x && v.velocity.x==465,
                  "both teams keep rocket momentum while turning or passing the marker");
        }
    }
    // Include a carrier rising diagonally on a real cap approach.
    // Correct crosswind without a reverse impulse. Brake only to land.
    for(int tm:{0,1})for(float yaw:{0.f,83.f,-179.f}){
        resetAt(TFC_CLASS_SOLDIER,102,tm);b.bot_has_flag=true;
        m.carrying=m.shot=true;m.mode=Air;m.boost=Rocket;m.land=m.goal=3;
        m.limit=55;m.jump=49.75f;m.start=wp(3)-Vector(480,0,0);
        v.flags=0;v.velocity=Vector(460,140,200);
        v.v_angle.y=yaw;v.origin=wp(3)-Vector(300,0,-55);
        check(jumpRun(&b,m),"rocket carrier in flight");
        v.v_angle.y=0;reproject(&b,yaw);
        check(460*b.f_move_speed-140*b.f_side_speed>0 && b.f_side_speed>0,
              "correct sideways drift without robbing a rising carrier of speed");
        v.origin=wp(3)-Vector(40,0,-75);v.velocity=Vector(390,0,-65);
        check(jumpRun(&b,m) && b.f_move_speed<0,"carrier still corrects a true cap overshoot");
    }
    // Feed measured speeds through complete chains. The third hop loses
    // speed. Repeated losses must not turn into a crouch on every takeoff.
    for(int tm=0;tm<2;++tm)for(int cls=1;cls<=9;++cls)for(int mode:{0,1,2}){
        resetAt(cls,102,tm);hops[0]=Hop{};
        b.f_max_speed=400;b.goto_wp=-1;v.ideal_yaw=v.v_angle.y=90;
        const float pace=hopPace(&b);
        const float full=pace*(mode==0?.82f:1.05f);
        int tucks=0;
        for(int lap=0;lap<7;++lap){
            int held=0;
            for(int tick=0;tick<20;++tick){
                b.f_think_time=50.f+(lap*20+tick)*.0335f;
                v.oldbuttons=v.button;v.button=0;
                v.flags=!tick?FL_ONGROUND:((v.oldbuttons&IN_DUCK)?FL_DUCKING:0);
                const bool loss=lap>=2 && (tick<4 || (mode==1 && lap==2));
                v.velocity=Vector(0,full-(loss?pace*.03f:0.f),tick?268.f*(1.f-tick*.1f):0.f);
                b.f_move_speed=pace;
                check(hop(&b,true,800,10) && bool(v.button&IN_JUMP)==!tick,"linked flight and release");
                if(v.button&IN_DUCK){
                    check(tick>=2 && tick<6 && v.velocity.z>65 && loss && mode!=0,
                          "tuck only briefly on an early, fast slowdown");
                    ++held;
                }
            }
            check(held<=3 && bool(held)==(mode && (lap==2 || (lap==6 && mode==2))),
                  "space out tucks and defer the next one after failed recovery");
            tucks+=held>0;
        }
        check(tucks==mode,"steady, stalled, and recovered chains");
    }
    std::cout<<"Both teams, nine classes. Smooth launches, conditional tucks, recovery, and landing checks passed.\n";
    // Replay commands against a simple flat-lane air acceleration model.
    // The server supplies final ground contact, friction, and speed limits.
    for(bool target:{false,true}) for(int hz:{20,40,60,100}) for(float run:{230.f,250.f,300.f,400.f}){
        resetAt(run==400?TFC_CLASS_SCOUT:run==300?TFC_CLASS_ENGINEER:run==230?TFC_CLASS_HWGUY:TFC_CLASS_SOLDIER,102,0);hops[0]=Hop{};
        b.f_max_speed=run;b.goto_wp=-1;v.ideal_yaw=v.v_angle.y=90;
        v.velocity=Vector(0,run,0);
        const auto start=v.origin;
        const int frames=int(std::round(.671f*hz));
        float travel=0,peak=0,peakStep=0;
        // Reuse the lane length while carrying velocity and lateral offset across hops.
        for(int lap=0;lap<3;++lap){
            if(target)v.origin.y=start.y-.671f*v.velocity.y;
            v.flags=FL_ONGROUND;v.oldbuttons=v.button;v.button=0;v.velocity.z=0;
            b.f_move_speed=run;
            v.button|=IN_FORWARD;
            check(hop(&b,true,800,10) && (v.button&IN_JUMP) && !b.f_move_speed &&
                  !(v.button&(IN_FORWARD|IN_BACK)),"no forward input at takeoff");
            float lastSide=0;
            for(int tick=1;tick<frames;++tick){
                b.f_think_time+=1.f/hz;
                v.oldbuttons=v.button;v.button=0;v.flags=(v.oldbuttons&IN_DUCK)?FL_DUCKING:0;
                v.velocity.z=268.f-800.f*tick/hz;
                const float prevYaw=v.v_angle.y;
                v.button|=IN_FORWARD;
                check(hop(&b,true,800,10) && !(v.button&IN_DUCK),"gain speed without tucking");
                const float yawStep=std::remainder(v.v_angle.y-prevYaw,360.f);
                check(!b.f_move_speed && !(v.button&(IN_FORWARD|IN_BACK)) &&
                      (v.button&(IN_MOVELEFT|IN_MOVERIGHT))==(b.f_side_speed>0?IN_MOVERIGHT:b.f_side_speed<0?IN_MOVELEFT:0) &&
                      yawStep*b.f_side_speed<=0 && std::fabs(yawStep)<78.f/hz+.01f,
                      "side keys agree with mouse direction with no forward input");
                peakStep=std::max(peakStep,std::fabs(b.f_side_speed-lastSide));
                lastSide=b.f_side_speed;
                const float length=std::fabs(b.f_side_speed);
                const float yaw=v.v_angle.y*.01745329252f;
                const Vector wish=Vector(std::sin(yaw),-std::cos(yaw),0)*(b.f_side_speed<0?-1.f:1.f);
                const float remain=std::min(30.f,length)-DotProduct(wish,v.velocity);
                v.velocity=v.velocity+wish*std::clamp(remain,0.f,10.f*std::min(run,length)/hz);
                v.origin.x+=v.velocity.x/hz;
                peak=std::max(peak,std::fabs(v.origin.x-start.x));
                v.origin.y+=v.velocity.y/hz;
                travel+=v.velocity.y/hz;
            }
            peakStep=std::max(peakStep,std::fabs(lastSide));
            v.origin.y=start.y;
            b.f_think_time+=1.f/hz;
        }
        check(peakStep<6.f*run/hz,"limit changes in side input from launch through landing");
        check(travel>3.f*(frames-1)*run/hz && peak<9.f,
              "gain forward distance and stay in the lane across three hops");
    }
    std::cout<<"Three-hop flat-lane simulations passed with and without a waypoint ahead.\n";
    // Twelve uninterrupted landings at multiple server rates. Include
    // a yaw wrap, actual side-axis acceleration, and no new forward run-up.
    {
        const Vector saved=wp(102);const bool oldFlat=flat;flat=true;
        for(int hz:{20,40,60,100})for(int yaw:{90,179})for(float run:{230.f,240.f,300.f,400.f}){
            resetAt(run==400?TFC_CLASS_SCOUT:run==300?TFC_CLASS_ENGINEER:run==230?TFC_CLASS_HWGUY:TFC_CLASS_SOLDIER,102,0);
            hops[0]=Hop{};
            const float dt=1.f/hz;const int frames=int(std::round(.671f*hz));
            Vector lane(std::cos(yaw*.01745329252f),std::sin(yaw*.01745329252f),0);
            Vector cross(-lane.y,lane.x,0);v.origin=Vector(0,0,36.1f);
            waypoints[102].origin=v.origin+lane*8192;
            b.f_max_speed=v.maxspeed=run;b.goto_wp=102;v.ideal_yaw=v.v_angle.y=yaw;
            v.velocity=lane*run;v.button=0;
            int key=0,mirrors=0,kept=0;float drift=0,held=0;
            for(int lap=0;lap<12;lap++){
                for(int tick=0;tick<frames;tick++){
                    v.flags=tick?0:FL_ONGROUND;
                    v.oldbuttons=v.button;v.button=IN_FORWARD;b.f_move_speed=lap?0:run;
                    v.velocity.z=tick?268.33f-800.f*tick/hz:0;
                    v.origin.z=36.1f+268.33f*tick/hz-400.f*tick*tick/hz/hz;
                    const float previous=v.v_angle.y;
                    check(hop(&b,true,800,10) && bool(v.button&IN_JUMP)==!tick &&
                          !b.f_move_speed && !(v.button&(IN_FORWARD|IN_BACK|IN_DUCK)),
                          "continuous grounded jump pulses without forward or backward commands");
                    const float step=std::remainder(v.v_angle.y-previous,360.f);
                    int side=b.f_side_speed<0?1:-1;
                    if(!tick && key==side)++kept;
                    if(key && key!=side){
                        if(mirrors)check(held>=.19f,"hold a smooth turn through the sweep");
                        ++mirrors;held=0;
                    }
                    key=side;held+=dt;
                    check(b.f_side_speed && ((lap || tick)?key*step>0:step==0) &&
                          std::fabs(step)<111.f/hz && (v.button&(IN_MOVELEFT|IN_MOVERIGHT))==
                          (key>0?IN_MOVELEFT:IN_MOVERIGHT),"match the strafe to the mouse through every turn");
                    check(v.velocity.Length2D()<1.7f*run,"stay under the jump penalty threshold");
                    const float az=v.v_angle.y*.01745329252f,axis=std::fabs(b.f_side_speed);
                    const Vector wish=Vector(-std::sin(az),std::cos(az),0)*float(key);
                    v.velocity=v.velocity+wish*std::clamp(std::min(30.f,axis)-DotProduct(wish,v.velocity),0.f,10.f*axis*dt);
                    v.origin=v.origin+v.velocity*dt;b.f_think_time+=dt;
                    drift=std::max(drift,std::fabs(DotProduct(v.origin,cross)));
                }
            }
            const float gain=DotProduct(v.origin,lane)-12*frames*run*dt;
            std::cout<<"Guide "<<hz<<" Hz, yaw "<<yaw<<", linked turns "<<kept<<", changes "<<mirrors
                     <<", peak offset "<<drift<<", forward gain "<<gain<<std::endl;
            check(kept>=4 && mirrors>=3 && drift<35 && gain>.085f*12*frames*run*dt,
                  "controlled weave advances at least 8.5 percent faster than walking");
            v.origin.z=36.1f;
            v.oldbuttons=0;v.flags=FL_ONGROUND;v.velocity=lane*(1.72f*run);
            v.button=IN_FORWARD;b.f_move_speed=run;
            check(hop(&b,true,800,10) && !b.f_move_speed && !b.f_side_speed &&
                  !(v.button&(IN_FORWARD|IN_JUMP)),"coast past an overspeed landing");
            b.f_think_time+=dt;v.oldbuttons=IN_JUMP;v.velocity=lane*(1.65f*run);
            check(hop(&b,true,800,10) && !(v.button&IN_JUMP),"release a held jump at ground contact");
            b.f_think_time+=dt;v.oldbuttons=0;
            check(hop(&b,true,800,10) && (v.button&IN_JUMP) && !b.f_move_speed,"first eligible launch after coasting");
        }
        resetAt(TFC_CLASS_SOLDIER,102,0);
        b.current_wp=102;b.goto_wp=104;b.branch_waypoint=-1;
        const auto old=waypoints[103];const int bits=waypoints[102].flags;
        waypoints[102].flags=waypoints[103].flags=0;
        waypoints[102].origin=Vector(0,0,36.1f);waypoints[103].origin=Vector(68,0,36.1f);
        v.velocity=Vector(355,0,-15);v.flags=0;v.origin=Vector(18,22,81.1f);
        check(throughMarker(&b,103),"carry past a short marker above its touch sphere");
        waypoints[103].origin.y=68;
        check(!throughMarker(&b,103),"do not cut a corner");
        waypoints[103].origin.y=0;
        for(int action:{W_FL_JUMP,W_FL_LADDER,W_FL_WALK,W_FL_CROUCH,W_FL_PATHCHECK,W_FL_LIFT,W_FL_TFC_FLAG_GOAL}){
            waypoints[102].flags=action;
            check(!throughMarker(&b,103),"do not skip an action or goal");
        }
        waypoints[102].flags=bits;waypoints[103]=old;
        waypoints[102].origin=saved;flat=oldFlat;
    }

    hops[0]=Hop{};
    const char names[]=VULPINE_DAM_MAP "\0drain_grate";
    world.pStringBase=names;
    resetAt(TFC_CLASS_DEMOMAN,101,0);
    edict_t grate{};grate.v.targetname=damEntityOffset;grate.v.solid=SOLID_BSP;grate.v.health=1;
    planPack(&b,m);check(m.mode==Free,"already open, skip");
    grateEnt=&grate;
    b.f_think_time+=.6f;b.detpack=0;
    planPack(&b,m);check(m.mode==Free,"real inventory required");
    b.detpack=2;b.bot_has_flag=true;planPack(&b,m);
    check(m.mode==Free,"carrier will not try to breach");
    b.bot_has_flag=false;
    planPack(&b,m);
    check(m.mode==Plant && q.canal && q.node==101,"route to real grate");
    check(packRun(&b,m) && q.step==EnterCanal,"canal approach");
    check(hullFree(b.pEdict,wp(101)+Vector(0,0,4),Vector(-504,-572,-1792)) &&
        hullFree(b.pEdict,Vector(-504,-572,-1792),Vector(-504,-572,-2119)) &&
        hullFree(b.pEdict,Vector(-504,-572,-2119),q.point+Vector(0,0,1)),"bridge descent geometry");
    v.origin=q.point+Vector(0,0,.125f);
    b.f_think_time+=1.7f;
    check(packRun(&b,m) && command.empty(),"no plant on dry land");
    v.waterlevel=2;v.flags=0;
    check(packRun(&b,m)&&command.empty(),"bottom contact required");
    v.flags=FL_ONGROUND;
    packRun(&b,m);b.f_think_time+=.16f;
    check(packRun(&b,m)&&command=="detstart" && cmdArg=="20","underwater breach uses twenty seconds");
    b.detpack=0;b.f_think_time+=2.4f;command.clear();
    check(packRun(&b,m)&&command.empty()&&q.step==HoldPack,"do not interrupt placement");
    b.f_think_time+=1.1f;
    check(packRun(&b,m)&&command=="detstop"&&q.step==LeavePack && q.until==q.placed+23.f,"head to ladder and track the full breach fuse");
    const Vector landings[]={{-412,-223,-2120},{-412,-223,-1939},{-412,-48,-1944},{-412,107,-1944},
        {-632,107,-1944},{-640,296,-1944},{-688,368,-1944}};
    int idx=0;
    for(Vector a:landings){
        check(hullFree(b.pEdict,v.origin+Vector(0,0,3),a+Vector(0,0,3)),"canal exit geometry");
        v.origin=a;b.f_think_time+=.4f;
        if(idx)v.waterlevel=0;
        packRun(&b,m);
        if(idx==0)check(b.f_vertical_speed>0,"climb exit ladder");
        if(idx==3){
            check(q.leg==3 && !b.f_move_speed && !clear(q.point-Vector(0,0,24),v.origin),"wait behind solid lip");
            b.f_think_time=q.until+.2f;packRun(&b,m);
        }
        ++idx;
    }
    check(m.mode==Free&&b.current_wp==107,"resume after blast");
    world.pStringBase=VULPINE_DAM_MAP;grateEnt=nullptr;
    std::cout<<"Intake grate inventory, water, floor, hold, ladder and covered return passed.\n";
    for(stage=0;stage<3;stage++){
        scriptState();
        int spawn=std::array<int,3>{134,379,663}[stage];
        int id=std::array<int,3>{190,371,638}[stage];
        resetAt(TFC_CLASS_ENGINEER,spawn,1);
        check(openingEngineer(&b)&&sentry(&b).id==id,"rush active tool room");
        reset(1,TFC_CLASS_ENGINEER,spawn);bots[1].jobType[0]=JOB_BUILD_SENTRY;bots[1].job[0].waypoint=id;
        check(stage?gateSite(&b)<0&&sentry(&b).id!=id:gateSite(&b)==id&&freeBay(&b)==-1,"avoid competing for opening window");
        bool planned=false;
        for(int i=0;i<num_waypoints && !planned;i++){
            if(!normal(i) || !WaypointAvailable(i,1) || (wp(i)-wp(stage+3)).Length()>960)continue;
            resetAt(TFC_CLASS_DEMOMAN,i,1);
            reset(1,TFC_CLASS_SOLDIER,i);
            flag=edict_t{};flag.v.origin=wp(i)-Vector(0,0,24);flag.v.impulse=300+stage;
            auto& mate=bots[1];mate.f_think_time=50;
            mate.jobType[0]=JOB_DEFEND_FLAG;auto& j=mate.job[0];
            j.object=&flag;j.origin=flag.v.origin;j.waypoint=i;j.f_bufferedTime=49;
            planPack(&b,m);
            if(m.mode!=Plant)continue;
            planned=true;
            check(q.cover>=0&&route(q.node,q.cover,1)&&
                (q.point-q.drop).Length2D()<=115,"cover selected before plant near flag");
            flag.v.owner=&other;
            check(!packRun(&b,m)&&m.mode==Free&&command.empty(),"cancel on flag pickup before plant");
            flag.v.owner=nullptr;b.f_think_time+=3.2f;planPack(&b,m);
            check(m.mode==Plant,"reconsider live drop");
            v.origin=q.point;b.current_wp=q.node;
            packRun(&b,m);b.f_think_time+=.2f;
            check(packRun(&b,m)&&command=="detstart" && cmdArg=="50","Red flag uses 50 seconds");
            edict_t armedPack{};armedPack.v.owner=b.pEdict;armedPack.v.origin=q.point;packEnt=&armedPack;
            b.f_think_time+=3.6f;
            check(!packRun(&b,m)&&q.armed && command=="detstop"&&m.mode==Free,"keep defending after planting");
            b.f_think_time=q.placed+20;planPack(&b,m);
            check(m.mode==Free&&q.armed,"leave normal jobs running during long fuse");
            b.f_think_time=q.placed+47;planPack(&b,m);
            check(m.mode==Plant && packRun(&b,m)&&q.step==LeavePack&&b.goto_wp==q.cover,"escape given priority");
            v.origin=wp(q.cover);
            check(packRun(&b,m)&&!b.f_move_speed,"hold cover");
            packEnt=nullptr;b.f_think_time=q.until+.2f;
            check(!packRun(&b,m)&&m.mode==Free,"return after timed pack");
            std::cout<<"Stage "<<stage+1<<" gate priority and flag detpack test. WP "<<i<<" to cover WP "<<q.cover<<".\n";
        }
        check(planned,"flag cover route found");
    }
}
bool bot_can_build_teleporter=true;
static void fieldDeviceChain(bot_t& b);
static void maintenanceTests() {
    using namespace vulpine::ai;
    redShift=0;
    auto& b=bots[0];
    for(stage=0;stage<3;stage++){
        scriptState();
        for(int tm:{0,1}){
            const int i=tm?std::array<int,3>{190,371,638}[stage]:
                           std::array<int,3>{869,873,877}[stage];
            reset(0,TFC_CLASS_ENGINEER,i);
            condition[0]={};supply[0]={};
            b.current_team=tm;
            b.jobType[0]=JOB_BUILD_SENTRY;b.job[0].waypoint=i;
            check(gateRun(&b)==(tm==1),"opening builder keeps heading through distractions");
            b.jobType[0]=JOB_NONE;
            const int exit=tm?std::array<int,3>{221,457,745}[stage]:
                              std::array<int,3>{206,449,736}[stage];
            int paired=0;
            for(int j=0;j<num_waypoints;j++){
                if(!(waypoints[j].flags&W_FL_TFC_TELEPORTER_ENTRANCE) || !WaypointAvailable(j,tm))continue;
                check(route(j,exit,tm) && route(exit,j,tm) && WaypointDistanceFromTo(j,exit,tm)>=1400 &&
                      WaypointDistanceFromTo(exit,j,tm)>=1400,"active teleporter pair meets both FoXBot distance checks");
                ++paired;
            }
            check(paired>=1,"active teleporter pair");
            reset(1,TFC_CLASS_ENGINEER,i);
            auto& partner=bots[1];partner.current_team=tm;partner.jobType[0]=JOB_BUILD_TELEPORT;
            partner.job[0].waypoint=exit;
            check(pairClaimed(&b),"protect pending pair");
            partner.jobType[0]=JOB_NONE;partner.tpExit=&other;other.free=0;partner.tpExitWP=exit;
            check(pairClaimed(&b),"protect live pair");
            partner.tpExit=nullptr;
            check(!pairClaimed(&b),"release lost pair");
            b.current_team=tm;b.has_sentry=true;b.sentryWaypoint=i;
            edict_t gun{};b.sentry_edict=&gun;
            gun.v.health=136;gun.v.max_health=180;
            gun.v.origin=wp(i)+(wp(WaypointFindNearestAiming(wp(i)))-wp(i)).Normalize()*64;
            gun.v.absmin=gun.v.origin-Vector(16,16,20);gun.v.absmax=gun.v.origin+Vector(16,16,20);
            auto& v=b.pEdict->v;
            v.origin=wp(i)+(gun.v.origin-wp(i))*.47f;
            b.m_rgAmmo[3]=23;weapon_defs[TF_WEAPON_SPANNER].iAmmo1=3;
            if(!tm){
                const auto before=world.pStringBase;
                world.pStringBase=VULPINE_DAM_MAP "\0models/sentry3.mdl";gun.v.model=damEntityOffset;
                gun.v.health=180;v.flags=FL_ONGROUND;waves[0]={};
                fieldDeviceChain(b);
                condition[0]={};world.pStringBase=before;gun.v.model=0;gun.v.health=136;
            }
            b.enemy.ptr=&other;b.enemy.f_seenDistance=100;
            b.current_weapon.iId=TF_WEAPON_SPANNER;
            forwardDir=(gun.v.origin+Vector(0,0,9)-v.origin-v.view_ofs).Normalize();
            check(upkeep(&b)&&b.jobType[0]==JOB_MAINTAIN_OBJECT &&
                  assess_JobMaintainObject(&b,b.job[0])>790 && tending(&b),"repair ahead of resupply");
            check(wrench(&b,b.job[0])==JOB_UNDERWAY && (v.button&IN_ATTACK),"wrench despite enemy");
            v.button=0;b.current_weapon.iId=TF_WEAPON_SHOTGUN;fired=false;
            check(wrench(&b,b.job[0])==JOB_UNDERWAY && !(v.button&IN_ATTACK) && fired,"switch back to spanner");
            gun.v.health=180;
            check(!urgentRepair(&b) && upkeep(&b) && b.jobType[0]==JOB_GET_AMMO,"fetch after repairs");
            gun.v.max_health=0;gun.v.health=164;
            check(urgentRepair(&b) && upkeep(&b) && b.jobType[0]==JOB_MAINTAIN_OBJECT,"notice new damage with no max health field");
            b.m_rgAmmo[3]=0;
            check(assess_JobMaintainObject(&b,b.job[0])==PRIORITY_NONE && upkeep(&b) && b.jobType[0]==JOB_GET_AMMO,"empty gunner restocks");
            check(tending(&b) && b.job[0].waypoint==bag(&b),"stay on supply route with enemy present");
            b.m_rgAmmo[3]=200;
            check(upkeep(&b)&&b.jobType[0]==JOB_MAINTAIN_OBJECT,"return to gun");
            b.bot_has_flag=true;check(!tending(&b),"flag overrides repairs");b.bot_has_flag=false;
            gun.free=1;check(!tending(&b),"destroyed gun released");
            b.sentry_edict=nullptr;
        }
    }
    std::cout<<"All three stages and both teams passed repair under fire and restock decisions.\n";
}
