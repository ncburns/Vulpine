// Modified for FoXBot FG5.6 Universal on 2026-12-19. See the accompanying change notes.
// FG5.2. Progress through engine-reported level and inventory changes.
// Keep this state local so the following device tests start with a full gun.
{
    const auto saved=b;const auto savedWave=waves[0];const auto oldSupply=supply[0];
    const auto oldCondition=condition[0];const auto oldBase=world.pStringBase;
    const auto oldGun=*b.sentry_edict;
    const char fgNames[]="floodgate_b3\0models/sentry1.mdl\0models/sentry2.mdl\0models/sentry3.mdl";
    const char dbNames[]="dustbowl\0models/sentry1.mdl\0models/sentry2.mdl\0models/sentry3.mdl";
    const bool local=enabled();
    world.pStringBase=local?fgNames:dbNames;
    const int first=local?13:9;
    auto& gv=b.sentry_edict->v;
    gv.health=gv.max_health=100;gv.model=first;
    b.currentJob=0; b.jobType[0]=JOB_NONE;
    b.m_rgAmmo[3]=200;
    check(upgrading(&b) && !queuePad(&b) && !queueDevice(&b,true),"no secondary work with full metal but level one");
    for(int level=1;level<=2;level++){
        gv.model=first+(level-1)*int(sizeof("models/sentry1.mdl"));gv.modelindex=level;
        b.f_think_time+=.1f; b.m_rgAmmo[3]=70;b.jobType[0]=JOB_NONE;
        observeWave(&b);
        check(upgrading(&b) && needsMetal(&b) && upkeep(&b) && b.jobType[0]==JOB_GET_AMMO,
              "immediate upgrade supply run");
        const auto supplyTask=b.job[0];
        gv.health=81;
        b.f_think_time+=.08f;observeWave(&b);
        check(urgentRepair(&b),"short emergency patch allowed");
        b.f_think_time+=1.15f;observeWave(&b);
        job_struct stale{};stale.object=b.sentry_edict;
        check(needsMetal(&b) && !urgentRepair(&b) && servicePriority(&b,stale)==INT_MIN &&
            wrench(&b,stale)==JOB_TERMINATED && upkeep(&b) && b.jobType[0]==JOB_GET_AMMO,
            "unfinished damaged gun cannot consume every frame");
        gv.health=100;observeWave(&b);
        check(assess_JobGetAmmo(&b,supplyTask)>785,"metal before unrelated work");
        b.m_rgAmmo[3]=129;b.f_think_time+=.1f;observeWave(&b);
        check(needsMetal(&b) && assess_JobGetAmmo(&b,supplyTask)>785,"stay for another pickup if still short");
        b.m_rgAmmo[3]=130;b.f_think_time+=.1f;observeWave(&b);
        check(!needsMetal(&b) && assess_JobGetAmmo(&b,supplyTask)==PRIORITY_NONE,"return on exact upgrade budget");
        b.jobType[0]=JOB_NONE;
        check(upkeep(&b) && b.jobType[0]==JOB_MAINTAIN_OBJECT && own(&b,b.job[0]) &&
              assess_JobMaintainObject(&b,b.job[0])>785,"own wrench prioritized over routine work");
        b.m_rgAmmo[3]=200;b.f_think_time+=7;observeWave(&b);
        check(!queuePad(&b) && !queueDevice(&b,true),"do not spend upgrade metal on devices");
    }
    gv.model=first+2*int(sizeof("models/sentry1.mdl"));gv.modelindex=3;
    check(!upgrading(&b),"observe actual level three");
    if(gateDuty(&b)){
        check(guardGun(&b) && !savingForPad(&b) && !queuePad(&b),"hold healthy opening SG");
        b.m_rgAmmo[3]=149;b.jobType[0]=JOB_NONE;b.f_think_time+=8;
        check(needsMetal(&b) && upkeep(&b) && b.jobType[0]==JOB_GET_AMMO &&
              assess_JobGetAmmo(&b,b.job[0])>790,"quiet gate duty refills a partial reserve");
        b.f_think_time+=.25f;b.m_rgAmmo[3]=200;observeWave(&b);
        b.jobType[0]=JOB_NONE;upkeep(&b);
        check(!needsMetal(&b) && b.jobType[0]==JOB_MAINTAIN_OBJECT && own(&b,b.job[0]) &&
              servicePriority(&b,b.job[0])>785,"return immediately to healthy L3 gun after pickup");
        auto savedGun=weapon_defs[TF_WEAPON_RPG];
        weapon_defs[TF_WEAPON_RPG].iId=TF_WEAPON_RPG;weapon_defs[TF_WEAPON_RPG].iAmmo1=7;
        b.f_think_time+=6;b.m_rgAmmo[7]=2;observeWave(&b);b.jobType[0]=JOB_NONE;
        check(!needsMetal(&b) && needsSupplies(&b) && upkeep(&b) && b.jobType[0]==JOB_GET_AMMO,
              "gate guard seeks low rocket reserve even at full metal");
        b.m_rgAmmo[7]=25;b.f_think_time+=.2f;observeWave(&b);
        check(!needsSupplies(&b),"return to gun when ammo is replenished");
        weapon_defs[TF_WEAPON_RPG]=savedGun;
    }else if(latePad(&b))check(!savingForPad(&b) && guardGun(&b),"no outgoing pad trip while live");
    else if(b.current_team==1){
        b.m_rgAmmo[3]=70;waves[0].quietAt=b.f_think_time-.01f;
        waves[0].backUntil=b.f_think_time+5;b.jobType[0]=JOB_NONE;
        check(needsMetal(&b) && savingForPad(&b) && upkeep(&b) && b.jobType[0]==JOB_GET_AMMO &&
              assess_JobGetAmmo(&b,b.job[0])>770,"after upgrading, collect enough for the pad during a lull");
        b.m_rgAmmo[3]=100;
        check(!savingForPad(&b) && !needsMetal(&b),"exact dispenser budget releases restock");
    }
    *b.sentry_edict=oldGun;b=saved;waves[0]=savedWave;supply[0]=oldSupply;
    condition[0]=oldCondition;world.pStringBase=oldBase;
}
