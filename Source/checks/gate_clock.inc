// SPDX-License-Identifier: GPL-2.0-or-later
{
    using namespace gateTime;
    beginMap("dustbowl");
    edict_t lift{};
    const float oldFrame=gpGlobals->frametime;
    gpGlobals->frametime=0;
    lift.v.size.z=160;lift.v.speed=150;
    for(int stage=0;stage<3;stage++){
        start(stage,90.f);
        const float delay=vulpine::ai::gateLag(stage,lift);
        const float setAt=vulpine::ai::gateSetAt(90.f,delay);
        const float expected=stage==1?83.74f:stage==2?82.80f:82.75f;
        check(std::fabs(setAt-expected)<.001f,"target server time for a three-second set plus five-second fuse");
        for(int hz:{10,20,25,30,40,60,100})for(float offset:{0.f,.007f,.013f,.052f}){
            float cmd=offset+std::ceil((setAt-offset)*hz)/hz;
            float blast=cmd+3.f+5.f;
            check(blast>=90.f+delay-.001f && blast<=90.f+delay+1.f/hz+.001f,
                  "one five-second start on or just after the target server tick");
            if(stage==1)check((blast-90.f-.5f-1.f/hz)*150.f>=168.f,
                              "allow both ramps to lift before the explosion");
        }
    }
    for(int hz:{10,20,25,30,40,60,100}){
        gpGlobals->frametime=1.f/hz;
        const float finalGate=vulpine::ai::gateLag(2,lift);
        check(std::fabs(finalGate-.80f-1.f/hz)<.001f &&
              std::fabs(vulpine::ai::gateLag(1,lift)-1.74f)<.001f && vulpine::ai::gateLag(0,lift)==.75f,
              "hold for the front row only at the final Dustbowl gate");
        for(float offset:{0.f,.007f,.013f,.052f}){
            const float at=vulpine::ai::gateSetAt(90.f,finalGate);
            const float command=offset+std::ceil((at-offset)*hz)/hz;
            const float afterClear=command+3.f+5.f-(90.f+.30f+1.f/hz);
            check(afterClear>=.499f && afterClear<=.501f+1.f/hz,
                  "half a second after initial clearance within one server tick");
        }
    }
    gpGlobals->frametime=0;
    lift.v.speed=120;
    check(std::fabs(vulpine::ai::gateLag(2,lift)-.875f)<.001f,"preserve the half-second hold on a slower final ramp");
    check(std::fabs(vulpine::ai::gateLag(1,lift)-2.02f)<.001f,"allow for a slower lift");
    lift.v.size.z=136;
    check(std::fabs(vulpine::ai::gateLag(1,lift)-1.82f)<.001f,"use unpadded door height");
    lift.v.size.z=0;lift.v.speed=0;
    check(std::fabs(vulpine::ai::gateLag(1,lift)-1.74f)<.001f,"stock defaults for missing brush fields");
    check(std::fabs(vulpine::ai::gateLag(2,lift)-.80f)<.001f,"stock final gate speed fallback");
    gpGlobals->frametime=oldFrame;
    beginMap(VULPINE_DAM_MAP);
    lift.v.size.z=448.f;lift.v.speed=389.f;
    const float turbines=vulpine::ai::gateLag(1,lift);
    check(std::fabs(turbines-(460.f/389.f+.62f))<.001f &&
          vulpine::ai::gateLag(0,lift)==.75f && vulpine::ai::gateLag(2,lift)==.95f,
          "use separate Intake, Turbines, and Spillway delays");
    lift.v.speed=350.f;
    check(vulpine::ai::gateLag(1,lift)>turbines,"Turbines responds to the live lift speed");
    int manager=0;
    beginMap("custom");
    lift.v.movedir=Vector(0,0,1);lift.v.size.z=144;lift.v.speed=180;
    check(std::fabs(vulpine::ai::gateLag(-1,lift)-1.42f)<.001f,"custom gate uses its own travel time");
    lift.v.movedir=Vector(0,1,0);
    check(vulpine::ai::gateLag(-1,lift)==.75f,"sideways door is not a lift");
    timing(&manager,"10_second_warning","32.5");
    think("count",4,&manager);
    think("count",21,&manager);
    check(!ready(-1,36.49f) && ready(-1,36.5f),"use actual map delay and ignore repeated thinks");
    int numbered=0, shared=0;
    beginMap("custom_exit");
    timing(&manager,"courtyard_shutter","46.25");
    timing(&manager,"30_second_warning","16.25");
    timing(&manager,"service","120");
    timing(&shared,"loading_dock","46.25");
    think("openers",5,&manager);
    check(!ready(-1,41.24f) && ready(-1,41.25f) && scheduledDoor("courtyard_shutter") &&
          !scheduledDoor("service") && !scheduledDoor("loading_dock"),
          "only match exits on the active release, even without gate in the name");
    beginMap("countdown");
    timing(&shared,"countdown30","0");
    timing(&shared,"countdown10","20");
    timing(&shared,"countdown0","30.5");
    think("openers",90,&shared);
    check(gateTime::clock.opening==120.5f && !scheduledDoor("courtyard_shutter"),
          "prefer exact opening to rounded cues and reset exit bindings on map change");
    auto gravityHook=g_engfuncs.pfnCVarGetFloat;
    gpGlobals->frametime=.04f;
    edict_t hatch{};
    hatch.v.absmax.z=272.f;
    const Vector landing(-864,686,-272);
    g_engfuncs.pfnCVarGetFloat=[](const char*)->float{return 400.f;};
    check(std::fabs(vulpine::ai::dropGateLag(hatch,landing,.75f)-(std::sqrt(2.9f)+.04f))<.001f,
          "a low gravity server has a longer drop");
    g_engfuncs.pfnCVarGetFloat=[](const char*)->float{return 1000.f;};
    check(std::fabs(vulpine::ai::dropGateLag(hatch,landing,.75f)-(std::sqrt(1.16f)+.04f))<.001f &&
          vulpine::ai::dropGateLag(hatch,Vector(0,0,150),.75f)==.75f,"shallow hatches keep the normal delay");
    g_engfuncs.pfnCVarGetFloat=gravityHook;
    gpGlobals->frametime=oldFrame;
    beginMap("unseen");
    timing(&numbered,"zone4barriermm","1.0");
    timing(&numbered,"zone4barriermm","42.25");
    timing(&shared,"countdown10","20.0");
    think("zone4startmm",100,&numbered);
    think("countdownmm",112,&shared);
    think("zone4startmm",132,&numbered);
    check(gateTime::clock.stage==3 && gateTime::clock.zone &&
          gateTime::clock.opening==142.25f && !ready(3,132) && ready(3,132.25f) &&
          zoneIndex("zone4barriermm","barrier")==-1,
          "match the active barrier on an unfamiliar map and ignore resets and late announcements");
    beginMap("dustbowl");
    check(!ready(0,25),"joining during setup does not force an early turn");
    think("gate_1_mm",1);
    message("#dustbowl_90_secs",6);
    message("#dustbowl_sixty_seconds_left",15);
    message("#dustbowl_10_secs (chat)",19);
    check(!ready(0,80.9f) && ready(0,81),"ignore unrelated messages");
    think("cap1",120);
    message("#dustbowl_30_secs",165);
    check(!ready(1,184.99f) && ready(1,185) && !ready(2,185),"native correction and objective isolation");
    message("#dustbowl_10_secs",182);
    check(ready(1,182),"ten-second game cue fires without a frame of extra delay");
    beginMap("copper");
    message("#warpath_30_secs",17);
    check(!ready(-1,36.99f) && ready(-1,37),"Copper message fallback without a manager");
    beginMap("dustbowl");message("#dustbowl_gates_open",142);
    check(ready(0,142),"late build after a gate opened");
    beginMap("2fort");check(ready(-1,0),"clear clock between maps");
}
