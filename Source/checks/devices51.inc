// Modified for FoXBot FG5.6 Universal on 2026-12-19. See the accompanying change notes.
// FG5.1, 2026-12-19. Inject a full inventory and model an acknowledgement,
// an unconfirmed attempt, and a real subsequent device for the same player.
            check(indexOK(end) && indexOK(nextDepot(&b)),"select a connected supply and teleport destination");
            b.current_wp=start;
            if(tm){
                check(guardGun(&b) && !queueDevice(&b,true),"no optional construction on gate duty");
            }else{
            // A real refill leaves a buffered ammo job and a five-second
            // wrench preference. A stale enemy pointer must not strand it.
            edict_t distant{};
            auto previousEnemy=b.enemy;
            b.enemy.ptr=&distant;b.enemy.f_lastSeen=b.f_think_time-7.f;b.enemy.f_seenDistance=120;
            waves[0]={};b.m_rgAmmo[3]=70;b.jobType[0]=JOB_NONE;
            observeWave(&b);b.f_think_time+=3;
            check(upkeep(&b) && b.jobType[0]==JOB_GET_AMMO && !queueDevice(&b,true),
                  "after the last upgrade, take a bag before queuing construction");
            b.jobType[1]=JOB_GET_AMMO;b.job[1]=b.job[0];b.jobType[0]=JOB_NONE;
            b.m_rgAmmo[3]=150;b.f_think_time+=.1f;observeWave(&b);
            check(waves[0].backUntil>b.f_think_time && queueDevice(&b,true),
                  "spend a usable partial refill despite stale enemy, ammo, and wrench jobs");
            job_struct wrench{};wrench.object=b.sentry_edict;
            check(devicePriority(&b,b.job[0],true)>servicePriority(&b,wrench),
                  "teleporter ahead of routine wrenching");
            auto hp=b.sentry_edict->v.health;b.sentry_edict->v.health-=15;
            check(servicePriority(&b,wrench)>devicePriority(&b,b.job[0],true),
                  "actual damage interrupts outbound trip");
            b.sentry_edict->v.health=hp;b.enemy=previousEnemy;b.jobType[1]=JOB_NONE;
            check(b.jobType[0]==JOB_BUILD_TELEPORT,"linked teleporter gets priority");
            edict_t units[3]{};
            for(int k=0;k<(tm?2:3);++k){
                b.m_rgAmmo[3]=200;b.f_think_time+=1;
                if(k>0)check(queueDevice(&b,true),"queue next device");
                job_struct& dev=b.job[0];
                bool tele=k<2;
                check(b.jobType[0]==(tele?JOB_BUILD_TELEPORT:JOB_BUILD_DISPENSER),"device order");
                check(devicePriority(&b,dev,tele)>680,"secondary build above elective upgrades");
                b.current_wp=dev.waypoint;v.origin=wp(b.current_wp);v.velocity=Vector(0,0,0);
                v.flags=FL_ONGROUND;v.button=0;b.f_think_time+=1;
                command.clear();builds[0]={};forwardDir=Vector(1,0,0);
                for(int n=0;dev.phase==0 && n<96;n++){
                    check(placeDevice(&b,dev,tele)==JOB_UNDERWAY,"move toward device position");
                    if(dev.phase>0)break;
                    v.origin=v.origin+Vector(b.f_move_speed,-b.f_side_speed,0)*.04f;
                    forwardDir=(look-v.origin-v.view_ofs).Normalize();b.f_think_time+=.04f;
                }
                check(dev.phase==1 && command=="build" && cmdArg==(k==0?"4":k==1?"5":"1"),
                      "correct device build command");
                command.clear();b.f_think_time+=.16f;b.m_rgAmmo[3]=tele?75:100;
                check(devicePriority(&b,dev,tele)==PRIORITY_MAXIMUM &&
                      placeDevice(&b,dev,tele)==JOB_UNDERWAY && dev.phase==2 && command.empty(),"pause after metal debit");
                auto& part=units[k];part.v.origin=dev.origin-Vector(0,0,25);
                part.v.owner=b.pEdict;part.v.team=tm+1;part.v.health=100;
                if(tele)teleEnt=&part;else dispEnt=&part;
                b.f_think_time+=5.2f;
                check(placeDevice(&b,dev,tele)==JOB_TERMINATED &&
                   (k==0?b.tpEntrance:k==1?b.tpExit:b.dispenser_edict)==&part,"record only the expected device");
                b.jobType[0]=JOB_NONE;teleEnt=dispEnt=nullptr;
            }
            check((tm || b.has_dispenser) && b.tpEntrance && b.tpExit,"device chain complete");
            }
#include "paddust52.inc"
