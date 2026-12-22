// SPDX-License-Identifier: GPL-2.0-or-later
// The BSP trace fixture omits moving brush entities. Supply their real
// closed bounds and the ordinary server manager notifications separately.
{
    auto oldClock=gateTime::clock;
    const char* title=world.pStringBase;
    bool damLayout=usesDamLayout();
    const bool thirdDust=!hatchMap && !damLayout && phase==2;
    const float savedFrame=gpGlobals->frametime;
    if(thirdDust || hatchMap)gpGlobals->frametime=.04f;
    std::string keys=std::string(title)+char(0);
    const int token=keys.size();
    keys+=phase==0?"gate_1":phase==1?(damLayout?"link":"gate_3"):"gate_5";
    edict_t gates[2]{};
    const Vector lo[][2]={
        {{-2224,2304,-464},{-2128,2688,-464}},
        {{1952,240,-336},{2368,240,-336}},
        {{-2112,-1216,-144},{}},
        {{-2444,-1990,-2108},{-1340,-1990,-2108}},
        {{-8,2400,-2092},{-8,2896,-2092}},
        {{2250,-1822,-1900},{}}};
    const Vector hi[][2]={
        {{-2208,2432,-352},{-2112,2784,-368}},
        {{2152,256,-176},{2560,256,-176}},
        {{-1984,-1184,0},{}},
        {{-2060,-1974,-1764},{-956,-1974,-1764}},
        {{8,2720,-1644},{8,3216,-1644}},
        {{2614,-1806,-1452},{}}};
    if(!hatchMap){
        world.pStringBase=keys.c_str();
        testDoors=gates;exitCount=phase==2?1:2;
        for(int i=0;i<exitCount;i++){
            gates[i].v.targetname=token;gates[i].v.absmin=lo[phase+3*damLayout][i];
            gates[i].v.absmax=hi[phase+3*damLayout][i];gates[i].v.solid=SOLID_BSP;
            gates[i].v.size=gates[i].v.absmax-gates[i].v.absmin;
            gates[i].v.speed=damLayout?(phase?389.f:383.f):(!phase && i?300.f:150.f);
        }
    }else toggles[phase].v.solid=SOLID_BSP;
    gateTime::beginMap(title);
    auto& dv=b.pEdict->v;dv.flags=FL_ONGROUND;dv.team=b.current_team+1;
    b.detpack=2;b.f_max_speed=280;b.f_think_time=100;command.clear();
    if(hatchMap){
        const auto* activeDoorKey=toggles+phase;
        gateTime::timing(activeDoorKey,phase==0?"zone1barriermm":phase==1?"zone2barriermm":"zone3barriermm",phase?"35":"30");
        gateTime::think(phase==0?"zone1startmm":phase==1?"zone2startmm":"zone3startmm",100,activeDoorKey);
    }else gateTime::think(phase==0?"gate_1_mm":phase==1?"cap1":"cap2",100);
    auto& order=packs[0];order=Pack{};
    auto& run=state[0];run=Move{};run.team=b.current_team;run.player=b.pEdict;run.last=b.f_think_time;
    run.spawn=b.last_spawn_time;run.stage=damLayout?phase:-1;
    float remaining=gateTime::clock.opening-b.f_think_time;
    breachRequests[0]={};
#include "gate_dispatch.inc"
    for(int k=0;k<12 && run.mode==Free;k++){
        run.last=b.f_think_time;
        planPack(&b,run);
        if(run.mode==Free)b.f_think_time=order.next+.01f;
    }
    check(run.mode==Plant && order.gate && currentOpening(order),"opening assignment takes priority with a verified retreat");
    const float depart=b.f_think_time;
    auto* activeDoor=order.gate;
    auto& geometry=activeDoor->v;
    auto mid=(geometry.absmin+geometry.absmax)*.5f;
    auto half=(geometry.absmax-geometry.absmin)*.5f;
    float setback=DotProduct(order.point-mid,order.outward)-std::fabs(DotProduct(half,order.outward));
    const bool secondDust=!hatchMap && !damLayout && phase==1;
    check(order.outward.z<0 ? setback>80.f : std::fabs(setback-40.f)<.1f,
          "leave 24 units behind the standing hull at a clear door, or stay below the drop hatch");
    Vector entrance,up;
    check(terrain(&b,wp(order.node),entrance,up) && packWalk(&b,order,entrance,order.point) &&
          packWalk(&b,order,order.point,entrance),"walk to and from gate at actual standing height");
    int mateTeam=b.current_team;
    b.current_team=1-mateTeam;
    Pack attack{};check(!planOpening(&b,attack),"no attack-side opening charge");
    b.current_team=mateTeam;
    geometry.velocity.z=65;
    check(!currentOpening(order),"movement cancels a stale assignment");
    geometry.velocity.z=0;
    auto stock=order;
#include "gate_passage.inc"
    if(damLayout && phase==1){
#include "turbines_run.inc"
    }
    if(!hatchMap){
        auto original=b;auto fields=dv;auto prior=run;
        const auto oldLife=lives[0];const auto oldView=look;
        const auto oldBrush=closedBrush;closedBrush=activeDoor;
        // sv_maxspeed is a ceiling, not the Demoman's ground speed.
        b.f_max_speed=1000;dv.maxspeed=280;
        Pack fastServer{};
        check(planOpening(&b,fastServer,activeDoor) && fastServer.travel>=stock.travel-.01f,
              "high server speed does not delay departure for the gate");
        const auto startTime=gateSetAt(stock.opening,stock.gateDelay);
        lives[0].key=vulpine::profiles::map.serial;lives[0].graph=vulpineGraphRevision;lives[0].cls=TFC_CLASS_DEMOMAN;
        for(float late:{.8f,1.5f}){
            // Simulate the last few player commands from the original
            // walk-away report. Facing still lags after the feet stop.
            order=stock;run=prior;dv=fields;b=original;
            command.clear();run.mode=Plant;run.limit=order.opening;
            b.current_wp=order.node;b.f_think_time=startTime+late;run.last=b.f_think_time;
            dv.v_angle.y=std::atan2(-order.outward.y,-order.outward.x)*57.29578f;
            check(gateFloor(&b,order.point+order.outward*14.f,dv.origin),"late stance on dry ground");
            dv.velocity=order.outward*(-45.f);
            auto process=[&](){return escapeDue(&b) || (damLayout?drive(&b):universal(&b));};
            check(process() && !run.held && settingAtGate(&b),"brake without abandoning the door");
            dv.velocity=Vector(0,0,0);b.f_think_time+=.04f;
            check(process() && !run.held && !b.f_move_speed && !b.f_side_speed,
                  "remain still during final alignment");
            b.f_think_time+=.10f;
            check(process() && run.held && command=="+det5" && order.fuse==5 &&
                  b.f_think_time+3.f<stock.opening,"a late arrival still starts a five-second set");
            command.clear();b.f_think_time+=.09f;
            check(process() && run.held && command.empty(),"one command per plant");
        }
        order=stock;run=prior;dv=fields;b=original;command.clear();
        b.f_think_time=stock.opening-3.1f;
        Pack tooLate{};
        check(!planOpening(&b,tooLate),"no new request without time to finish safely");
        b=original;lives[0]=oldLife;closedBrush=oldBrush;look=oldView;
    }
    if(secondDust){
        auto* otherExit=activeDoor==gates?gates+1:gates;
        Pack otherPlan{};
        check(planOpening(&b,otherPlan,otherExit) && otherPlan.gate==otherExit &&
              std::fabs(otherPlan.gateDelay-1.74f)<.001f,
              "both Dustbowl stage two exits budget the full lift");
        auto person=other;int maxPlayers=gpGlobals->maxClients;
        gpGlobals->maxClients=1;
        other=edict_t{};other.v.solid=SOLID_SLIDEBOX;other.v.health=100;
        for(auto* job:{&order,&otherPlan}){
            auto& door=job->gate->v;
            float centerX=(door.absmin.x+door.absmax.x)*.5f;
            check(std::fabs(door.absmin.y-job->point.y-40.f)<.1f && gateEscape(&b,*job,job->point) &&
                  std::fabs(job->point.x-centerX)<1,"centered placement with room at both doors");
            other.v.origin=Vector(centerX,272,-300);
            check(gateCrowded(&b,job->point),"opponent against the door can block a close stance");
            Pack alternative{};
            check(planOpening(&b,alternative,job->gate) && alternative.gate==job->gate &&
                  door.absmin.y-alternative.point.y>=40.f && !gateCrowded(&b,alternative.point) &&
                  (alternative.point-other.v.origin).Length2D()>=72,
                  "use an unobstructed flank or stand farther back on the same ramp");
            other.v.origin=job->point;
            check(gateCrowded(&b,job->point),"a player in the planting space still blocks it");
            // Check two rows from the low blast origin on the ramp.
            Vector src=job->point-Vector(0,0,33);
            for(float dx:{-64.f,0.f,64.f})for(float y:{272.f,328.f}){
                Vector target(centerX+dx,y,-300);
                float crossing=(door.absmin.y-src.y)/(target.y-src.y);
                float z=src.z+crossing*(target.z-src.z);
                // The outside rear samples are 128 units down the lane
                // and 64 units across from the new center.
                check(clear(src,target) && (target-src).Length()<144.f &&
                      z>door.absmin.z && z<door.absmin.z+(.5f-.1f)*150.f,
                      "the opening exposes both rows on Blue's side");
            }
        }
        gpGlobals->maxClients=maxPlayers;other=person;
        // Settle slightly uphill instead of snapping to the planned
        // origin. Include a missed think and an opponent behind the door.
        auto before=b;auto beforeView=dv;auto beforeRun=run;
        for(auto side:{stock,otherPlan})for(int hz:{10,25,60,100}){
            order=side;b=before;dv=beforeView;run=beforeRun;
            other=edict_t{};other.v.solid=SOLID_SLIDEBOX;other.v.health=100;other.v.team=1;
            other.v.origin=Vector(side.point.x,272,-300);gpGlobals->maxClients=1;
            b.enemy.ptr=&other;b.enemy.f_seenDistance=78;
            b.current_wp=-1;dv.v_angle.y=-90;dv.velocity=Vector(0,0,0);
            check(gateFloor(&b,side.point+side.outward*8.f,dv.origin) &&
                  !gateCrowded(&b,dv.origin),"space on the ramp outside the queued player's reach");
            run.mode=Plant;run.limit=side.opening;command.clear();
            const float setAt=side.opening-6.26f;
            for(int tick=0;tick<2*hz && !run.held;++tick){
                b.f_think_time=setAt-.62f+float(tick)/hz;
                if(b.f_think_time>=setAt && b.f_think_time<setAt+.145f)continue;
                b.enemy.f_lastSeen=b.f_think_time;run.last=b.f_think_time;
                check(packRun(&b,run) && !b.f_move_speed && !b.f_side_speed &&
                      settingAtGate(&b),"stay at a valid off-center stance while waiting");
                if(b.f_think_time<setAt)check(command.empty(),"do not set early");
            }
            check(command=="+det5" && order.fuse==5 && run.held &&
                  b.f_think_time<=setAt+.25f,"first tick after a brief pause still makes the set");
            command.clear();b.f_think_time+=.4f;
            check(escapeDue(&b) && run.held && command.empty(),"hold the same request through job arbitration");
        }
        b=before;dv=beforeView;run=beforeRun;order=stock;
        gpGlobals->maxClients=maxPlayers;other=person;
        Pack refused{};refused.declined=1;
        check(planOpening(&b,refused,activeDoor) && refused.gate==activeDoor &&
              geometry.absmin.y-refused.point.y>=56.f,
              "a refused set gets more room on the same ramp");
    }
    if(!hatchMap && !phase && damLayout){
        auto teammate=packs[1];auto teammateState=state[1];bool wasUsed=bots[1].is_used;
        packs[1]=order;state[1]=run;bots[1].is_used=true;
        Pack alternate{};
        check(planOpening(&b,alternate) && alternate.gate!=activeDoor,"second defender covers the other entrance");
        packs[1]=teammate;state[1]=teammateState;bots[1].is_used=wasUsed;
        auto person=other;int maxPlayers=gpGlobals->maxClients;
        gpGlobals->maxClients=1;
        other=edict_t{};other.v.solid=SOLID_SLIDEBOX;other.v.health=100;
        other.v.origin=order.point-order.outward*(setback+geometry.size.y+16.f);
        check(gateCrowded(&b,order.point)==(setback+geometry.size.y+16.f<74.5f),
              "test obstruction across the full thickness of the closed door");
        other.v.origin=order.point;
        dv.origin=order.point;run.mode=Plant;run.limit=order.opening;
        check(packRun(&b,run) && order.gate==activeDoor &&
              (order.point-other.v.origin).Length2D()>=72 && command.empty(),
              "occupied gate lane moves to an open flank before starting");
        order=stock;gpGlobals->maxClients=maxPlayers;other=person;
    }
    // The approach estimate advances the clock. The original BSP, graph,
    // and closed brush are still used by the placement and cover checks.
    dv.origin=order.point;b.current_wp=order.node;dv.velocity=Vector(0,0,0);
    run.mode=Plant;run.limit=order.opening;
    b.f_think_time=std::max(depart+order.travel,order.opening-9.f);
    auto savedView=dv.v_angle;
    if(order.outward.z==0){
        const float yaw=std::atan2(order.outward.y,order.outward.x)*57.29578f;
        if(secondDust){
            dv.v_angle.y=yaw;
            Pack opposite{};
            check(planOpening(&b,opposite,activeDoor==gates?gates+1:gates) && opposite.gate!=activeDoor,
                  "alternative ramp available during approach");
            for(const auto& exitPlan:{stock,opposite}){
                order=exitPlan;
                check(gateFloor(&b,order.point+order.outward*40.f,dv.origin) &&
                      packRun(&b,run) && b.f_move_speed< -100 && std::fabs(b.f_side_speed)<1 &&
                      DotProduct(look-dv.origin-dv.view_ofs,order.outward)>120,
                      "on either stage two ramp, back down the final step while facing away");
                check(gateFloor(&b,order.point-order.outward*23.5f,dv.origin) &&
                      packRun(&b,run) && !run.held && order.steady<0 && b.f_move_speed>0 &&
                      std::fabs(b.f_side_speed)<1 && command.empty(),
                      "step out from the former flush stance before starting the set");
            }
            order=stock;dv.origin=order.point;
        }
        dv.v_angle.y=yaw+180.f;
        check(packRun(&b,run) && !run.held && command.empty() &&
              DotProduct(look-dv.origin-dv.view_ofs,order.outward)>120,
              "turn away from the gate before settling");
        dv.v_angle.y=yaw;
    }
    const float lag=order.outward.z<0?std::sqrt(2.f*(geometry.absmax.z+36-order.point.z)/800.f)+.04f:
        secondDust?1.74f:thirdDust?.84f:
        damLayout && phase==1?460.f/389.f+.62f:damLayout && phase==2?.95f:.75f;
    for(int tick=0;tick<100 && !run.held;tick++){
        run.last=b.f_think_time;
        if(!packRun(&b,run))break;
        check(b.f_think_time>=order.opening-8.f+lag-.001f || command.empty(),
              "no long fuse issued during setup");
        if(!run.held)b.f_think_time+=.04f;
    }
    check(command=="+det5" && cmdArg.empty() && order.fuse==5 && gateEscape(&b,order,dv.origin),
          "five-second gate command with a verified path out of the blast");
    // Simulate the game from the observed command, independently of the planner.
    const float issued=b.f_think_time,appear=issued+3.f;
    const float expected=appear+5.f;
    command.clear();b.f_think_time=issued+.12f;
    check(escapeDue(&b) && run.held && command.empty() && order.step==HoldPack &&
          !b.f_move_speed && !b.f_side_speed,"no second command or departure during the set");
    if(secondDust){
        const float open=100.f+90.f; // cap1 manager at t=100 in this replay
        const float lifted=(expected-open-.10f)*150.f;
        check(lifted>=168.f+75.f && expected<=open+1.851f && order.fuse==5,
              "stage two allows half a second after travel even with a late manager frame");
    }
    if(thirdDust){
        // Trace through gate_5 to standing players on Blue's downhill
        // approach, with the manager starting the lift one frame late.
        auto* previousBrush=closedBrush;
        edict_t door=*activeDoor;
        const Vector src=order.point-Vector(0,0,33);
        const float elapsed=expected-190.f;
        for(float y:{-1232.f,-1264.f})for(float dx:{0.f,-36.f,36.f}){
            Vector blue;
            check(gateFloor(&b,Vector(-2048.f+dx,y,-120),blue),"find the actual floor behind the final gate");
            auto exposed=[&](float rise){
                Vector pad(1,1,1),travel(0,0,rise);
                door.v.absmin=geometry.absmin+travel-pad;
                door.v.absmax=geometry.absmax+travel+pad;
                closedBrush=&door;
                bool visible=clear(src,blue);
                closedBrush=previousBrush;
                return visible;
            };
            check(!exposed(0) && exposed((elapsed-.04f)*geometry.speed),
                  "the timed opening exposes both waiting rows before the full lift");
            if(y==-1232.f)check(!exposed(.25f*geometry.speed),"a quarter-second lift still screens the first row");
        }
        check(elapsed>=.84f-.001f && elapsed<=.881f,"wait half a second beyond the first clear shot on the final ramp");
    }
    check(expected>=order.opening+lag-.001f && expected<=order.opening+lag+.111f,
          "gate fuse aligned with the stage opening");
    std::cout<<"Opening "<<title<<" "<<phase+1<<" team "<<mateTeam<<" setback "<<setback
             <<" lead "<<remaining<<" fuse "<<order.fuse<<" offset "<<expected-order.opening<<std::endl;
    edict_t live{};live.v.origin=order.point-Vector(0,0,33);live.v.owner=b.pEdict;
    auto oldPack=packEnt;packEnt=nullptr;b.f_think_time=issued+2.94f;
    look=dv.origin+dv.view_ofs;
    check(packRun(&b,run) && !order.armed && run.held,"wait for planting to finish");
    if(order.outward.z==0)
        check(DotProduct(look-dv.origin-dv.view_ofs,order.outward)>120,
              "keep facing away during the set");
    packEnt=&live;b.detpack=0;b.f_think_time=appear+.01f;
    {
        auto oldBot=b;auto oldRun=run;auto oldOrder=order;auto oldEnt=dv;
        b.last_spawn_time+=1.f;run.mode=Free;run.held=0;
        check(escapeDue(&b) && order.live==&live && order.guard.mine(&b) &&
              std::fabs(order.until-expected)<.005f && run.mode==Plant && !run.held,
              "death between server placement and confirmation preserves the original fuse");
        b=oldBot;run=oldRun;order=oldOrder;dv=oldEnt;
    }
    check(!packRun(&b,run) && order.armed && std::fabs(order.until-expected)<.005f && order.live==&live && command=="detstop","confirmed opening pack");
    {
        auto oldBot=b;auto oldRun=run;auto oldOrder=order;auto oldEnt=dv;
        b.last_spawn_time+=1.f;
        check(escapeDue(&b) && order.guard.mine(&b) && order.leg==1 && !order.armed &&
              order.until==oldOrder.until && run.mode==Plant,"respawn at a live gate pack abandons the old return leg");
        b=oldBot;run=oldRun;order=oldOrder;dv=oldEnt;
    }
    check(prepareEscape(&b,run,order) && !order.armed,"immediate departure on a confirmed pack");
    if((order.point-order.gateEntry).Length()>32){
        b.current_wp=-1;
        check(packRun(&b,run) && (std::fabs(b.f_side_speed)+std::fabs(b.f_move_speed)>1),
              "leave via the dry return leg even if the nearest node is not usable");
    }
    packEnt=oldPack;
    b.f_think_time=expected;
    Pack late{};check(!planOpening(&b,late),"never plant an opening charge after the event");
    if(hatchMap)toggles[phase].v.solid=SOLID_NOT;
    testDoors=nullptr;exitCount=0;world.pStringBase=title;
    gpGlobals->frametime=savedFrame;
    dv.v_angle=savedView;order=Pack{};run=Move{};gateTime::clock=oldClock;
}
