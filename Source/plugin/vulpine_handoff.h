// SPDX-License-Identifier: GPL-2.0-or-later
// Included inside vulpine::ai after jumpRun.
// The flag job already identifies a known loose item. Reserve one real
// hand grenade only if the pickup can lead directly to a clear takeoff.
inline bool spyRunway(bot_t* b,Move& m){
    auto& v=b->pEdict->v;
    const float now=b->f_think_time;
    const bool underway=m.mode==SpyPickupJump;
    if(!underway && (m.mode!=Free || v.playerclass!=TFC_CLASS_SPY || b->bot_has_flag ||
       now<m.cooldown || b->disguise_state!=DISGUISE_COMPLETE || b->grenades[PrimaryGrenade]<1 ||
       !durable(b,HandFrag) || !grounded(b) || (v.flags&FL_DUCKING)))return false;
    auto abort=[&](){
        if(m.mode!=SpyPickupJump)return false;
        m.cooldown=now+4.5f;
        return finish(b,m);
    };
    if(!bot_use_grenades || botdontshoot || v.waterlevel || v.movetype==MOVETYPE_FLY ||
       v.playerclass!=TFC_CLASS_SPY || b->nadePrimed || b->f_blinded_time>now ||
       BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0 || BufferedJobIndex(b,JOB_GET_UNSTUCK)>=0 ||
       BufferedJobIndex(b,JOB_BIN_GRENADE)>=0 || !indexOK(b->current_wp))return abort();
    int cap=usesDamLayout()?active(W_FL_TFC_FLAG_GOAL):vulpine::profiles::map.destination(b->current_team);
    if(!vulpine::profiles::usable(cap,b->current_team) || (underway && (cap!=m.land || now>m.prime+3.92f)))return abort();
    auto here=standing(v);
    if(boostBlocked(b,here))return abort();
    if(!underway){
        int job=BufferedJobIndex(b,JOB_PICKUP_FLAG);
        if(job<0 || !spyPickup(b,b->job[job]))return false;
        const auto& j=b->job[job];
        auto* f=j.object;
        Vector takeoff,n;
        if(!f->v.solid || f->v.velocity.Length()>28 ||
           !terrain(b,f->v.origin,takeoff,n) || n.z<.90f ||
           std::fabs(f->v.origin.z-takeoff.z)>48 ||
           (wp(cap)-takeoff).Length2D()<245.f ||
           boostBlocked(b,takeoff) || !jumpHeadroom(b,takeoff) || !cleanLaunch(b,takeoff,126) || !cleanLaunch(b,here,112))return false;
        Vector to=takeoff-here;
        float dist=to.Length2D();
        const float pace=runningSpeed(b);
        if(dist<135 || pace<150 || dist>pace*3.48f)return false;
        bool direct=firingWalk(b,here,takeoff);
        if(!direct){
            int path=WaypointDistanceFromTo(b->current_wp,j.waypoint,b->current_team);
            if(path<0 || path+(wp(j.waypoint)-takeoff).Length()>pace*3.38f ||
               !firingWalk(b,wp(j.waypoint),takeoff))return false;
        }
        float height=capArc(b,takeoff,wp(cap),HandFrag,&m.bow);
        if(height<=0 || !landingOpen(b,takeoff,wp(cap),height) || (!b->current_team &&
           (!clearRunway(b,takeoff,wp(cap)) || !arcClear(b,takeoff,wp(cap),height))))return false;
        m.shortOf=Vector(0,0,0);
        m.mode=SpyPickupJump;m.from=j.waypoint;m.land=cap;m.boost=HandFrag;
        m.pickup=f;m.pickSerial=f->serialnumber;m.pickPoint=f->v.origin;
        m.start=takeoff;m.peak=height;m.direct=direct;m.held=1;m.prime=now;
        m.shot=m.leftGround=m.carrying=m.rollout=false;
        m.jump=m.readyAt=0;m.limit=now+6.6f;m.cooldown=now+9.5f;
        FakeClientCommand(b->pEdict,"+gren1","102",nullptr);
    }
    auto* f=m.pickup;
    float age=now-m.prime;
    v.button&=~(IN_ATTACK|IN_ATTACK2|IN_JUMP|IN_DUCK|IN_USE|IN_RELOAD);
    b->f_bunnyHopTime=b->f_dontEvadeTime=now+.32f;
    b->f_pause_time=b->f_duck_time=0;b->flag_toss_target_index=0;
    b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
    if(!f || f->free || f->serialnumber!=m.pickSerial || (f->v.flags&FL_KILLME) ||
       (f->v.owner && f->v.owner!=b->pEdict) || !durable(b,HandFrag))return abort();
    if(b->bot_has_flag){
        if(f->v.owner!=b->pEdict)return abort();
        // The pickup may already have stripped the disguise. Preserve
        // the original prime time when handing off to the carrier code.
        m.carrying=true;m.mode=RunUp;m.direct=true;m.start=here;
        return jumpRun(b,m);
    }
    if(f->v.owner==b->pEdict){
        // Allow one sensor update between the game touch and bot_has_flag.
        steer(b,wp(cap),runningSpeed(b));return true;
    }
    if(spyExposed(b,f->v.origin))return abort();
    if(b->disguise_state!=DISGUISE_COMPLETE || (f->v.effects&EF_NODRAW) || !f->v.solid ||
       (f->v.origin-m.pickPoint).Length()>18 || age>3.78f || !cleanLaunch(b,m.start,112))return abort();
    float remaining=(here-m.start).Length2D(),speed=runningSpeed(b);
    float left=concTime(wp(cap)-m.start)-.19f-age;
    if(remaining>speed*(left+.16f)+36)return abort();
    if(remaining<=380 && firingWalk(b,here,m.start))m.direct=true;
    if(!m.direct){
        if(age>3.17f || !go(b,m.from))return abort();
        return true;
    }
    // Budget for the pickup hull, then run through it at full speed.
    // Touch just before jumping and steer toward the pad in the air.
    float pace=left<=.22f?speed:std::clamp((remaining-24.f)/left,30.f,speed);
    if(left>.25f && remaining<59.f)pace=0;
    steer(b,m.start,pace);
    return true;
}
