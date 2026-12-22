// Modified for FoXBot FG5.7 Universal on 2026-12-19. See the accompanying change notes.
// Modified for FoXBot FG5.6 Universal on 2026-12-19. See the accompanying change notes.
// Modified for FoXBot FG5.4 Universal on 2026-12-19. See the accompanying change notes.
// Modified for FoXBot FG5.3 Universal on 2026-12-19. See the accompanying change notes.
// SPDX-License-Identifier: GPL-2.0-or-later
// FoXBot FG5 Universal, 2026-12-19. Included inside namespace fg.
struct GateBuild {
    edict_t* player=nullptr;
    float spawn=0,last=0,sent=0;
    int id=-1,attempt=0,stock=0;
    float blocked=-1,checkPost=0,alignAt=-1;
    bool repeated=false;
    Vector expected{0,0,0};
};
inline GateBuild windows[32]{};
inline edict_t* nearBuild(const bot_t* b,const char* type,Vector point,bool ours){
    edict_t* e=nullptr;
    while((e=FIND_ENTITY_BY_CLASSNAME(e,type)) && !FNullEnt(e)){
        if(e->free || e->v.flags&FL_KILLME || (e->v.origin-point).Length2D()>47 ||
            std::fabs(e->v.origin.z-point.z)>62)continue;
        if(ours){
            // Some stages of the gun have the base as their owner.
            // Never take credit for a different player's construction.
            auto* owner=e->v.owner;
            if(owner && owner!=b->pEdict &&
               (owner->free || (owner->v.flags&(FL_CLIENT|FL_FAKECLIENT)) ||
                owner->v.owner!=b->pEdict))continue;
            if(e->v.team!=0 && e->v.team!=b->current_team+1)continue;
        }
        return e;
    }
    return nullptr;
}
// Check on every live think, including during a refill. Upgrades and
// resupply do not restart the timer or issue a second turn.
inline void rotateGateGun(bot_t* b){
    if(!b->has_sentry || b->SGRotated || !b->pEdict || b->pEdict->free ||
       b->pEdict->v.deadflag!=DEAD_NO || b->pEdict->v.health<=0 || !gateDuty(b))return;
    auto& h=recentBuilds[b-bots];
    if(h.turned)return;
    const int stage=enabled()?stageIndex():padIndex(defendedPad(b));
    if(!gateTime::ready(stage,b->f_think_time))return;
    auto* owner=h.gun->v.owner;
    if(owner && owner!=b->pEdict && (owner->free || owner->v.owner!=b->pEdict))return;
    if(h.gun->v.team && h.gun->v.team!=b->current_team+1)return;
    h.turned=true;b->SGRotated=true;
    FakeClientCommand(b->pEdict,"rotatesentry180",nullptr,nullptr);
}
// Recheck at the actual projected base. Brush doors, neighbouring
// buildings, and lateral retries can invalidate a static firing lane.
inline bool coversObjective(const bot_t* b,int id,Vector base,Vector buildDir){
    const int goal=fg5::map.defend(b->current_team),bag=VulpineRefill(id,b->current_team);
    if(!indexOK(goal) || !indexOK(bag) || !(waypoints[bag].flags&W_FL_AMMO) ||
       VulpineHazard(base-Vector(0,0,36)) || !floorAt(b,base))return false;
    Vector to=waypoints[goal].origin-base;
    const float range=to.Length();
    if(range<115 || range>740 || (base-waypoints[bag].origin).Length()<52)return false;
    to.z=buildDir.z=0;
    const auto forward=buildDir.Normalize()*((waypoints[id].flags&W_FL_TFC_SENTRY_180)?1.f:-1.f);
    if(DotProduct(to.Normalize(),forward)<.90f)return false;
    const Vector edge(-32*forward.y,32*forward.x,0);
    const Vector eye=base+Vector(0,0,5),target=waypoints[goal].origin;
    return clear(eye,target) && (clear(eye,target+edge) || clear(eye,target-edge));
}
inline int buildWindow(bot_t* b,job_struct& j){
    const int id=j.waypoint;
    auto& g=windows[b-bots];
    auto& v=b->pEdict->v;
    const float now=b->f_think_time;
    const bool general=fg5::active(b);
    const int cost=sentryBudget(b);
    const auto* room=stagePost(b,id);
    // A late arrival may have spent the entire setup phase getting
    // metal. Release a distant opening job when the gate is up. Never
    // interrupt the final alignment, the build, or an existing gun.
    if(room && VulpineAutomatic() && !j.phase && gateTime::clock.opening<=now &&
       (v.origin-room->base).Length2D()>285.f)return JOB_TERMINATED;
    bool check=room && !j.phase && (g.player!=b->pEdict || g.id!=id || now>=g.checkPost ||
        g.checkPost>now+.22f || (room->base-v.origin).Length2D()<120);
    if(check && (room->spent || postTaken(b,*room))){
        // A teammate can arrive during the run. Re-route through the
        // room entrance, never strafe through a dividing wall.
        int next=stagedGateSite(b);
        if(next<0 || next==id)return JOB_TERMINATED;
        j.waypoint=next;b->goto_wp=next;b->branch_waypoint=-1;
        g={};builds[b-bots]={};return JOB_UNDERWAY;
    }
    if(!indexOK(id) || (!room && !(waypoints[id].flags&W_FL_TFC_SENTRY)) ||
       !(general||window(id)) || !WaypointAvailable(id,b->current_team))return JOB_TERMINATED;
    if(g.player!=b->pEdict || g.id!=id || g.spawn!=b->last_spawn_time ||
       now<g.last || (j.phase==0 && now-g.last>2.f)){
        g=GateBuild{};g.player=b->pEdict;g.id=id;g.spawn=b->last_spawn_time;
        builds[b-bots]={};j.phase=0;
        if(!general && id==190)intake[b-bots]={b->pEdict,b->last_spawn_time,now,freeBay(b)};
    }
    g.last=now;
    if(check)g.checkPost=now+.20f;
    auto next=[&]()->int{
        j.phase=0;j.phase_timer=0;builds[b-bots]={};
        if(++g.attempt<5 && metal(b)>=cost)return JOB_UNDERWAY;
        g={};
        if(metal(b)>=cost){
            failedSite(b,id);
            if(room){
                int alt=stagedGateSite(b);
                if(alt>=0 && alt!=id){
                    b->goto_wp=j.waypoint=alt;b->branch_waypoint=-1;return JOB_UNDERWAY;
                }
            }
            BlacklistJob(b,JOB_BUILD_SENTRY,2.f);
        }
        return JOB_TERMINATED;
    };
    b->branch_waypoint=-1;b->f_side_route_time=now+1;
    if(j.phase==0){
        if(b->has_sentry || metal(b)<cost)return JOB_TERMINATED;
        int side=!general && id==190?intake[b-bots].side:0;
        if(!general && id==190 && !side)return JOB_TERMINATED;
        const auto state=settle(b,id,g.attempt,side);
        if(state==Travel){
            if(!general && id==638 && insideSpillway(b)){
                // Do not circle back to a distant metal marker if the
                // diagonal to the window is obstructed by the door trim.
                Vector here=standing(v),inside=waypoints[629].origin;
                if(g.blocked<0)g.blocked=now;
                if(now-g.blocked>1.75f || (inside-here).Length2D()<6){g.blocked=-1;return next();}
                if(firingWalk(b,here,inside)){walkTo(b,inside,true);return JOB_UNDERWAY;}
            }
            b->goto_wp=general?approachSite(b,id):
                (id==638 && route(b->current_wp,629,1)?629:id);
            if(indexOK(b->goto_wp) && (BotNavigateWaypoints(b,false) ||
               (!general && recoverGate(b,id))))return JOB_UNDERWAY;
            return next();
        }
        g.blocked=-1;
        if(general && state==Align)g.alignAt=now;
        if(state==Align)return JOB_UNDERWAY;
        if(state==Stalled)return next();
        Vector facing;UTIL_MakeVectorsPrivate(v.v_angle,facing,nullptr,nullptr);
        facing.z=0;
        g.expected=v.origin+facing.Normalize()*64.f;
        // The actual build is up ahead, not at the Engineer's feet.
        Vector lift(0,0,3);
        TraceResult tr{};
        g_engfuncs.pfnTraceHull(v.origin+lift,g.expected+lift,1,1,b->pEdict,&tr);
        if(tr.fStartSolid || tr.fAllSolid || tr.flFraction<1 || !floorAt(b,g.expected) ||
           nearBuild(b,"building_sentrygun",g.expected,false) ||
           nearBuild(b,"building_sentrygun_base",g.expected,false))return next();
        const bool spill=!general && id==638;
        if(spill || (general && (!room || VulpineAutomatic()))){
            if(!spill && !room && VulpineRefill(id,b->current_team)>=0 &&
               !coversObjective(b,id,g.expected,facing))return next();
            g_engfuncs.pfnTraceHull(g.expected+lift,g.expected+Vector(0,0,2),0,1,b->pEdict,&tr);
            if(tr.fStartSolid || tr.fAllSolid || tr.flFraction<1 ||
               nearBuild(b,"building_dispenser",g.expected,false) ||
               nearBuild(b,"building_teleporter",g.expected,false))return next();
        }
        if(room && ((g.expected-room->placement(g.attempt)).Length2D()>(VulpineAutomatic()?18:11) ||
           !clear(g.expected+Vector(0,0,7),room->target)))return next();
        if(spill){
            Vector ahead=g.expected+facing.Normalize()*60.f;
            g_engfuncs.pfnTraceHull(v.origin+lift,ahead+lift,1,1,b->pEdict,&tr);
            // Test the lane to the dry landing 40 units in front of
            // gate_5. A target behind the closed door rejects every
            // window position for the entire setup countdown.
            if(tr.fStartSolid || tr.fAllSolid || tr.flFraction<1 || !floorAt(b,ahead))return next();
            for(float x:{2432.f,2312.f,2552.f})
                if(!clear(g.expected,Vector(x,-1862,-1712)))return next();
        }
        g.sent=now;g.repeated=false;g.stock=metal(b);
        j.phase=1;j.phase_timer=now+1.5f;
        expectBuild(b,2);
        FakeClientCommand(b->pEdict,"build","2",nullptr);
        return JOB_UNDERWAY;
    }
    b->f_move_speed=b->f_side_speed=b->f_vertical_speed=0;
    b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
    b->f_bunnyHopTime=b->f_dontEvadeTime=now+.35f;
    v.button&=~(IN_FORWARD|IN_BACK|IN_DUCK|IN_ATTACK|IN_ATTACK2|IN_JUMP|IN_MOVELEFT|IN_MOVERIGHT);
    if(!general && id==638 && j.phase==1)
        BotSetFacing(b,v.origin+v.view_ofs+spillwayAim()*64.f);
    auto* gun=nearBuild(b,"building_sentrygun",g.expected,true);
    if(gun && gun->v.health>0){
        b->sentry_edict=gun;b->has_sentry=true;b->sentryWaypoint=id;rememberBuild(b,id);
        b->SGRotated=false;
        // Ordinary authored sites retain their immediate rotation.
        if(gateDuty(b))rotateGateGun(b);
        else if(waypoints[id].flags&W_FL_TFC_SENTRY_180){
            FakeClientCommand(b->pEdict,"rotatesentry180",nullptr,nullptr);
            b->SGRotated=true;
        }
        g={};builds[b-bots]={};
        return JOB_TERMINATED;
    }
    bool settleAgain=false;
    if(j.phase==1){
        const auto reply=buildReply(b,2,g.sent);
        if(g.stock-metal(b)>=125 || nearBuild(b,"building_sentrygun_base",g.expected,true) ||
           reply==Reply::Started){
            j.phase=2;j.phase_timer=g.sent+9.f;
        }else if(reply==Reply::Rejected){
            // A stop/air reply rejects the Engineer's movement. Keep a
            // clear station for one grounded retry. A blocked base still
            // moves to the next station immediately.
            settleAgain=!general && id==638 && !g.repeated && receipts[b-bots].footing;
            if(!settleAgain)return next();
        }
    }
    // If the first command landed in a weapon switch or spawn lockout,
    // repeat once on the same station before abandoning it.
    if(j.phase==1 && !g.repeated && now-g.sent>(settleAgain?.16f:.53f) && now<j.phase_timer &&
       metal(b)>=cost && metal(b)==g.stock && (v.flags&FL_ONGROUND) &&
       !nearBuild(b,"building_sentrygun_base",g.expected,false)){
        Vector dir=g.expected-v.origin;dir.z=0;
        BotSetFacing(b,v.origin+v.view_ofs+dir);
        if(!(v.flags&FL_DUCKING) && v.velocity.Length2D()<(settleAgain?3.f:15.f) &&
           std::fabs(dir.Length2D()-64.f)<4.f && linedUp(b,v.origin+v.view_ofs+dir,.996f)){
            if(settleAgain){
                if((dir-spillwayAim()*64.f).Length2D()>5.f)return next();
                g.sent=now;j.phase_timer=now+1.5f;expectBuild(b,2);
            }
            FakeClientCommand(b->pEdict,"build","2",nullptr);g.repeated=true;
        }
    }
    if(now<j.phase_timer)return JOB_UNDERWAY;
    return next();
}
