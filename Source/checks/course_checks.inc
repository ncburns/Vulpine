// SPDX-License-Identifier: GPL-2.0-or-later
// Optional real-map integration fixtures. The BSP files stay outside the
// distribution. The loader receives arbitrary names in both passes.
static void course(const char *file,const char *label,int count,bool paired){
    resetName(label);
    bsp=readAll(file);
    const auto cache=root+"/"+label+".vnav";
    std::remove(cache.c_str());
    for(int pass=0;pass<2;++pass){
        int before=cached;
        VulpineMapStart();
        assert(cached==before+pass && VulpineAutomatic() && generated.switching &&
               generated.staged && int(generated.objectives.size())==count);
        assert(paired?int(sequence.size())==count:VulpineRelayStage()<0);
        assert(VulpineAttacker()==0 && currentPhase==0);
        pickupInfo::used=0;
        edict_t items[8]{},owner{};
        for(int t:{0,1,0})for(int i=0;i<count;++i){
            const auto& job=generated.objectives[i];
            assert(job.reachable && job.group==i+1);
            std::cout<<label<<" pass "<<pass<<" attacker "<<t<<" cap "<<i+1<<std::endl;
            if(paired){
                const auto& leg=sequence[i];
                assert(leg.item==i+1 && leg.alternate==10+i);
                const int id=t?leg.alternate:leg.item;
                assert(VulpineFlagStage(id)==i);
                auto& item=items[t*4+i];item.v.owner=&owner;
                item.v.origin=waypoints[job.flag].origin;
                item.v.solid=SOLID_TRIGGER;item.v.impulse=301+i;
                pickupInfo::read(&item,"item_tfgoal","goal_no",std::to_string(id).c_str());
                auto scan=[&](){vulpine::profiles::HandoffScan s;s.observe(&item,t);s.finish();};
                scan();
                // Knockback and crossing unrelated points cannot advance the course.
                item.v.origin=waypoints[generated.objectives.back().cap].origin;
                scan();VulpineScored(sequence[(i+1)%count].signal.c_str());
            }else{
                // Test both the scoring event and the no-event fallback.
                if(i && !pass && !sequence.empty())VulpineScored(sequence[i-1].signal.c_str());
                bool advanced=false;
                for(auto s:generated.starts)if(s.team==job.team && s.group==job.group){
                    VulpineSpawn(t,waypoints[s.index].origin);
                    if(currentPhase==i && VulpineAttacker()==t){advanced=true;break;}
                }
                assert(advanced);
            }
            assert(currentPhase==i && VulpineAttacker()==t && vulpine::profiles::available());
            assert(vulpine::profiles::map.destination(t)==job.cap && vulpine::profiles::map.home[t]==job.flag &&
                   vulpine::profiles::map.defend(1-t)==job.cap);
            route(job.flag,job.cap,t);
            int fromSpawn=0;
            for(auto s:generated.starts)if(s.team==job.team && s.group==job.group &&
                WaypointDistanceFromTo(s.index,job.flag,t)>=0){route(s.index,job.flag,t);++fromSpawn;}
            assert(fromSpawn);
            if(paired && !pass){
                const auto& leg=sequence[i];
                const auto& sig=t?leg.otherSignal:leg.signal;
                VulpineScored(sig.c_str());VulpineScored(sig.c_str());
                if(i+1<count)assert(currentPhase==i+1 && vulpine::profiles::available() &&
                    vulpine::profiles::map.defend(1-t)==generated.objectives[i+1].cap);
            }
        }
        pickupInfo::used=0;vulpine::profiles::waiting={};vulpine::profiles::carried[0]=vulpine::profiles::carried[1]={};
    }
    std::cout<<label<<" cached and fresh routes passed."<<std::endl;
}
