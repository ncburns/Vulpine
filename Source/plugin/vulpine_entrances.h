// SPDX-License-Identifier: GPL-2.0-or-later
// Included in vulpine::ai. A failed or occupied entrance never disables
// other pairs. Recheck the actual entity when a slot is reused.
struct PadPause {
    edict_t* unit=nullptr;
    int serial=0;
    unsigned level=0;
    float since=0,until=0;
};
inline PadPause padPauses[32]{};
inline void pauseEntrance(edict_t* e,float now,float delay){
    if(!e || e->free)return;
    auto* oldest=&padPauses[0];
    for(auto& p:padPauses){
        if(p.unit==e){oldest=&p;break;}
        if(p.until<oldest->until)oldest=&p;
    }
    *oldest={e,e->serialnumber,gateTime::level,now,now+delay};
}
inline bool friendlyEntrance(const bot_t* b,const edict_t* e){
    if(!e || e->free || !e->v.classname || e->v.health<=0 || e->v.flags&FL_KILLME ||
       e->v.effects&EF_NODRAW || e->v.iuser1!=W_FL_TFC_TELEPORTER_ENTRANCE ||
       std::strcmp(STRING(e->v.classname),"building_teleporter"))return false;
    int team=padTeam(e),us=b->current_team;
    if(us<0 || us>=MAX_TEAMS)return false;
    for(const auto& eng:bots){
        if(!eng.is_used || !eng.pEdict || eng.pEdict->free || eng.tpEntrance!=e ||
           eng.pEdict->v.playerclass!=TFC_CLASS_ENGINEER)continue;
        auto* out=eng.tpExit;
        if(!out || out==e || out->free || out->v.health<=0 || out->v.flags&FL_KILLME ||
           out->v.effects&EF_NODRAW || out->v.iuser1!=W_FL_TFC_TELEPORTER_EXIT ||
           !out->v.classname || std::strcmp(STRING(out->v.classname),"building_teleporter"))return false;
        if((team>=0 && team!=eng.current_team) ||
           (padTeam(out)>=0 && padTeam(out)!=eng.current_team))return false;
        team=eng.current_team;break;
    }
    return team>=0 && team<MAX_TEAMS && (team==us || (team_allies[us]&(1<<team)));
}
inline bool entranceBusy(const bot_t* b,const edict_t* e){
    const float t=b->f_think_time;
    for(const auto& p:padPauses)
        if(p.unit==e && p.level==gateTime::level && p.serial==e->serialnumber &&
           t>=p.since && t<p.until)return true;
    for(int i=1;i<=gpGlobals->maxClients;++i){
        auto* p=INDEXENT(i);
        if(!p || p==b->pEdict || p->free || p->v.health<=0 || p->v.deadflag!=DEAD_NO ||
           p->v.team<1 || p->v.team>MAX_TEAMS)continue;
        const Vector d=p->v.origin-e->v.origin;
        if(d.Length2D()<42 && std::fabs(d.z)<80)return true;
    }
    for(const auto& other:bots){
        if(&other==b || !other.is_used || other.current_team!=b->current_team ||
           !other.pEdict || other.pEdict->free || other.pEdict->v.health<=0 ||
           other.pEdict->v.deadflag!=DEAD_NO || other.bot_has_flag)continue;
        int k=BufferedJobIndex(&other,JOB_USE_TELEPORT);
        if(k<0)continue;
        const auto& j=other.job[k];
        if(j.object==e && j.padSerial==e->serialnumber && j.phase<3 &&
           (other.currentJob==k || (t>=j.f_bufferedTime && t-j.f_bufferedTime<1.25f)))return true;
    }
    return false;
}
struct EntranceChoice {
    edict_t* pad=nullptr;
    int via=-1,goal=-1;
    float cost=1e9f;
};
inline void rememberChoice(job_struct& job,const EntranceChoice& found){
    job.object=found.pad;job.padSerial=found.pad->serialnumber;
    job.phase=0;job.phase_timer=0;job.waypoint=found.via;job.waypointTwo=found.goal;
}
inline EntranceChoice chooseEntrance(const bot_t* b,int goal,bool discover,const edict_t* skip=nullptr){
    EntranceChoice best;
    const int team=b->current_team,from=b->current_wp;
    if(!indexOK(from) || team<0 || team>=MAX_TEAMS || b->bot_has_flag ||
       b->pEdict->v.playerclass==TFC_CLASS_SPY || b->enemy.ptr || b->nadePrimed ||
       (b->pEdict->v.playerclass==TFC_CLASS_ENGINEER && (tending(b)||buildingHere(b))))return best;
    int direct=indexOK(goal)?WaypointDistanceFromTo(from,goal,team):-1;
    auto consider=[&](edict_t* e,int via,int exit){
        if(!indexOK(via) || !route(from,via,team))return;
        int distance=WaypointDistanceFromTo(from,via,team);
        if(distance<0)return;
        if(exit>=0){
            if(direct<1500 || !route(exit,goal,team) || !WaypointAvailable(exit,team))return;
            int after=WaypointDistanceFromTo(exit,goal,team);
            if(after<0 || distance+after>=direct-1200)return;
            distance+=after;
        }
        // Mix equally good routes without changing a job already underway.
        const unsigned key=unsigned(b-bots)*31u+unsigned(via)*17u+unsigned(e->serialnumber);
        float cost=distance+float((key^(key>>3))%62);
        if(cost<best.cost)best={e,via,exit>=0?goal:-1,cost};
    };
    for(const auto& pair:b->telePair){
        auto* e=pair.entrance;
        if(!e || e==skip || pair.serial!=e->serialnumber || !indexOK(pair.exitWP) ||
           !friendlyEntrance(b,e) || entranceBusy(b,e))continue;
        consider(e,pair.entranceWP,pair.exitWP);
    }
    if(!discover || !g_engfuncs.pfnFindEntityByString)return best;
    edict_t* e=nullptr;
    while((e=FIND_ENTITY_BY_CLASSNAME(e,"building_teleporter")) && !FNullEnt(e)){
        if(e==skip || (e->v.origin-b->pEdict->v.origin).Length()>600 ||
           !friendlyEntrance(b,e) || entranceBusy(b,e))continue;
        bool known=false;
        for(const auto& pair:b->telePair)
            if(pair.entrance==e && pair.serial==e->serialnumber && indexOK(pair.exitWP))known=true;
        if(known || !BotCanSeeOrigin(b,e->v.origin+Vector(0,0,8)))continue;
        consider(e,WaypointFindNearest_E(e,500.f,team),-1);
    }
    return best;
}
