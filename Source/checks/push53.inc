// Physical door state and B3 shared clock, simulated player inputs.
{
    int start=stage;
    setup(TFC_CLASS_SOLDIER,start,0);
    std::string names=std::string(VULPINE_DAM_MAP,damEntityOffset)+tracks[stage%2].door;
    world.pStringBase=names.c_str();door=edict_t{};pressureClock={};
    door.v.targetname=damEntityOffset;door.v.absmin.z=tracks[stage%2].openZ-1;
    b.f_think_time=1259.9f;
    check(!attackWindow(&b,stage) && !advanceBlue(&b),"no push before actual trigger");
    if(stage!=2){
        std::string wrong=std::string(VULPINE_DAM_MAP,damEntityOffset)+tracks[1-stage].door;
        world.pStringBase=wrong.c_str();door.v.absmin.z+=12;b.f_think_time+=.2f;
        check(!attackWindow(&b,stage),"other door does not trigger");
        world.pStringBase=names.c_str();
    }
    for(int cls:{TFC_CLASS_SOLDIER,TFC_CLASS_MEDIC,TFC_CLASS_SCOUT,TFC_CLASS_PYRO,TFC_CLASS_HWGUY,
                 TFC_CLASS_ENGINEER,TFC_CLASS_DEMOMAN,TFC_CLASS_SNIPER,TFC_CLASS_SPY}){
        setup(cls,start,0);b.f_think_time=stage==0?421.f:stage==1?901.f:1260.f;
        b.jobType[0]=JOB_ROAM;
        int calls=navCalls;
        check(attackWindow(&b,stage) && advanceBlue(&b) && b.goto_wp==stage+3 && navCalls>calls,
            "each Blue class advances on trigger");
        b.current_team=1;check(!advanceBlue(&b),"no Red push");b.current_team=0;
        b.bot_has_flag=true;check(!advanceBlue(&b),"carrier keeps run");b.bot_has_flag=false;
        b.jobType[0]=JOB_AVOID_AREA_DAMAGE;check(!advanceBlue(&b),"safety");
        b.jobType[0]=JOB_PICKUP_FLAG;check(!advanceBlue(&b),"drop stays live");
    }
    if(stage==2){b.f_think_time=1560;check(!attackWindow(&b,2),"stop at timeout");}
    setup(TFC_CLASS_SPY,approachPad(stage+3),0);
    flag=edict_t{};flag.v.impulse=stage+300;flag.v.origin=wp(stage+3)-Vector(0,0,24);
    b.jobType[0]=JOB_PICKUP_FLAG;auto& j=b.job[0];j.object=&flag;j.origin=flag.v.origin;j.waypoint=stage+3;
    j.f_bufferedTime=b.f_think_time;
    flag.v.solid=SOLID_TRIGGER;
    check(assess_JobPickUpFlag(&b,j)==PRIORITY_NONE,"unassigned Spy leaves retrieval to the runner");
    observeStand(&flag,stage,b.f_think_time);
    check(recoveryOwner(&b),"visible Spy assigned to loose flag");
    check(spyPickup(&b,j) && spyFinish(&b) && assess_JobPickUpFlag(&b,j)>=780,"Spy prefers quick capture");
    b.disguise_state=DISGUISE_COMPLETE;
    v.button=IN_ATTACK|IN_ATTACK2;guardSpyInput(&b);
    check(!(v.button&(IN_ATTACK|IN_ATTACK2)),"quiet approach");
    flag.v.owner=&other;duty=FlagDuty{};check(!spyPickup(&b,j),"already taken");
    b.bot_has_flag=true;check(spyFinish(&b) && holdSpyFire(&b),"Spy carrier cap finish");
    b.bot_has_flag=false;b.jobType[0]=JOB_NONE;
    other.v.origin=v.origin+Vector(120,0,28);other.v.team=2;other.v.health=95;
    forwardDir=Vector(1,0,0);b.enemy.ptr=&other;b.enemy.f_lastSeen=b.f_think_time;
    b.disguise_state=DISGUISE_NONE;
    for(int g:{PrimaryGrenade,SecondaryGrenade}){
        b.grenades[g]=1;check(holdSpyFire(&b),"save guns until both grenade types spent");b.grenades[g]=0;
    }
    flat=true;check(!holdSpyFire(&b),"clear close chance after grenades");flat=false;
    b.f_think_time+=.45f;check(holdSpyFire(&b),"stale threat");
    door=edict_t{};pressureClock={};world.pStringBase=VULPINE_DAM_MAP "\0models/sentry3.mdl";
    std::cout<<"B3 stage "<<stage+1<<" nine Blue roles, push boundaries and Spy finish passed."<<std::endl;
}
