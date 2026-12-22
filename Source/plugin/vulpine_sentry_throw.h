// SPDX-License-Identifier: GPL-2.0-or-later
// Included in namespace vulpine::ai. Keep weapon selection and the grenade fuse
// independent. Seeing a different player must not retarget a live throw.
inline int sentryPayload(const bot_t* b) {
    const int cls=b->pEdict->v.playerclass;
    // Scouts carry caltrops and concs. Civilians have neither grenade.
    if(cls<TFC_CLASS_SNIPER || cls>TFC_CLASS_ENGINEER)return 0;
    if(b->grenades[PrimaryGrenade]>0)return GRENADE_FRAGMENTATION;
    if(b->grenades[SecondaryGrenade]<=0)return 0;
    switch(cls){
    case TFC_CLASS_SOLDIER:return GRENADE_NAIL;
    case TFC_CLASS_HWGUY:case TFC_CLASS_DEMOMAN:return GRENADE_MIRV;
    case TFC_CLASS_ENGINEER:return GRENADE_EMP;
    case TFC_CLASS_PYRO:return GRENADE_FLAME;
    default:return 0; // concs, gas, or an empty slot
    }
}
inline float sentryMargin(int kind){
    switch(kind){
    case GRENADE_MIRV:return 360;
    case GRENADE_EMP:return 240;
    case GRENADE_NAIL:case GRENADE_FLAME:return 215;
    default:return 176;
    }
}
inline bool sentrySolution(bot_t* b,edict_t* gun,int kind,Toss& shot){
    auto& v=b->pEdict->v;
    const Vector eye=v.origin+v.view_ofs;
    Vector point;
    if(exposedGun(b,gun,point))reportGun(b,gun,point);
    else{
        const auto* report=gunReport(b,gun);
        if(!report || b->bot_has_flag || !linedUp(b,report->point,.28f))return false;
        point=report->point;
    }
    return lobAtGun(b,gun,eye,point,sentryMargin(kind),shot,true);
}
inline bool considerSentryThrow(bot_t* b){
    auto& v=b->pEdict->v;auto& q=b->sentryThrow;
    const float now=b->f_think_time;
    if(botdontshoot || !bot_use_grenades || b->nadePrimed || b->tossNade ||
       now<q.retry || b->f_blinded_time>now || b->f_feigningTime>now ||
       v.health<=0 || v.deadflag!=DEAD_NO || v.waterlevel>=2 || !grounded(b) ||
       v.movetype==MOVETYPE_FLY || v.flags&FL_FROZEN || state[b-bots].held ||
       pursuingCarrier(b) || spyFinish(b))return false;
    const auto& move=state[b-bots];
    if(move.mode!=Free || move.assisting)return false;
    // Only a gun in the running lane justifies a throw by the carrier.
    // Never compete with the timed jump or spend the last frag near cap.
    if(b->bot_has_flag && ((v.button&(IN_JUMP|IN_USE)) ||
       (onRun(b,move) && (wp(capFor(move))-v.origin).Length2D()<920)))return false;
    const int kind=sentryPayload(b);
    if(!kind)return false;
    q.retry=now+.09f;
    const auto& charge=charges[b-bots];
    if(v.playerclass==TFC_CLASS_SNIPER && charge.active && charge.player==b->pEdict &&
       charge.spawn==b->last_spawn_time && now-charge.last<.36f)return false;
    if(b->currentJob>=0 && b->currentJob<JOB_BUFFER_MAX){
        int j=b->jobType[b->currentJob];
        if(j==JOB_CONCUSSION_JUMP || j==JOB_ROCKET_JUMP || j==JOB_AVOID_AREA_DAMAGE ||
           j==JOB_BIN_GRENADE || j==JOB_DETPACK_WAYPOINT ||
           ((j==JOB_BUILD_SENTRY || j==JOB_BUILD_TELEPORT || j==JOB_BUILD_DISPENSER)
             && b->job[b->currentJob].phase>0))return false;
    }
    // Try another exposed emplacement if the closest is directly under us
    // or the ceiling blocks both arcs. No visibility via a waypoint table.
    edict_t *e=nullptr,*target=nullptr;
    Toss chosen;
    float best=1e9f;
    while((e=FIND_ENTITY_BY_CLASSNAME(e,"building_sentrygun")) && !FNullEnt(e)){
        const float distance=(e->v.origin-v.origin).Length2D();
        if(distance<190 || distance>690)continue;
        float rank=distance-(e==b->enemy.ptr?160.f:0.f);
        if(rank>=best || pendingThrow(b,e))continue;
        Toss shot;
        if(!sentrySolution(b,e,kind,shot))continue;
        if(b->bot_has_flag){
            Vector lane=v.velocity;lane.z=0;
            Vector to=e->v.origin-v.origin;to.z=0;
            if(!linedUp(b,e->v.origin,.90f) ||
               (lane.Length2D()>60 && DotProduct(lane.Normalize(),to.Normalize())<.90f))continue;
        }else if(v.playerclass==TFC_CLASS_SPY && !undercover(b) && !screened(v.origin,e->v.origin))continue;
        chosen=shot;target=e;best=rank;
    }
    if(!target)return false;
    q.gun=target;q.serial=target->serialnumber;q.aim=chosen.aim;q.flight=chosen.release;
    q.recheck=now+.09f;q.steering=q.disposal=false;
    q.sheltered=!b->bot_has_flag && !clear(v.origin+v.view_ofs,target->v.origin);
    b->primeTime=now;b->nadeType=kind;b->nadePrimed=true;
    startVolley(b,target);
    const bool frag=kind==GRENADE_FRAGMENTATION;
    FakeClientCommand(b->pEdict,frag?"+gren1":"+gren2",frag?"102":"101",nullptr);
    return true;
}
// A fuse cannot be cancelled. If the gun disappears or a teammate arrives,
// look for an open lane away from the original blast area, then let go.
inline bool clearSentryThrow(bot_t* b,Toss& shot){
    const auto& v=b->pEdict->v;
    Vector eye=v.origin+v.view_ofs,axis=b->sentryThrow.aim-eye;
    axis.z=0;axis=axis.Normalize();
    Vector side(-axis.y,axis.x,0);
    for(Vector d:{side,-side,-axis}){
        Vector point=eye+d*365.f;
        if(cleanLaunch(b,point,sentryMargin(b->nadeType)) &&
           sentryArc(b,nullptr,eye,point,shot))return true;
    }
    return false;
}
inline void aimSentryThrow(bot_t* b){
    auto& q=b->sentryThrow;auto& v=b->pEdict->v;
    if(!q.gun || !b->nadePrimed)return;
    float now=b->f_think_time,left=b->primeTime+4.f-now;
    bool live=!botdontshoot && bot_use_grenades && v.waterlevel<2 &&
              q.gun->serialnumber==q.serial && hostileGun(b,q.gun);
    if(!live || q.steering || now>=q.recheck || left<=q.flight+.55f){
        Toss shot;
        if(!q.disposal && live && sentrySolution(b,q.gun,b->nadeType,shot)){
            q.aim=shot.aim;q.flight=shot.release;
        }else{
            q.disposal=true;
            if(clearSentryThrow(b,shot)){q.aim=shot.aim;q.flight=shot.release;}
            else if(left>.6f){q.steering=false;return;}
        }
        q.recheck=now+.12f;
    }
    // Leave normal gunfire and evasion alone during the early fuse.
    // Throw sooner when hurt or approaching the self-damage margin.
    q.steering=q.steering || q.disposal || q.sheltered || b->bot_has_flag ||
        (q.aim-v.origin-v.view_ofs).Length2D()<395 || left<=q.flight+1.f ||
        (!b->bot_has_flag && v.velocity.Length2D()>65) ||
        b->f_injured_time+.22f>=now || (q.aim-v.origin-v.view_ofs).Length2D()<sentryMargin(b->nadeType)+96;
    if(q.steering)BotSetFacing(b,q.aim);
}
inline void releaseSentryThrow(bot_t* b){
    auto& q=b->sentryThrow;auto& v=b->pEdict->v;
    if(!q.gun || !b->nadePrimed || !q.steering)return;
    float left=b->primeTime+4.f-b->f_think_time;
    v.button&=~(IN_ATTACK|IN_ATTACK2);
    if(!b->bot_has_flag && v.movetype!=MOVETYPE_FLY && grounded(b) &&
       BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)<0){
        b->f_move_speed=b->f_side_speed=0;
        v.button&=~(IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT|IN_JUMP);
    }
    const bool urgent=q.disposal || b->bot_has_flag || b->f_injured_time+.25f>=b->f_think_time ||
        (q.aim-v.origin-v.view_ofs).Length2D()<sentryMargin(b->nadeType)+96;
    if(!urgent && left>q.flight)return;
    const bool aligned=linedUp(b,q.aim,.999f);
    if((!aligned || (!b->bot_has_flag && v.velocity.Length2D()>42)) && left>q.flight-.08f)return;
    if(!q.disposal && aligned && b->nadeType==GRENADE_FRAGMENTATION)expectFrag(b);
    BotReleasePrimedGrenade(b);
}
#include "vulpine_sentry_angle.h"
