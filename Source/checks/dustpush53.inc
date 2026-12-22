// SPDX-License-Identifier: GPL-2.0-or-later
// Simulated entity states from the two Dustbowl alternate routes.
{
    auto old=world.pStringBase;
    std::string text=std::string("dustbowl",9)+tracks[stage%2].door;
    world.pStringBase=text.c_str();pressureClock={};
    edict_t walls[4]{};toggles=walls;toggleCount=stage==0?4:1;
    for(auto& e:walls){e.v.targetname=9;e.v.solid=SOLID_BSP;}
    walls[2].v.spawnflags=walls[3].v.spawnflags=1;
    auto begin=[&](int cls){
        reset(0,cls,home);b.current_team=0;b.pEdict->v.team=1;b.currentJob=0;
        state[0]={};b.jobType[0]=JOB_ROAM;b.f_think_time=1259.95f;
        b.f_max_speed=300;b.pEdict->v.flags=FL_ONGROUND;
    };
    begin(TFC_CLASS_SOLDIER);
    check(pushStage(&b)==stage && !attackWindow(&b,stage) && !advanceBlue(&b),"Dustbowl closed");
    if(stage<2){
        walls[0].v.solid=SOLID_NOT;
        check(!tunnelOpen(stage),"still visible");
        walls[0].v.effects=EF_NODRAW;
        if(!stage)check(!tunnelOpen(0),"both halves must clear");
        walls[1].v.solid=SOLID_NOT;walls[1].v.effects=EF_NODRAW;
        check(tunnelOpen(stage) && !tunnelOpen(1-stage),"only intended tunnel");
    }
    for(int cls:{TFC_CLASS_SOLDIER,TFC_CLASS_MEDIC,TFC_CLASS_SCOUT,TFC_CLASS_PYRO,TFC_CLASS_HWGUY,
                 TFC_CLASS_ENGINEER,TFC_CLASS_DEMOMAN,TFC_CLASS_SNIPER,TFC_CLASS_SPY}){
        begin(cls);b.f_think_time=stage==0?404.f:stage==1?874.f:1260.f;
        int calls=navCalls;
        check(attackWindow(&b,stage) && advanceBlue(&b) && b.goto_wp==cap && navCalls>calls,"Dustbowl push");
        if(cls==TFC_CLASS_ENGINEER){
            for(int job:{JOB_BUILD_TELEPORT,JOB_BUILD_DISPENSER}){
                b.jobType[0]=job;b.job[0].waypoint=-1;b.job[0].phase=0;
                check(!advanceBlue(&b),"attack order must not hijack the route to a build site");
            }
            b.jobType[0]=JOB_ROAM;
        }
        b.bot_has_flag=true;check(!advanceBlue(&b),"keep run");b.bot_has_flag=false;
        b.current_team=1;check(!advanceBlue(&b),"defenders unaffected");b.current_team=0;
        b.jobType[0]=JOB_AVOID_AREA_DAMAGE;check(!advanceBlue(&b),"avoid harm first");
    }
    if(stage==2){b.f_think_time=1560.f;check(!attackWindow(&b,stage),"push ends with clock");}
    world.pStringBase=old;toggles=nullptr;pressureClock={};
    std::cout<<"Dustbowl push "<<stage+1<<" all 9 classes"<<std::endl;
}
