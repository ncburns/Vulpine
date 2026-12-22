// Modified for Vulpine on 2026-12-19.
// SPDX-License-Identifier: GPL-2.0-or-later
// Optional authored Dustbowl graph + BSP. No game data included.
// Feed real, directed route segments into the shared planner. The
// takeoff state is injected. The jump input must come from the bot.
#include "walk_maps.inc"
#include "probe.inc"
static int fieldLaunches(int stage,int team,int start,int goal,int cls){
    using namespace vulpine::ai;
    int offers=0,samples=0;
    // The attackers' flag node is team restricted. Route defenders
    // toward the reachable edge of the gate, as in an actual rollout.
    if(!vulpine::profiles::usable(goal,team)){
        int near=-1;
        for(int i=0;i<num_waypoints;++i)
            if(normal(i) && vulpine::profiles::usable(i,team) && route(start,i,team) &&
               (near<0 || (wp(i)-wp(goal)).Length()<(wp(near)-wp(goal)).Length()))near=i;
        check(near>=0,"defender has an approach to the gate");
        goal=near;
    }
    const bool rocket=cls==TFC_CLASS_SOLDIER,conc=cls==TFC_CLASS_MEDIC;
    if(rocket)mapLanes(team,start,goal);
    const auto use=bot_use_grenades;const bool quiet=botdontshoot;
    bot_use_grenades=2;botdontshoot=false;
    for(int i=0;i<num_waypoints;i++){
        if(!normal(i) || !vulpine::profiles::usable(i,team) || !route(start,i,team) || !route(i,goal,team))continue;
        int next=WaypointRouteFromTo(i,goal,team);
        if(!indexOK(next) || next==i || (wp(i)-wp(next)).Length2D()<10)continue;
        if((wp(goal)-wp(i)).Length()+(wp(i)-wp(start)).Length()>(wp(goal)-wp(start)).Length()+1750)continue;
        ++samples;
        reset(0,cls,i);
        auto& b=bots[0];auto& v=b.pEdict->v;
        b.current_team=team;b.branch_waypoint=-1;b.goto_wp=goal;v.team=team+1;
        b.f_think_time=35;v.flags=FL_ONGROUND;b.f_max_speed=400;
        v.maxspeed=rocket?240:conc?320:280;v.health=100;v.armorvalue=120;
        b.grenades[0]=b.grenades[1]=1;
        if(rocket){b.current_weapon.iId=TF_WEAPON_RPG;b.current_weapon.iClip=3;v.armorvalue=200;}
        v.velocity=(wp(next)-wp(i)).Normalize()*v.maxspeed;
        Move move{};move.goal=vulpine::profiles::map.destination(team);move.team=team;
        command.clear();
        if(!routeLaunch(&b,move,goal))continue;
        ++offers;
        check(move.mode==RunUp && move.boost==(rocket?Rocket:conc?HandConc:HandFrag) &&
              (rocket?!move.held:command==(conc?"+gren2":"+gren1")),
              "route boost selects a valid class and grenade slot");
        check(dryStep(&b,wp(move.land)) && arcClear(&b,move.start,wp(move.land),move.peak,move.bow),
              "route landing and arc clear");
        if(rocket && blueAssault(move))check((wp(move.goal)-move.start).Length2D()<=finalRocketRange,
                                           "no attacking rocket jump from spawn");
        b.current_wp=move.from;v.origin=move.start;
        v.velocity=(wp(move.land)-move.start+move.bow*4).Normalize()*v.maxspeed;
        if(!rocket)b.f_think_time=move.prime+concTime(wp(move.land)-v.origin)+.01f;
        bool pressed=jumpRun(&b,move);
        check(pressed && (v.button&IN_JUMP) && move.mode==Air,"route boost launch pulse");
        v.flags=0;v.origin.z+=6;b.f_think_time=rocket?b.f_think_time+.06f:move.prime+4.10f;
        check(jumpRun(&b,move) && (rocket?(move.shot && (v.button&IN_ATTACK)):!move.held),
              "shoot on ascent or release a timed handheld");
        v.flags=FL_ONGROUND;v.origin=wp(move.land);b.f_think_time+=.7f;
        check(!jumpRun(&b,move) && move.rolledUntil>b.f_think_time && move.mode==Free,
              "open a landing hop after the special jump");
    }
    bot_use_grenades=use;botdontshoot=quiet;
    std::cout<<"Route boost "<<(VulpineAutomatic()?"Copper":"Dust")<<" "<<stage+1<<" team "
             <<team<<" class "<<cls<<" offers "<<offers<<"/"<<samples<<std::endl;
    check(samples>0 && offers>0,"route offers available on the active stage");
    return offers;
}
static void dustChecks(const char* file){
    using namespace vulpine::ai;
    in.close();in.clear();in.open(file,std::ios::binary);
    num_waypoints=get<int>();check(num_waypoints==713,"Dustbowl graph");
    for(int i=0;i<num_waypoints;i++)waypoints[i]=get<WAYPOINT>();
    loadEdges();lump(planes);lump(nodes);lump(leaves);lump(roots);lump(clips);lump(hulls);
    authoredRooms();
    check(VulpineSpawnRoom(Vector(-192,688,146)) && VulpineSpawnRoom(Vector(1264,1152,146)) &&
          !VulpineSpawnRoom(Vector(536,1120,146)), "low spawn markers protect both final rooms, never the lane between");
    in.close();WaypointRouteInit();
    world.pStringBase="dustbowl\0models/sentry3.mdl\0building_dispenser";world.mapname=0;world.maxClients=0;
    RoleStatus[0]=90;RoleStatus[1]=15;max_teams=2;
    flat=hole=shut=shutHull=testWall=false;canWalk=true;spyScene=0;
    gunEnt=teleEnt=shootFlag=rocketEnt=dispEnt=sgBase=hit=pipeEnt=series=nullptr;
    for(auto& o:bots)o.is_used=false;
    auto& b=bots[0];
#include "gate_clock.inc"
    gateTime::beginMap("dustbowl");
    mask(1);cannonChecks();
    int priorEntry=-1,priorExit=-1;
    for(int stage=0;stage<3;stage++){
        const char* manager=stage==0?"gate_1_mm":stage==1?"cap1":"cap2";
        gateTime::think(manager,1);
        gateTime::think(manager,6);
        mask(1<<stage);blue_av[7]=stage==2;
        check(vulpine::profiles::available()&&vulpine::profiles::map.kind==vulpine::profiles::Assault,"Dustbowl script");
        for(int tm=0;tm<2;tm++){
            int tagged=0,aimed=0,usable=0,offers=0,total=0,metalCount=0;
            int hopsSent=0,legs=0,lines=0,clears=0;
            int starts[][2]={{1,30},{709,106},{340,202}};int start=starts[stage][tm];
            if(!tm)attackTrials(stage,start,vulpine::profiles::map.goal[0]);
            if(tm)fieldLaunches(stage,tm,start,vulpine::profiles::map.home[0],TFC_CLASS_SOLDIER);
            else for(int cls:{TFC_CLASS_MEDIC,TFC_CLASS_DEMOMAN,TFC_CLASS_SOLDIER})
                fieldLaunches(stage,tm,start,vulpine::profiles::map.goal[0],cls);
            reset(0,TFC_CLASS_ENGINEER,start);b.current_team=tm;
            weapon_defs[TF_WEAPON_SPANNER].iAmmo1=3;
            builds[0]={};windows[0]={};reviews[0]={};waves[0]={};supply[0]={};
            auto& v=b.pEdict->v;v.team=tm+1;v.flags=FL_ONGROUND;v.v_angle.y=0;
            b.f_max_speed=400;b.branch_waypoint=-1;b.currentJob=0;
            b.m_rgAmmo[3]=80;
            check(needsMetal(&b) && bag(&b)>=0,"can restock from spawn");
            b.m_rgAmmo[3]=130;
            check(!queueDevice(&b,false),"disabled teleporters never preempt the opening gun");
            if(tm)check(!attackLink(&b) && !queueDevice(&b,true),"defending Engineer keeps gate priority");
            else {
                const auto saved=b;const auto view=v;const auto prevRay=forwardDir;
                const auto prevReceipt=receipts[0];
                edict_t pair[2]{};
                check(attackLink(&b),"attacker can start a link on this stage");
                b.m_rgAmmo[3]=200;
                if(stage){
                    command.clear();
                    b.tpEntrance=&pair[0];b.tpEntranceWP=priorEntry;
                    check(retireUnavailablePads(&b) && command=="detentryteleporter",
                          "release the previous attacking spawn");
                    b.tpEntrance=nullptr;b.tpEntranceWP=-1;command.clear();
                    b.tpExit=&pair[1];b.tpExitWP=priorExit;
                    check(retireUnavailablePads(&b) && command=="detexitteleporter",
                          "release a forward pad left on the previous stage");
                    b.tpExit=nullptr;b.tpExitWP=-1;command.clear();
                }
                for(int half=0;half<2;++half){
                    check(!b.has_sentry && queueDevice(&b,true) && b.jobType[0]==JOB_BUILD_TELEPORT,
                          "start and finish an attacking link before a field gun");
                    auto& plan=b.job[0];
                    int site=plan.waypoint,viaLink=approachSite(&b,site);
                    check((waypoints[site].flags&(half?W_FL_TFC_TELEPORTER_EXIT:W_FL_TFC_TELEPORTER_ENTRANCE)) &&
                          vulpine::profiles::usable(site,tm) && indexOK(viaLink) && route(b.current_wp,viaLink,tm) &&
                          assess_JobBuildTeleport(&b,plan)>775,"available, reachable pad wins over field gun");
                    command.clear();builds[0]={};forwardDir=Vector(1,0,0);
                    int hops=0;
                    while(b.current_wp!=viaLink){
                        int next=WaypointRouteFromTo(b.current_wp,viaLink,tm);
                        check(vulpine::profiles::usable(next,tm) && next!=b.current_wp && ++hops<num_waypoints,
                              "progress along a current-stage route to pad");
                        b.current_wp=next;v.origin=wp(next);b.f_think_time+=.16f;
                    }
                    v.velocity=Vector(0,0,0);v.flags=FL_ONGROUND;v.button=0;
                    for(int tick=0;tick<96 && !plan.phase;tick++){
                        flowRoute(&b);
                        check(buildTrip(&b) && closeBuild(&b) && b.current_wp==viaLink,"protect both ends of a link");
                        check(placeDevice(&b,plan,true)==JOB_UNDERWAY,"reach teleporter stance");
                        if(plan.phase)break;
                        v.origin=v.origin+Vector(b.f_move_speed,-b.f_side_speed,0)*.04f;
                        forwardDir=(look-v.origin-v.view_ofs).Normalize();b.f_think_time+=.04f;
                    }
                    check(plan.phase==1 && command=="build" && cmdArg==(half?"5":"4"),"issue proper pad command");
                    b.m_rgAmmo[3]-=125;b.f_think_time+=.16f;command.clear();
                    check(placeDevice(&b,plan,true)==JOB_UNDERWAY && plan.phase==2,"wait for pad entity");
                    auto& part=pair[half];part.v.origin=plan.origin-Vector(0,0,25);
                    part.v.owner=b.pEdict;part.v.team=tm+1;part.v.health=100;teleEnt=&part;
                    b.f_think_time+=5.2f;
                    check(placeDevice(&b,plan,true)==JOB_TERMINATED && (half?b.tpExit:b.tpEntrance)==&part,
                          "verify ownership of the completed pad");
                    teleEnt=nullptr;b.jobType[0]=JOB_NONE;
                    if(!half){
                        check(!queueDevice(&b,true) && upkeep(&b) && b.jobType[0]==JOB_GET_AMMO &&
                              route(b.current_wp,b.job[0].waypoint,tm),"take a connected refill between pads");
                        b.current_wp=b.job[0].waypoint;v.origin=wp(b.current_wp);b.f_think_time+=3;
                        b.jobType[0]=JOB_NONE;
                    }
                    b.m_rgAmmo[3]=200;
                }
                std::cout<<"Dustbowl stage "<<stage+1<<" opening Blue link "<<b.tpEntranceWP<<" to "<<b.tpExitWP<<std::endl;
                priorEntry=b.tpEntranceWP;priorExit=b.tpExitWP;
                check(!queueDevice(&b,true) && authored(&b,W_FL_TFC_SENTRY)>=0,"finished link releases field gun");
                b.tpEntrance=nullptr;b.tpEntranceWP=-1;b.current_wp=start;v.origin=wp(start);
                check(!retireUnavailablePads(&b) && queueDevice(&b,true) &&
                      (waypoints[b.job[0].waypoint].flags&W_FL_TFC_TELEPORTER_ENTRANCE),
                      "keep a valid exit when replacing the lost entrance");
                b.jobType[0]=JOB_NONE;b.tpEntrance=&pair[0];b.tpEntranceWP=priorEntry;
                b.tpExit=nullptr;b.tpExitWP=-1;
                check(queueDevice(&b,true) && (waypoints[b.job[0].waypoint].flags&W_FL_TFC_TELEPORTER_EXIT),
                      "replace only the missing exit");
                b=saved;v=view;receipts[0]=prevReceipt;forwardDir=prevRay;
                waves[0]={};supply[0]={};builds[0]={};command.clear();
            }
#include "cap_post.inc"
            int spot=authored(&b,W_FL_TFC_SENTRY);
            check(spot>=0 && !needsMetal(&b),"reachable authored sentry marker and budget");
            if(tm){
                const int sites[]={691,469,197};
                check(spot==sites[stage] && stagePost(&b,spot) && gateClaim(&b),"first gun covers the active Dustbowl gate");
            }
            int via=approachSite(&b,spot);
            check(indexOK(via) && route(start,via,tm),"route to SG staging point");
            auto& j=b.job[0];b.jobType[0]=JOB_BUILD_SENTRY;j.waypoint=spot;
            check(assess_JobBuildSentry(&b,j)>0,"SG assignment survives assessment");
            if(tm)check(assess_JobBuildSentry(&b,j)==798 && gateRun(&b),"opening has gate priority");
#include "dust_gate.inc"
            if(stage==2 && !tm){
                check(spot==392 && via==280 && !route(start,spot,tm),"isolated marker approached via connected catwalk");
                check(!firingWalk(&b,wp(via),wp(spot)),"straight route through post rejected");
            }
            // Graph routing is checked above. Advance to the final approach
            // and integrate the actual player commands on the fixed hull.
            b.current_wp=via;v.origin=wp(via);forwardDir=Vector(1,0,0);command.clear();
            int ticks=0;
            while(ticks++<145 && j.phase==0){
                b.f_think_time+=.04f;v.button=0;
                check(buildWindow(&b,j)==JOB_UNDERWAY,"stay on active construction");
                if(j.phase>0)break;
                Vector next=v.origin+Vector(b.f_move_speed,-b.f_side_speed,0)*.04f;
                check(hullFree(b.pEdict,v.origin+Vector(0,0,2),next+Vector(0,0,2)),"no walking through a post");
                v.origin=next;
                forwardDir=(look-v.origin-v.view_ofs).Normalize();
            }
            std::cout<<"Dustbowl "<<stage+1<<(tm?" Red":" Blue")<<" SG "<<spot<<" via "<<via<<" ticks "<<ticks
                     <<" metal "<<bag(&b)<<" phase "<<j.phase<<std::endl;
            check(command=="build" && cmdArg=="2" && j.phase==1,"send normal SG command");
            edict_t mine{},wrong{};auto& win=windows[0];command.clear();
            // Branch at the same real position into two response cases.
            // First simulate no response at all, then replay with a debit.
            if(tm){
                auto* post=stagePost(&b,spot);
                check(post && !post->spent && (post->base-win.expected).Length()<11 &&
                      DotProduct(post->line(),forwardDir)>.996f && (v.origin-win.expected).Length2D()>63,
                      "stand back 64 and build on the sighted lane");
            }
            const auto firstAttempt=j;
            const auto originalWindow=win;
            const auto originalStand=builds[0];
            const float originalTime=b.f_think_time;
            b.f_think_time+=.65f;
            check(buildWindow(&b,j)==JOB_UNDERWAY && win.repeated && command=="build" &&
                  cmdArg=="2","one retry on unacknowledged sentry command");
            command.clear();b.f_think_time+=.34f;
            check(buildWindow(&b,j)==JOB_UNDERWAY && command.empty() && j.phase==1,
                  "no repeated command while waiting");
            b.f_think_time+=.62f;
            check(buildWindow(&b,j)==JOB_UNDERWAY && command.empty() && j.phase==0 && win.attempt==1,
                  "blocked sentry placement advances to second stance");
            j=firstAttempt;win=originalWindow;builds[0]=originalStand;b.f_think_time=originalTime;
            wrong.v.team=tm?1:2;wrong.v.health=90;wrong.v.origin=win.expected;
            b.m_rgAmmo[3]=0;gunEnt=&wrong;b.f_think_time+=.22f;
            check(assess_JobBuildSentry(&b,j)==PRIORITY_MAXIMUM &&
                  buildWindow(&b,j)==JOB_UNDERWAY && j.phase==2 && !b.has_sentry && command.empty(),
                  "hold for debit, ignore enemy gun and do not duplicate request");
            mine.v.origin=win.expected-Vector(0,0,31);mine.v.health=mine.v.max_health=96;
            mine.v.owner=b.pEdict;mine.v.team=tm+1;
            gunEnt=&mine;b.f_think_time+=4.9f;
            check(buildWindow(&b,j)==JOB_TERMINATED && b.has_sentry && b.sentryWaypoint==spot &&
                  b.sentry_edict==&mine,"match delayed own SG");
            if(tm)check(completedSites(&b) && completedSites(&b)->latest==spot,"confirmed SG enters rebuild memory");
            check((command=="rotatesentry180")==bool(!tm && (waypoints[spot].flags&W_FL_TFC_SENTRY_180)),
                  "preserve authored rotation");
            if(tm){
                const auto* post=stagePost(&b,spot);
                check(post && post->spent && clear(mine.v.origin+Vector(0,0,38),post->target),"gun has gate lane");
                const float built=b.f_think_time;
                check(gateDuty(&b) && !b.SGRotated && command.empty(),"no gate turn at completion");
                b.f_think_time=80.99f;rotateGateGun(&b);
                check(!b.SGRotated && command.empty(),"still waiting 10.01 seconds from opening");
                b.f_think_time=81;++mine.serialnumber;rotateGateGun(&b);
                check(command.empty(),"reused SG edict cannot inherit the pending turn");
                --mine.serialnumber;rotateGateGun(&b);
                check(command=="rotatesentry180","Dustbowl turn at ten seconds");
                command.clear();b.f_think_time=95;rotateGateGun(&b);
                check(command.empty(),"no second turn after opening");b.f_think_time=built;
                check(b.SGRotated && DotProduct(rearOfGun(&b,mine.v.origin),post->line())<-.99f,
                      "Engineer services the gate gun from behind");
                noteLoss(&b);b.has_sentry=false;b.sentry_edict=nullptr;gunEnt=nullptr;
                b.last_spawn_time+=2;
                check(completedSites(&b)->lost && stagedGateSite(&b)<0,"loss survives Engineer respawn");
                int fallback=authored(&b,W_FL_TFC_SENTRY);
                b.last_spawn_time-=2;b.has_sentry=true;b.sentry_edict=&mine;gunEnt=&mine;
                recentBuilds[0].lost=false;
                check(indexOK(fallback) && fallback!=spot && (waypoints[fallback].flags&W_FL_TFC_SENTRY),
                    "stock gun fallback after confirmed room build");
            }
            gunEnt=nullptr;mine.v.model=9;
            b.jobType[0]=JOB_NONE;b.current_wp=start;b.m_rgAmmo[3]=200;
#include "upgrades52.inc"
            int pad=authored(&b,W_FL_TFC_TELEPORTER_ENTRANCE);
            check(indexOK(pad),"original teleporter entrance found");
            int end=authored(&b,W_FL_TFC_TELEPORTER_EXIT,pad);
            std::cout<<"  device choices "<<pad<<","<<end<<" depot "<<nextDepot(&b)<<std::endl;
#include "devices51.inc"
            b.sentry_edict=nullptr;b.has_sentry=false;
            for(int i=0;i<num_waypoints;++i){
                if(!vulpine::profiles::usable(i,tm))continue;
                if(waypoints[i].flags&W_FL_TFC_SENTRY){
                    ++tagged;
                    int aim=WaypointFindNearestAiming(wp(i));
                    reset(0,TFC_CLASS_ENGINEER,i);b.current_team=tm;
                    if(indexOK(aim))++aimed;
                    float score=scoreSite(&b,i,false);if(score>-100)++usable;
                }
                if(!normal(i))continue;
                int goal=tm?vulpine::profiles::map.home[0]:vulpine::profiles::map.goal[0];
                if((wp(i)-wp(vulpine::profiles::map.goal[0])).Length()+(wp(i)-wp(vulpine::profiles::map.home[0])).Length()>
                    (wp(vulpine::profiles::map.goal[0])-wp(vulpine::profiles::map.home[0])).Length()+1900)continue;
                reset(0,TFC_CLASS_ENGINEER,i);b.current_team=tm;
                ++total;if(authored(&b,W_FL_TFC_SENTRY)>=0)++offers;
                if(bag(&b)>=0)++metalCount;
                for(auto* p=paths[i];p;p=p->next)for(int j:p->index){
                    if(!vulpine::profiles::usable(j,tm)||!normal(j))continue;
                    Vector line=wp(j)-wp(i);line.z=0;if(line.Length2D()<90)continue;
                    reset(0,TFC_CLASS_SOLDIER,i);b.current_team=tm;
                    b.branch_waypoint=-1;b.goto_wp=goal;b.current_wp=j;
                    b.f_move_speed=b.f_max_speed=400;
                    auto& v=b.pEdict->v;v.flags=FL_ONGROUND;v.maxspeed=240;
                    v.velocity=line.Normalize()*240;
                    v.v_angle.y=v.ideal_yaw=std::atan2(line.y,line.x)*57.29578f;
                    state[0]=Move{};hops[0]=Hop{};
                    Vector path;bool lineOK=runningLine(&b,line.Normalize(),161,path);
                    ++legs;lines+=lineOK;clears+=lineOK&&landingClear(&b,line.Normalize(),161);
                    if(hop(&b,true,800,10)){
                        ++hopsSent;
                        check((v.button&IN_JUMP) && v.velocity.Length2D()<250,"grounded class-speed takeoff");
                        v.button=0;v.oldbuttons=IN_JUMP;v.flags=0;b.f_think_time+=.04f;
                        check(hop(&b,true,800,10) && !(v.button&IN_JUMP),"airborne release and steering");
                        v.velocity.z=170;b.f_think_time+=.074f;v.button=0;
                        check(hop(&b,true,800,10) && !(v.button&IN_DUCK),"Dustbowl steady hop stays upright");
                        v.flags=0;v.velocity.z=15;v.button=0;b.f_think_time+=.195f;
                        check(hop(&b,true,800,10) && !(v.button&(IN_JUMP|IN_DUCK)),"release before descent");
                        v.flags=FL_ONGROUND;v.oldbuttons=0;v.button=0;v.velocity.z=0;
                        b.f_move_speed=240;b.f_think_time+=.341f;
                        check(hop(&b,true,800,10) && (v.button&IN_JUMP),"repeat with matching clear runway");
                    }
                }
            }
            const int baseline[][2]={{230,247},{358,365},{196,212}};
            check(hopsSent>baseline[stage][tm],"more traversable takeoffs than the baseline on the fixed sample");
            check(offers>0 && metalCount>0 && hopsSent>0 && hopsSent<legs,"jump and safe walking both exercised");
            std::cout<<"Dust "<<stage+1<<" t"<<tm<<" sg "<<tagged<<" aimed "<<aimed<<" ok "<<usable<<" samples "<<total<<" choices "<<offers<<" bag "<<metalCount<<" hop "<<hopsSent<<"/"<<legs<<" lines "<<lines<<" clear "<<clears<<std::endl;
        }
#include "supplies.inc"
#include "dusttactics52.inc"
    }
    releasePaths();
}
