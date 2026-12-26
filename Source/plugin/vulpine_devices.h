// Modified for Vulpine on 2026-12-19.
// SPDX-License-Identifier: GPL-2.0-or-later
// Secondary work on original graphs.
// Gun repair, a live build and a flag always have right of way.
inline int nextDepot(const bot_t* b){
    if(!liveGun(b))return -1;
    const int team=b->current_team;
    const auto& skip=reviews[b-bots];
    const int back=approachSite(b,b->sentryWaypoint);
    if(!indexOK(back))return -1;
    int choice=-1;float best=1e7f;
    for(int i=0;i<num_waypoints;i++){
        if(!normal(i) || !vulpine::profiles::usable(i,team))continue;
        if(i==skip.avoid && skip.until>b->f_think_time && skip.until<=b->f_think_time+22)continue;
        const Vector diff=waypoints[i].origin-b->sentry_edict->v.origin;
        const float range=diff.Length2D();
        if(range<144 || range>530 || std::fabs(diff.z)>62)continue;
        const int d=WaypointDistanceFromTo(b->current_wp,i,team);
        const float score=d+.8f*range;
        if(d<0 || score>=best || !route(b->current_wp,i,team) ||
           !floorAt(b,waypoints[i].origin) || !route(i,back,team))continue;
        choice=i;best=score;
    }
    return choice;
}
// The attacking spawn moves with the objective. Give its Engineer a
// chance to connect the new spawn before committing to a field gun.
inline bool attackLink(const bot_t* b){
    return vulpine::profiles::active(b) && vulpine::profiles::map.staged && vulpine::profiles::map.attacker==b->current_team &&
        (vulpine::profiles::map.kind==vulpine::profiles::Assault || vulpine::profiles::map.kind==vulpine::profiles::Shared) && fieldBuilder(b);
}
inline bool livePad(const edict_t* e){
    return e && !e->free && !(e->v.flags&FL_KILLME);
}
// Leave both pointers for the removal callback. A pad with an active
// script tag stays up, including an exit whose entrance was destroyed.
inline bool retireUnavailablePads(bot_t* b){
    bool retiring=false;
    if(indexOK(b->tpEntranceWP) && livePad(b->tpEntrance) && (!WaypointAvailable(b->tpEntranceWP,b->current_team) ||
       (vulpine::profiles::onward() && !VulpinePost(b->tpEntranceWP,b->current_team)))){
        FakeClientCommand(b->pEdict,"detentryteleporter",nullptr,nullptr);
        retiring=true;
    }
    if(indexOK(b->tpExitWP) && livePad(b->tpExit) && (!WaypointAvailable(b->tpExitWP,b->current_team) ||
       (vulpine::profiles::onward() && !VulpinePost(b->tpExitWP,b->current_team)))){
        FakeClientCommand(b->pEdict,"detexitteleporter",nullptr,nullptr);
        retiring=true;
    }
    return retiring;
}
inline bool queueDevice(bot_t* b,bool allowTele){
    if(!deviceJobs(b) || b->nadePrimed || metal(b)<100 ||
       urgentRepair(b) || !indexOK(b->current_wp) ||
       BufferedJobIndex(b,JOB_BUILD_SENTRY)>=0 || BufferedJobIndex(b,JOB_BUILD_TELEPORT)>=0 ||
       BufferedJobIndex(b,JOB_BUILD_DISPENSER)>=0)return false;
    const bool gun=liveGun(b);
    if(!gun && (!allowTele || b->has_sentry || !attackLink(b)))return false;
    const float t=b->f_think_time;
    const auto& w=waves[b-bots];
    // A nearby threat still wins. An old enemy pointer, a partial refill,
    // or a queued top-up must not keep an attacker on a healthy L3 gun.
    const bool field=fieldBuilder(b);
    if(field){
        if((immediateThreat(b) && b->enemy.f_lastSeen+.75f>t) || b->f_injured_time+.6f>t ||
           BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0)return false;
    }else if((immediateThreat(b) && b->enemy.f_lastSeen+.75f>t) ||
             (needsSupplies(b) && BufferedJobIndex(b,JOB_GET_AMMO)>=0))return false;
    if(gun && w.gun==b->sentry_edict && (w.quietAt>t || (!field && !VulpineAutomatic() && w.backUntil>t)))return false;
    if(upgrading(b) || damaged(b))return false;
    // Allow a local depot even during gate duty. Distant errands wait
    // until the opening gun has fallen. Repair always preempts setup.
    if(gun && !b->has_dispenser && vulpine::profiles::active(b)){
        const int id=nextDepot(b);
        if(indexOK(id)){
            if(auto* j=InitialiseNewJob(b,JOB_BUILD_DISPENSER)){
                j->waypoint=id;j->waypointTwo=-1;
                if(SubmitNewJob(b,JOB_BUILD_DISPENSER,j))return true;
            }
        }
    }
    if(guardGun(b))return false;
    const bool entry=livePad(b->tpEntrance),exit=livePad(b->tpExit);
    if(allowTele && (!exit || !entry) && metal(b)>=125 && (!usesDamLayout() || !pairClaimed(b))){
        int i=entry?b->tpEntranceWP:authored(b,W_FL_TFC_TELEPORTER_ENTRANCE,exit?b->tpExitWP:-1);
        if(vulpine::profiles::usable(i,b->current_team)){
            int exitSite=exit?b->tpExitWP:authored(b,W_FL_TFC_TELEPORTER_EXIT,i);
            if(vulpine::profiles::usable(exitSite,b->current_team) && route(i,exitSite,b->current_team)){
                if(auto* j=InitialiseNewJob(b,JOB_BUILD_TELEPORT)){
                    j->waypoint=entry?exitSite:i;
                    if(SubmitNewJob(b,JOB_BUILD_TELEPORT,j))return true;
                }
            }
        }
    }
    if(gun && !b->has_dispenser && metal(b)>=100 && (defendedPad(b)<0 || dispenserAt(defendedPad(b)))){
        if(auto* j=InitialiseNewJob(b,JOB_BUILD_DISPENSER)){
            j->waypoint=nextDepot(b);
            if(j->waypoint>=0)return SubmitNewJob(b,JOB_BUILD_DISPENSER,j);
        }
    }
    return false;
}
inline int devicePriority(const bot_t* b,const job_struct& j,bool tele){
    if(!b->pEdict || b->pEdict->v.playerclass!=TFC_CLASS_ENGINEER ||
       j.f_bufferedTime<=b->f_killed_time || !vulpine::profiles::usable(j.waypoint,b->current_team))return INT_MIN;
    if(j.phase>0)return INT_MAX;
    if(tele && (waypoints[j.waypoint].flags&W_FL_TFC_TELEPORTER_EXIT) &&
       pressuredExit(b,j.waypoint))return INT_MIN;
    if(!liveGun(b) && !(tele && !b->has_sentry && attackLink(b)))return INT_MIN;
    if(upgrading(b) || (guardGun(b) && (tele || !vulpine::profiles::active(b))) || b->bot_has_flag || (!tele && b->has_dispenser) || metal(b)<(tele?125:100) ||
       !buildReachable(b,j.waypoint) || b->f_think_time>j.f_bufferedTime+48.f)return INT_MIN;
    if(urgentRepair(b))return 212;
    if(!tele && vulpine::profiles::active(b))return 788;
    if(fieldBuilder(b))return tele?785:782;
    return tele?701:696;
}
// Stand still and send one command. Require a real local device or a
// metal debit before waiting for construction. An unacknowledged command
// gets a shifted retry, never a blind detonation of another installation.
inline int placeDevice(bot_t* b,job_struct& j,bool tele){
    const int id=j.waypoint,job=tele?JOB_BUILD_TELEPORT:JOB_BUILD_DISPENSER;
    if(!vulpine::profiles::usable(id,b->current_team))return JOB_TERMINATED;
    auto& v=b->pEdict->v;
    const bool exit=tele && !(waypoints[id].flags&W_FL_TFC_TELEPORTER_ENTRANCE);
    const char* cls=tele?"building_teleporter":"building_dispenser";
    const int cost=tele?125:100;
    const int type=tele?(exit?5:4):1;
    const float now=b->f_think_time;
    auto fail=[&]()->int{
        builds[b-bots]={};j.phase=0;
        if(++j.waypointTwo<3 && metal(b)>=cost)return JOB_UNDERWAY;
        BlacklistJob(b,job,3.f);
        failedSite(b,id);
        return JOB_TERMINATED;
    };
    b->branch_waypoint=-1;b->f_side_route_time=now+1;
    if(j.phase==0){
        if(upgrading(b) || metal(b)<cost || b->bot_has_flag || (!tele && b->has_dispenser))return JOB_TERMINATED;
        if(j.waypointTwo<0)j.waypointTwo=0;
        if(tele){
            const auto ready=settle(b,id,j.waypointTwo);
            if(ready==Stalled)return fail();
            if(ready==Align)return JOB_UNDERWAY;
            if(ready==Travel){
                b->goto_wp=approachSite(b,id);
                if(!indexOK(b->goto_wp) || !BotNavigateWaypoints(b,false))return fail();
                return JOB_UNDERWAY;
            }
        }else{
            const auto at=waypoints[id].origin;
            if((standing(v)-at).Length2D()>9 || std::fabs(standing(v).z-at.z)>18){
                if(walkway(b,standing(v),at))walkTo(b,at,true);
                else {b->goto_wp=id;if(!BotNavigateWaypoints(b,false))return fail();}
                return JOB_UNDERWAY;
            }
            Vector dir=liveGun(b)?b->sentry_edict->v.origin-at:Vector(1,0,0);
            dir.z=0;if(dir.Length2D()<1)dir=Vector(1,0,0);
            dir=dir.Normalize();Vector side(-dir.y,dir.x,0);
            if(j.waypointTwo)dir=side*(j.waypointTwo==1?1.f:-1.f);
            const Vector aim=v.origin+v.view_ofs+dir*64;
            BotSetFacing(b,aim);
            b->f_bunnyHopTime=b->f_dontEvadeTime=now+.33f;
            b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
            b->f_move_speed=b->f_side_speed=b->f_pause_time=b->f_duck_time=0;
            v.button&=~(IN_DUCK|IN_ATTACK|IN_ATTACK2|IN_JUMP|IN_FORWARD|IN_BACK);
            if(!(v.flags&FL_ONGROUND) || (v.flags&FL_DUCKING) ||
               v.velocity.Length2D()>12 || !linedUp(b,aim,.998f))return JOB_UNDERWAY;
        }
        Vector face;UTIL_MakeVectorsPrivate(v.v_angle,face,nullptr,nullptr);
        face.z=0;j.origin=v.origin+face.Normalize()*64;
        if(!walkway(b,v.origin,j.origin) || nearBuild(b,cls,j.origin,false) ||
           nearBuild(b,"building_sentrygun",j.origin,false))return fail();
        j.phase=1;j.phase_timer=now;
        j.object=nullptr;
        expectBuild(b,type,metal(b));
        FakeClientCommand(b->pEdict,"build",tele?(exit?"5":"4"):"1",nullptr);
        return JOB_UNDERWAY;
    }
    b->f_bunnyHopTime=b->f_dontEvadeTime=now+.33f;
    b->f_move_speed=b->f_side_speed=b->f_vertical_speed=0;
    b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
    v.button&=~(IN_FORWARD|IN_BACK|IN_JUMP|IN_DUCK|IN_ATTACK|IN_ATTACK2|IN_MOVELEFT|IN_MOVERIGHT);
    auto* device=nearBuild(b,cls,j.origin,true);
    if(j.phase==1){
        const auto reply=buildReply(b,type,j.phase_timer);
        const auto& r=receipts[b-bots];
        const bool paid=currentReceipt(b,r) && r.type==type && r.sent==j.phase_timer && r.stock-metal(b)>=cost;
        if(device || paid || reply==Reply::Started){
            j.phase=2;j.phase_timer=now+(tele?5.f:4.f);
        }else if(reply==Reply::Rejected || now>=j.phase_timer+1.55f)return fail();
        else return JOB_UNDERWAY;
    }
    if(now<j.phase_timer)return JOB_UNDERWAY;
    if(!device || device->v.health<=0 || (device->v.euser1 && device->v.euser1!=b->pEdict))
        return fail();
    if(!tele){
        b->dispenser_edict=device;b->has_dispenser=true;b->f_dispenserDetTime=0;
    }else{
        // Preserve the stock FoXBot teleporter bookkeeping.
        if(exit){b->tpExit=device;b->tpExitWP=id;trackExit(b,id);}
        else {b->tpEntrance=device;b->tpEntranceWP=id;}
        device->v.euser1=b->pEdict;
        device->v.iuser1=exit?W_FL_TFC_TELEPORTER_EXIT:W_FL_TFC_TELEPORTER_ENTRANCE;
    }
    builds[b-bots]={};
    return JOB_TERMINATED;
}
