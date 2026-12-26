// SPDX-License-Identifier: GPL-2.0-or-later
// Try a short peek around a blocker when a team sighting is recent.
// This controller can request a view and a walk. Weapon fire still
// requires normal perception, class-specific range, and a live target.
struct Peek {
    edict_t* owner=nullptr;
    edict_t* gun=nullptr;
    unsigned graph=0;
    int serial=0,team=-1;
    float spawn=-1,last=-1,until=-1,scan=-1;
    Vector post{0,0,0},face{0,0,0};
};
inline Peek peeks[32]{};
inline bool peekClear(bot_t* b,Vector eye,const GunReport& r){
    TraceResult tr{};
    UTIL_TraceLine(eye,r.point,dont_ignore_monsters,b->pEdict,&tr);
    if(!tr.fAllSolid && !tr.fStartSolid && (tr.flFraction>=1 || tr.pHit==r.gun))return true;
    Vector spot;
    return gunFromEye(b,r.gun,eye,spot,false);
}
inline bool seekAngle(bot_t* b){
    const int n=b-bots,team=b->current_team;
    auto& p=peeks[n];const auto& v=b->pEdict->v;
    const float now=b->f_think_time;
    if(team<0 || team>=MAX_TEAMS || botdontmove || botdontshoot ||
       b->bot_has_flag || b->nadePrimed || b->sentryThrow.gun || pursuingCarrier(b) ||
       b->f_blinded_time>now || b->f_feigningTime>now || v.deadflag!=DEAD_NO ||
       v.health<=0 || !grounded(b) || v.movetype==MOVETYPE_FLY || v.waterlevel ||
       v.flags&(FL_DUCKING|FL_FROZEN) || v.button&(IN_JUMP|IN_USE) ||
       (b->enemy.ptr && !hostileGun(b,b->enemy.ptr)) ||
       v.playerclass==TFC_CLASS_SPY || v.playerclass==TFC_CLASS_CIVILIAN ||
       (indexOK(b->current_wp) && waypoints[b->current_wp].flags&exactTravel) ||
       state[n].mode!=Free || state[n].assisting || b->f_pause_time>now ||
       gateRun(b) || gateClaim(b) || buildingHere(b) || tending(b) || pipeDuty(b) ||
       requested(b) || BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0 ||
       BufferedJobIndex(b,JOB_GET_UNSTUCK)>=0 ||
       BufferedJobIndex(b,JOB_ROCKET_JUMP)>=0 || BufferedJobIndex(b,JOB_CONCUSSION_JUMP)>=0){
        p.gun=nullptr;return false;
    }
    if(p.owner!=b->pEdict || p.team!=team || p.graph!=vulpineGraphRevision ||
       p.spawn!=b->last_spawn_time || p.last>now || p.last+1<now){
        p={};p.owner=b->pEdict;p.team=team;p.graph=vulpineGraphRevision;p.spawn=b->last_spawn_time;
    }
    p.last=now;
    if(p.gun){
        const auto* r=gunReport(b,p.gun);
        if(!r || p.serial!=r->serial){p.gun=nullptr;return false;}
        if(peekClear(b,v.origin+v.view_ofs,*r)){
            p.gun=nullptr;BotSetFacing(b,r->point);return false;
        }
        if(now>p.until || (v.origin-p.post).Length2D()<8 || !walkway(b,standing(v),p.post)){
            p.gun=nullptr;return false;
        }
        BotSetFacing(b,p.face);return true;
    }
    if(now<p.scan)return false;
    p.scan=now+.38f;
    const GunReport* pick=nullptr;float best=1e9f;
    for(auto& r:contacts[team]){
        if(!r.current(b) || (!r.entrenched() && now-r.seen>7) || !challengeGun(b,r.gun,r.point))continue;
        Vector line=r.point-v.origin;
        const float range=line.Length2D();
        if(range<165 || range>1550 || std::fabs(line.z)>420)continue;
        line.z=0;
        if(v.velocity.Length2D()>120 && DotProduct(line.Normalize(),v.velocity)<-.28f*v.velocity.Length2D())continue;
        const float score=range-65*r.contacts-(r.lethal?1500.f:0.f);
        if(score<best){best=score;pick=&r;}
    }
    if(!pick)return false;
    auto& r=*pick;
    if(peekClear(b,v.origin+v.view_ofs,r)){
        // A sighting just outside the field of view warrants a turn.
        // A visible gun already has its own weapon-specific aim controller.
        if(!b->enemy.ptr && !linedUp(b,r.point,.12f))BotSetFacing(b,r.point);
        return false;
    }
    Vector line=r.point-v.origin;line.z=0;line=line.Normalize();
    const Vector side=Vector(-line.y,line.x,0)*float((n+int(now/3))%2?1:-1);
    for(float reach:{52.f,94.f,138.f})for(auto axis:{side,-side}){
        const Vector pos=standing(v)+axis*reach;
        if(!peekClear(b,pos+v.view_ofs,r) || !walkway(b,standing(v),pos))continue;
        p.gun=r.gun;p.serial=r.serial;p.face=r.point;p.post=pos;
        p.until=now+reach/std::max(120.f,runningSpeed(b))+.36f;
        p.scan=p.until+1.25f;
        BotSetFacing(b,p.face);return true;
    }
    return false;
}
inline void walkAngle(bot_t* b){
    auto& p=peeks[b-bots];
    Vector d=p.post-standing(b->pEdict->v);d.z=0;
    directSpeed(b,d.Normalize()*std::clamp(6.f*d.Length(),45.f,std::max(45.f,b->f_max_speed)));
    b->f_current_wp_deadline=b->f_think_time+BOT_WP_DEADLINE;
}
