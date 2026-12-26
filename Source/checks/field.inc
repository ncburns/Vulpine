// Modified for Vulpine on 2026-12-19.
// SPDX-License-Identifier: GPL-2.0-or-later
// Synthetic two-team practice lane with a level floor. Gameplay inputs
// are injected, while the profile, route and action functions are real.
static void fieldChecks(){
    using namespace vulpine::ai;
    const char names[]="lane5\0building_dispenser\0building_teleporter\0models/sentry3.mdl";
    world.pStringBase=names;world.mapname=0;max_teams=2;world.maxClients=0;
    mask(255);RoleStatus[0]=RoleStatus[1]=50;offsetSeed=0;
    for(auto& x:bots)x.is_used=false;
    shut=shutHull=testWall=hole=botdontshoot=false;flat=canWalk=true;spyScene=0;
    gunEnt=teleEnt=shootFlag=rocketEnt=dispEnt=sgBase=hit=pipeEnt=series=nullptr;
    pipes=seriesN=0;bot_use_grenades=2;
    num_waypoints=24;
    for(int i=0;i<num_waypoints;i++){
        waypoints[i]=WAYPOINT{};waypoints[i].origin=Vector(i*120,0,36.125f);
        auto* a=paths[i]=static_cast<PATH*>(std::malloc(sizeof(PATH)));assert(a);
        a->next=nullptr;
        for(int k=0;k<MAX_PATH_INDEX;k++)a->index[k]=-1;
        if(i>0)a->index[0]=i-1;
        if(i+1<num_waypoints)a->index[1]=i+1;
    }
    // Put team-locked endpoints off the main lane.
    auto spur=[](int i,int near,int flags,float y){
        waypoints[i].flags=flags;waypoints[i].origin=wp(near)+Vector(0,y,0);
        auto* a=paths[i];a->index[0]=near;a->index[1]=-1;
        for(int j=0;j<MAX_PATH_INDEX;j++)if(paths[near]->index[j]<0){paths[near]->index[j]=i;return;}
        assert(false);
    };
    paths[13]->index[1]=-1;
    spur(14,1,W_FL_TEAM_SPECIFIC|W_FL_TFC_FLAG,120);
    spur(15,12,W_FL_TEAM_SPECIFIC|W_FL_TFC_FLAG_GOAL,120);
    spur(16,12,W_FL_TEAM_SPECIFIC|1|W_FL_TFC_FLAG,-120);
    spur(17,1,W_FL_TEAM_SPECIFIC|1|W_FL_TFC_FLAG_GOAL,-120);
    spur(18,2,W_FL_TFC_SENTRY,120);spur(19,2,W_FL_AIMING,167);
    spur(20,8,W_FL_TFC_TELEPORTER_EXIT,120);spur(21,8,W_FL_AIMING,168);
    spur(22,6,0,255);spur(23,7,0,255);
    paths[22]->index[1]=23;paths[23]->index[1]=22;
    waypoints[5].flags=W_FL_AMMO;
    WaypointRouteInit();
    check(vulpine::profiles::available() && vulpine::profiles::map.kind==vulpine::profiles::Capture,"practice lane configured");
    auto& b=bots[0];auto& v=people[0].v;auto& m=state[0];
    auto setup=[&](int cls,int at,int tm){
        reset(0,cls,at);b.current_team=tm;v.team=tm+1;v.flags=FL_ONGROUND;
        b.f_max_speed=v.maxspeed=275;v.armorvalue=110;b.branch_waypoint=-1;b.goto_wp=-1;
        b.f_think_time=60;command.clear();forwardDir=Vector(1,0,0);
        lives[0]={};syncLevel(&b);
    };
#include "stock_cover58.inc"
#include "field_rifle58.inc"
#include "sentry_throw.inc"
#include "covered_guns.inc"
#include "gun_response.inc"
    {
        edict_t unit{};unit.v.classname=6;unit.v.health=100;unit.v.solid=SOLID_BBOX;
        auto saved=watch[0];auto prior=state[0];
        for(int tm:{0,1}){
            setup(TFC_CLASS_DEMOMAN,3,tm);m={};v.health=100;
            v.origin=wp(3);v.v_angle=Vector(0,0,0);v.velocity=Vector(0,0,0);
            unit.v.origin=v.origin+Vector(79,0,0);unit.v.team=2-tm;
            check(enemyDepot(&b,&unit),"reject enemy dispenser on both teams");
            check(passAround(&b,&unit,Vector(1,0,0),240) && b.f_side_speed>120,"peel out of dispenser lane");
            unit.v.team=tm+1;check(!enemyDepot(&b,&unit),"preserve friendly dispenser");
            edict_t client{};client.v.solid=SOLID_SLIDEBOX;client.v.flags=FL_CLIENT;
            client.v.health=100;client.v.origin=v.origin+Vector(65,0,0);
            client.v.velocity=Vector(-155,0,0);
            for(int i=0;i<12;i++){
                client.v.origin.y=i%2?3:-3;b.f_think_time+=.02f;
                check(passAround(&b,&client,Vector(1,0,0),240) && b.f_side_speed>0,"consistent passing shoulder");
            }
            hole=true;
            check(passAround(&b,&client,Vector(1,0,0),240) && !b.f_side_speed && !b.f_move_speed,
                  "yield when both sides would leave the floor");
            hole=false;passing[0]={};
            v.flags=FL_ONGROUND|FL_DUCKING;v.button=IN_DUCK;
            b.enemy.ptr=nullptr;b.nadePrimed=false;watch[0].live=true;watch[0].settled=true;
            for(int i=0;i<180;i++){
                b.f_think_time+=1.f/60.f;v.v_angle=Vector(0,179.8f,0);
                v.ideal_yaw=i%2?-179.8f:179.35f;v.idealpitch=i%2?-.32f:.45f;
                b.f_move_speed=i%2?-6.f:8.f;b.f_side_speed=3.f;
                steadyPost(&b);
                check(!b.f_move_speed && !b.f_side_speed && v.ideal_yaw==v.v_angle.y &&
                      v.idealpitch==0,"stable crouched post across yaw wrap");
            }
            v.button|=IN_ATTACK;v.ideal_yaw=-179.8f;steadyPost(&b);
            check(v.ideal_yaw<0,"leave shot alignment alone");
            setup(TFC_CLASS_ENGINEER,3,tm);v.health=100;
            b.dispenser_edict=&unit;b.has_dispenser=true;b.bot_skill=4;
            check(!consumeUse(&b),"no detonation merely from proximity");
            hostileUse(&b,b.f_think_time);
            check(consumeUse(&b)==!tm && !consumeUse(&b),"Blue hostile-use alert only once at low skill");
            hostileUse(&b,b.f_think_time);++unit.serialnumber;
            check(!consumeUse(&b),"stale alert cannot destroy replacement dispenser");
            hostileUse(&b,b.f_think_time);b.f_think_time+=1;
            check(!consumeUse(&b),"expired hostile-use alert");
            b.dispenser_edict=nullptr;b.has_dispenser=false;
        }
        watch[0]=saved;state[0]=prior;
        std::cout<<"Both teams, player passing, hostile dispenser clearance, no safe side, 360 crouch frames and dispenser-use alerts passed.\n";
    }
#include "silent_gate.inc"
#include "open_lanes.inc"
#include "overshoot.inc"
    // Move the synthetic scoring endpoint while exercising the same lane.
    auto originalMap=vulpine::profiles::map;
    waypoints[10].flags|=W_FL_TFC_FLAG_GOAL;vulpine::profiles::map.goal[0]=10;
#include "run_up.inc"
    waypoints[10].flags=0;
    waypoints[6].flags|=W_FL_TFC_FLAG_GOAL;vulpine::profiles::map.goal[0]=6;
#include "watch_lane.inc"
#include "traffic.inc"
    waypoints[6].flags=0;
    waypoints[8].flags|=W_FL_TFC_FLAG_GOAL;vulpine::profiles::map.goal[0]=8;
#include "corner_flight.inc"
    waypoints[8].flags=0;vulpine::profiles::map=originalMap;
#include "reload.inc"
    {
        // Reproduce two destroyed exits. A failed build, broadcast or
        // duplicate owner notice cannot block a first replacement.
        setup(TFC_CLASS_ENGINEER,6,1);exitLogs[0]={};
        trackExit(&b,20);
        buildStatus(0,"#Teleporter_Exit_Built");
        check(!pressuredExit(&b,20),"a working exit is not a lost route");
        b.f_think_time+=35;
        buildStatus(0,"#Teleporter_Exit_Destroyed");
        buildStatus(0,"#Teleporter_Exit_Destroyed");
        check(!pressuredExit(&b,20),"one lost exit may be rebuilt");
        b.f_think_time+=34;trackExit(&b,20);
        b.f_think_time+=60;buildStatus(0,"#Teleporter_Exit_Destroyed");
        check(pressuredExit(&b,20) && pressuredExit(&b,8) && !pressuredExit(&b,1),
              "repeated losses affect that pocket only");
        b.current_team=0;check(!pressuredExit(&b,20),"teammates changing sides forget losses");b.current_team=1;
        auto& x=exitLogs[0].last;
        --x.stage;check(!pressuredExit(&b,20),"exit danger does not carry to another stage");++x.stage;
        ++x.graph;check(!pressuredExit(&b,20),"old graph ignored");--x.graph;
        ++x.serial;check(!pressuredExit(&b,20),"a replacement Engineer starts with a clean slate");--x.serial;
        job_struct job{};job.waypoint=20;job.phase=1;job.f_bufferedTime=b.f_think_time;
        check(devicePriority(&b,job,true)==INT_MAX,"never cancel paid construction");
        b.f_think_time+=90;check(!pressuredExit(&b,20),"site available after cooldown");
        trackExit(&b,20);b.f_think_time+=51;buildStatus(0,"#Teleporter_Exit_Destroyed");
        check(!pressuredExit(&b,20),"widely spaced losses allow another try");
        exitLogs[0]={};
    }
#include "carry_loss.inc"
    for(int tm:{0,1}){
        setup(TFC_CLASS_SOLDIER,2,tm);
        b.current_weapon.iId=TF_WEAPON_RPG;b.current_weapon.iClip=4;
        int slot=weapon_defs[TF_WEAPON_RPG].iAmmo1;weapon_defs[TF_WEAPON_RPG].iAmmo1=4;
        b.m_rgAmmo[4]=10;
        check(rocketAllowed(&b,7),"new rollout allowed");
        recordRocket(&b,wp(2),wp(7));
        b.f_think_time+=.6f;b.current_wp=7;v.origin=wp(7);observeRocket(&b);
        b.goto_wp=2;m=Move{};lives[0]={};syncLevel(&b);
        job_struct r{};r.waypoint=2;r.f_bufferedTime=b.f_think_time;
        check(!rocketAllowed(&b,2) && assess_JobRocketJump(&b,r)==PRIORITY_NONE,
              "queued reversal blocked across a new movement order");
        b.f_think_time+=4;r.f_bufferedTime=b.f_think_time;
        check(!rocketAllowed(&b,3) && !take(&b,m,7,2,Rocket) &&
            assess_JobRocketJump(&b,r)==PRIORITY_NONE,"no return launch through either planner");
        r.waypoint=12;
        check(rocketAllowed(&b,12) && assess_JobRocketJump(&b,r)>0,"forward follow-up after recovery");
        b.last_spawn_time=b.f_think_time;
        check(rocketAllowed(&b,2),"launch history cleared for a new life");
        weapon_defs[TF_WEAPON_RPG].iAmmo1=slot;
    }
    for(int tm=0;tm<2;tm++){
        int cap=tm?17:15,from=tm?5:8;
        {
            setup(TFC_CLASS_SPY,from,tm);
            b.bot_has_flag=true;b.goto_wp=cap;b.disguise_state=DISGUISE_COMPLETE;
            b.grenades[0]=2;b.grenades[1]=1;
            b.f_move_speed=285;b.f_side_speed=0;b.current_weapon.iId=TF_WEAPON_SUPERSHOTGUN;
            b.current_weapon.iClip=12;v.flags=0;v.button=IN_JUMP;
            auto save=other;other={};other.v.health=100;other.v.team=2-tm;
            other.v.solid=SOLID_SLIDEBOX;other.v.playerclass=TFC_CLASS_DEMOMAN;
            other.v.origin=v.origin+Vector(97,0,0);world.maxClients=1;
            forwardDir=(other.v.origin-v.origin-v.view_ofs).Normalize();
            check(spyCarrierShot(&b) && (v.button&IN_ATTACK) && (v.button&IN_JUMP) &&
                b.goto_wp==cap && b.f_move_speed==285 && !b.f_side_speed,
                "jumping Spy can shoot directly through a blocker without losing momentum");
            shut=true;check(!spyCarrierShot(&b) && !(v.button&IN_ATTACK),"no shot through walls");shut=false;
            other.v.origin=v.origin+Vector(0,97,0);
            check(!spyCarrierShot(&b),"do not follow side targets");
            other.v.origin=v.origin+Vector(97,0,0);other.v.team=tm+1;
            check(!spyCarrierShot(&b),"friendly blocker");
            other.v.team=2-tm;m.held=1;
            check(!spyCarrierShot(&b),"preserve special jump");
            m.held=0;other=save;world.maxClients=0;
        }
        for(int cls:{TFC_CLASS_MEDIC,TFC_CLASS_SOLDIER,TFC_CLASS_DEMOMAN}){
            setup(cls,from,tm);b.bot_has_flag=true;
            b.grenades[0]=b.grenades[1]=1;b.enemy.ptr=&other;
            if(cls==TFC_CLASS_SOLDIER){b.current_weapon.iId=TF_WEAPON_RPG;b.current_weapon.iClip=1;}
            check(universal(&b) && m.carrying && m.land==cap && b.goto_wp==cap,"either team can boost on original tags");
            if(cls==TFC_CLASS_SOLDIER)check(m.mode==Air && (v.button&IN_JUMP),"CTF rocket jump");
            else check(m.mode==RunUp && command==(cls==TFC_CLASS_MEDIC?"+gren2":"+gren1"),"CTF handheld type");
        }
        setup(TFC_CLASS_SOLDIER,from,tm);b.bot_has_flag=true;b.current_weapon.iId=TF_WEAPON_RPG;
        b.current_weapon.iClip=1;v.health=24;
        check(universal(&b) && m.mode==Free && !(v.button&IN_JUMP) && b.goto_wp==cap,"injured carrier stays on route");
        setup(TFC_CLASS_ENGINEER,4,tm);
        check(defendedPad(&b)<0,"CTF has no dispenser trap on the cap");
        check(authored(&b,W_FL_TFC_SENTRY)==18 && authored(&b,W_FL_TFC_TELEPORTER_EXIT)==20,"authored engineer sites");
        weapon_defs[TF_WEAPON_SPANNER].iAmmo1=3;b.m_rgAmmo[3]=200;b.current_weapon.iId=TF_WEAPON_SPANNER;
        edict_t gun{};gun.v.health=gun.v.max_health=170;gun.v.origin=wp(18);gun.v.model=sizeof("lane5\0building_dispenser\0building_teleporter");
        b.sentry_edict=&gun;b.sentryWaypoint=18;b.has_sentry=true;
        b.jobType[0]=JOB_MAINTAIN_OBJECT;b.job[0].object=&gun;
        b.currentJob=0;
        edict_t part[3]{};
        b.dispenser_edict=&part[0];b.tpEntrance=&part[1];b.tpExit=&part[2];b.tpEntranceWP=4;b.tpExitWP=20;
        for(int i=0;i<3;i++){
            auto& e=part[i];e.v.origin=v.origin+Vector(40,0,-19);
            e.v.team=tm+1;e.v.classname=i?25:6;e.v.owner=b.pEdict;e.v.health=e.v.max_health=100;
        }
        check(!fieldRepair(&b),"healthy devices do not lure engineer away");
        for(int i=0;i<3;i++){
            auto& dev=part[i];dev.v.health=53;v.button=0;b.f_think_time+=1;
            if(i==1)dev.v.max_health=0;
            forwardDir=(dev.v.origin+Vector(0,0,6)-v.origin-v.view_ofs).Normalize();
            check(fieldRepair(&b) && serviceTrips[0].slot==i && (v.button&IN_ATTACK) && (v.button&IN_DUCK),
                  "wrench damaged dispenser or teleporter half");
            gun.v.health=142;v.button=0;
            check(!fieldRepair(&b) && b.goto_wp==18 && urgentRepair(&b),"sentry damage preempts repair");
            gun.v.health=170;b.f_think_time+=1;
            check(fieldRepair(&b) && (v.button&IN_ATTACK),"resume repair after priority task");
            dev.v.health=100;v.button=0;
            check(!fieldRepair(&b) && b.goto_wp==18 && b.job[0].object==&gun,"finish repair and resume sentry duty");
        }
        auto& pad=part[2];pad.v.origin=wp(20);pad.v.health=11;
        b.f_think_time+=1;
        b.has_dispenser=true;
        check(finishedNest(&b) && !fieldRepair(&b) && b.goto_wp==18,"completed nest stays with gun when a remote pad takes damage");
        b.has_dispenser=false;
        pad.serialnumber++;check(!fieldRepair(&b) && b.goto_wp==18,"reused entity cancels trip");
        pad.v.team=2-tm;b.f_think_time+=1;
        check(!fieldRepair(&b),"never wrench hostile device");
        pad.v.team=1+tm;b.m_rgAmmo[3]=0;
        check(!fieldRepair(&b),"no repair without metal");
        // A buffered routine ammo errand must not suppress a real
        // repair, even if the graph has temporarily lost the nearest node.
        {
            auto save=b;auto old=part[2];auto oldWave=waves[0];
            auto oldPlayer=v;
            b.m_rgAmmo[3]=84;b.jobType[1]=JOB_GET_AMMO;
            b.job[1].waypoint=4;b.job[1].phase=0;waves[0]={};
            auto& unit=part[0];
            for(int k=0;k<3;k++){
                serviceTrips[0]={};
                for(auto& e:part){e.v.health=e.v.max_health=100;}
                auto& e=part[k];
                e.v.health=47;e.v.origin=v.origin+Vector(38,0,-16);
                forwardDir=(e.v.origin+Vector(0,0,6)-v.origin-v.view_ofs).Normalize();
                b.f_think_time+=1;v.button=0;
                check(needsMetal(&b) && universal(&b) && (v.button&IN_ATTACK) &&
                      serviceTrips[0].slot==k && b.jobType[1]==JOB_GET_AMMO,
                      "both teams interrupt ordinary top-up to repair in the full controller");
                b.current_wp=-1;v.button=0;b.f_think_time+=.1f;
                check(fieldRepair(&b) && v.button&IN_ATTACK,"local repair requires no waypoint");
                b.current_wp=save.current_wp;
                e.v.health=100;check(!fieldRepair(&b),"resume interrupted refill once repaired");
            }
            serviceTrips[0]={};b.f_think_time+=1;
            const auto savedGun=gun.v.origin;
            gun.v.origin=v.origin+Vector(0,38,0);b.sentry_ammo=160;
            edict_t mate=unit;mate.v.health=21;mate.v.owner=nullptr;dispEnt=&mate;
            boxGun=&mate;mate.v.absmin=mate.v.origin-Vector(12,12,3);
            mate.v.absmax=mate.v.origin+Vector(12,12,15);
            forwardDir=(center(&mate)-v.origin-v.view_ofs).Normalize();
            v.button=0;
            check(fieldRepair(&b) && serviceTrips[0].slot==3 && (v.button&IN_ATTACK),
                 "help a nearby positively identified teammate dispenser");
            mate.v.team=2-tm;v.button=0;
            check(!fieldRepair(&b) && !(v.button&IN_ATTACK),"do not touch an enemy building after team change");
            mate.v.team=1+tm;b.f_think_time+=1;
            edict_t blocker{};hit=&blocker;shut=true;
            check(!fieldRepair(&b) && !(v.button&IN_ATTACK),"do not wrench through a blocker");
            shut=false;hit=dispEnt=boxGun=nullptr;gun.v.origin=savedGun;waves[0]=oldWave;part[2]=old;
            b=save;v=oldPlayer;serviceTrips[0]={};
        }
        // First sighting while already damaged, no max_health, no sentry.
        b.m_rgAmmo[3]=80;b.has_sentry=false;b.sentry_edict=nullptr;
        b.jobType[0]=JOB_NONE;v.flags=FL_ONGROUND;
        for(int k=0;k<3;k++){
            serviceTrips[0]={};
            for(auto& x:part)x.v.health=x.v.max_health=100;
            auto& dev=part[k];dev.v.health=26;dev.v.max_health=0;dev.v.owner=b.pEdict;
            dev.v.origin=v.origin+Vector(40,0,k?-32:-16);
            dev.v.absmin=dev.v.origin-Vector(12,12,3);
            dev.v.absmax=dev.v.origin+Vector(12,12,k?3:17);
            forwardDir=(center(&dev)-v.origin-v.view_ofs).Normalize();
            b.current_weapon.iId=TF_WEAPON_SHOTGUN;b.f_think_time+=2;v.button=0;
            selections.clear();
            check(fieldRepair(&b) && !selections.empty() && selections.back()=="tf_weapon_spanner" &&
                !(v.button&IN_ATTACK),"switch to wrench before using it");
            check(v.button&IN_DUCK,"lower eye height for the low profile devices");
            v.origin.z-=18;v.flags|=FL_DUCKING;v.view_ofs.z=12;
            forwardDir=(center(&dev)-v.origin-v.view_ofs).Normalize();
            b.current_weapon.iId=TF_WEAPON_SPANNER;b.f_think_time+=.1f;v.button=0;
            check(fieldRepair(&b) && serviceTrips[0].slot==k && (v.button&IN_ATTACK) &&
                 (v.button&IN_DUCK),"service from damaged first observation without active sentry");
            b.f_think_time+=1;v.button=0;
            check(fieldRepair(&b) && std::hypot(b.f_move_speed,b.f_side_speed)>0 && !(v.button&IN_ATTACK),
                "step to another shoulder on stalled repair");
            b.f_think_time+=.05f;dev.v.health+=18;v.button=0;
            check(fieldRepair(&b) && v.button&IN_ATTACK,"keep wrenching on measured progress");
            v.flags=FL_ONGROUND;v.origin.z+=18;v.view_ofs.z=28;
            dev.v.health=k?80:150;v.button=0;b.f_think_time+=.1f;
            check(!fieldRepair(&b) && serviceTrips[0].slot<0,"release once healthy");
        }
        setup(TFC_CLASS_DEMOMAN,tm?1:12,tm);
        b.current_weapon.iId=TF_WEAPON_PL;b.current_weapon.iClip=6;
        int home=vulpine::profiles::map.defend(tm);v.origin=wp(home);
        check(universal(&b) && watch[0].live && !watch[0].flag &&
              (watch[0].place.pose-v.origin).Length2D()>=minimumSetback && !(v.button&IN_ATTACK),"offset from own CTF pedestal");
        int defendingSide=tm?6:7;
        flag=edict_t{};flag.v.origin=wp(defendingSide)-Vector(0,0,26);v.origin=wp(defendingSide);b.current_wp=defendingSide;
        check(ownHalf(tm,flag.v.origin) && !ownHalf(1-tm,flag.v.origin),"CTF uses the correct half of the lane");
        vulpine::profiles::remember(&flag,1-tm);check(vulpine::profiles::defenseItem(&b,&flag),"associate drop with observed carrier");
        b.f_think_time+=.12f;
        check(universal(&b) && watch[0].flag==&flag &&
            (watch[0].place.pose-flag.v.origin).Length2D()>=flagMinimum && !(v.button&IN_ATTACK),"step away from moving drop");
        const Vector oldStance=watch[0].place.pose;
        v.origin=oldStance;
        flag.v.velocity=Vector(0,95,0);
        flag.v.origin.y+=41;b.f_think_time+=.1f;v.button=0;
        check(!guardOther(&b) && !(v.button&IN_ATTACK),"no first shot while the flag is sliding");
        job_struct oldDrop{};oldDrop.object=&flag;
        check(measuredFlagDuty(&b) && assess_JobPipetrap(&b,oldDrop)==PRIORITY_NONE,
              "old pipe job cannot fire while the flag is in motion");
        flag.v.velocity=Vector(0,0,0);flag.v.origin.y+=42;b.f_think_time+=.1f;
        check(guardOther(&b) && (watch[0].place.pose-oldStance).Length2D()>70 &&
              (watch[0].place.pose-flag.v.origin).Length2D()>=349 && !(v.button&IN_ATTACK),
              "recalculate full first-shot distance at the new drop");
        Vector post=watch[0].place.pose;
        v.origin=post+(flag.v.origin-post).Normalize()*9;
        b.f_think_time+=.1f;
        check(guardOther(&b) && !watch[0].settled && !(v.button&IN_ATTACK),
              "keep backing up through the old ten-unit settle tolerance");
        v.origin=watch[0].place.pose-Vector(0,0,18);v.flags|=FL_DUCKING;v.view_ofs.z=12;
        b.f_think_time+=.1f;universal(&b);forwardDir=(look-v.origin-v.view_ofs).Normalize();
        b.f_think_time+=.1f;universal(&b);
        check((v.button&IN_ATTACK) && (v.button&IN_DUCK),"crouched shot from new position");
        flag.v.owner=&other;
        check(!vulpine::profiles::defenseItem(&b,&flag) && !universal(&b),"stop trapping after pickup");
        flag.v.owner=nullptr;flag.v.origin=wp(vulpine::profiles::map.home[tm])-Vector(0,0,26);b.f_think_time+=.15f;
        check(!guardOther(&b) && !watch[0].live,"no CTF trap beyond midfield");
        flag.v.origin=wp(defendingSide)-Vector(0,0,26);b.f_think_time+=.15f;
        check(guardOther(&b) && watch[0].flag==&flag,"resume defense on return to own half");
#include "flag_cover.inc"
    }
    for(int cls=1;cls<=9;cls++){
        setup(cls,7,cls%2);v.health=93;
        check(!afterHit(&b),"no hit, no forced step");
        v.armorvalue-=5;b.f_think_time+=.05f;
        check(afterHit(&b) && std::hypot(b.f_move_speed,b.f_side_speed)>100,"armor hit moves idle class");
        v.origin=steps[0].dest;b.f_think_time+=.2f;
        check(!afterHit(&b),"stop after displacement");
        v.health-=20;b.f_think_time+=.08f;hole=true;
        check(!afterHit(&b),"no sidestep into void");hole=false;
        b.f_think_time+=.1f;b.f_injured_time=b.f_think_time;v.flags=0;
        check(!afterHit(&b),"keep airborne trajectory");
    }
    setup(TFC_CLASS_MEDIC,7,0);b.bot_has_flag=true;
    b.current_weapon.iId=TF_WEAPON_SUPERSHOTGUN;b.current_weapon.iClip=5;
    b.f_move_speed=260;v.v_angle.y=27;v.ideal_yaw=0;
    world.maxClients=2;other=edict_t{};other.v.origin=v.origin+Vector(110,55,0);
    other.v.solid=SOLID_SLIDEBOX;other.v.team=2;other.v.health=100;
    edict_t obstacle=other;obstacle.v.origin=v.origin+Vector(243,0,0);secondEnemy=&obstacle;
    forwardDir=(obstacle.v.origin-v.origin-v.view_ofs).Normalize();
    check(universal(&b) && v.button&IN_ATTACK && (look-obstacle.v.origin).Length()<1 && b.goto_wp==15,
          "blocker beats nearer flanker");
    for(float yaw:{29.f,21.f,8.f,0.f}){
        v.v_angle.y=yaw;b.f_think_time+=.05f;b.f_move_speed=260;b.f_side_speed=0;
        v.button=0;v.ideal_yaw=0;
        check(universal(&b) && (v.button&IN_ATTACK),"forward fire while moving");
        float r=yaw*.01745329252f;
        check(std::fabs(b.f_move_speed*std::cos(r)+b.f_side_speed*std::sin(r)-260)<.05f &&
              std::fabs(b.f_move_speed*std::sin(r)-b.f_side_speed*std::cos(r))<.05f && b.goto_wp==15,
              "aim turns independently of navigation");
    }
    shut=true;v.button=0;
    check(universal(&b) && !(v.button&IN_ATTACK),"stop firing through walls");
    shut=false;other.v.origin.x=obstacle.v.origin.x=v.origin.x-60;
    check(universal(&b) && !(v.button&IN_ATTACK) && b.goto_wp==15,"do not turn back for enemies");
    secondEnemy=nullptr;world.maxClients=0;
    waypoints[17].flags=0;waypoints[16].flags=0;waypoints[15].flags=0;++vulpineGraphRevision;
    check(!vulpine::profiles::available() && !universal(&b),"missing goals fall back to original bot");
    // Class weapon choice also applies on a map without a Vulpine profile.
    for(int tm:{0,1}){
        reset(0,TFC_CLASS_HWGUY,0);b.current_team=tm;
        auto old=weapon_defs[TF_WEAPON_AC];auto& player=b.pEdict->v;
        weapon_defs[TF_WEAPON_AC].iId=TF_WEAPON_AC;weapon_defs[TF_WEAPON_AC].iAmmo1=2;
        player.weapons=1<<TF_WEAPON_AC;b.m_rgAmmo[2]=1;b.current_weapon.iId=TF_WEAPON_SHOTGUN;
        b.current_weapon.iClip=5;selections.clear();
        check(!tactics(&b),"stock combat active without objective profile");
        readyCannon(&b);
        check(BotFireWeapon(Vector(75,0,0),&b,0) && selections.size()==1 &&
              selections.back()=="tf_weapon_ac" && !player.button,"unprofiled map still requests cannon");
        b.current_weapon.iId=TF_WEAPON_AC;b.current_weapon.iClip=255;
        check(BotFireWeapon(Vector(75,0,0),&b,0) && (player.button&IN_ATTACK),"stock combat holds cannon");
        weapon_defs[TF_WEAPON_AC]=old;
    }
    releasePaths();
    std::cout<<"Synthetic CTF movement, carrier fire, defense, injury and engineer maintenance passed."<<std::endl;
}
