// SPDX-License-Identifier: GPL-2.0-or-later
// Vulpine 1.0.1. Generated ladders have two landings and zero or
// more intermediate samples on the same face. Climb the whole chain.
struct Rungs {
    edict_t* player=nullptr;
    unsigned graph=0;
    int team=-1,low=-1,high=-1,dir=0;
    float spawn=0,last=-1,progress=0,best=1e6f,retry=0;
    bool touched=false,returning=false,fromPost=false;
};
inline Rungs autoClimbs[32]{};
inline bool rung(int i) {return indexOK(i) && (waypoints[i].flags&W_FL_LADDER);}
inline int rungStep(int i,int dir){
    if(!rung(i))return -1;
    int next=-1;
    for(auto* part=paths[i];part;part=part->next)
        for(auto j:part->index)if(rung(j)){
            Vector d=waypoints[j].origin-waypoints[i].origin;
            if(d.z*dir>24 && d.Length2D()<88 &&
               (next<0 || (waypoints[next].origin.z-waypoints[j].origin.z)*dir>0))next=j;
        }
    return next;
}
inline int rungEnd(int i,int dir){
    for(int k=0;k<9;++k){
        int j=rungStep(i,dir);
        if(j<0)break;
        i=j;
    }
    return i;
}
inline bool climbLife(const Rungs& c,const bot_t* b){
    return c.player==b->pEdict && c.graph==vulpineGraphRevision && c.team==b->current_team &&
           c.spawn==b->last_spawn_time && c.last<=b->f_think_time &&
           b->f_think_time-c.last<1.f;
}
inline bool requestRungs(bot_t* b,int next){
    auto& c=autoClimbs[b-bots];const auto& v=b->pEdict->v;
    int i=b->current_wp;
    if(!climbLife(c,b))c={};
    if(c.dir)return true;
    if(!rung(i)||!rung(next)||i==next||b->f_think_time<c.retry)return false;
    const int dir=waypoints[next].origin.z>waypoints[i].origin.z?1:-1;
    if(rungStep(i,dir)!=next)return false;
    int low=rungEnd(i,-1),high=rungEnd(i,1);
    auto diff=waypoints[high].origin-waypoints[low].origin;
    if(diff.Length2D()<25 || diff.Length2D()>88)return false;
    const auto d=standing(v)-waypoints[i].origin;
    if(d.Length2D()>73 || (v.movetype!=MOVETYPE_FLY && (std::fabs(d.z)>38 || !(v.flags&FL_ONGROUND))))return false;
    c={};c.player=b->pEdict;c.graph=vulpineGraphRevision;c.team=b->current_team;c.spawn=b->last_spawn_time;
    c.low=low;c.high=high;c.dir=dir;c.last=c.progress=b->f_think_time;
    turns[b-bots]={};
    return true;
}
inline bool aimRungs(bot_t* b,Vector& aim){
    auto& c=autoClimbs[b-bots];auto& v=b->pEdict->v;
    if(!climbLife(c,b) || !c.dir || !rung(c.low))return false;
    if(c.fromPost){
        if(VulpineAutomatic() || !indexOK(c.high))return false;
    }else if(!VulpineAutomatic() || !rung(c.high))return false;
    const float t=b->f_think_time;
    const auto lo=waypoints[c.low].origin,hi=waypoints[c.high].origin,at=standing(v);
    const bool attached=v.movetype==MOVETYPE_FLY;
    c.last=t;c.touched|=attached;
    Vector across=hi-lo;across.z=0;across=across.Normalize();
    const auto rem=(c.dir>0?hi:lo)-at;
    if((at-lo).Length2D()>153 || at.z<lo.z-58 || at.z>hi.z+88){c={};return false;}
    if(!attached && (v.flags&FL_ONGROUND) && std::fabs(rem.z)<17 && rem.Length2D()<40){
        b->current_wp=c.dir>0?c.high:c.low;b->branch_waypoint=-1;
        b->f_current_wp_deadline=t+BOT_WP_DEADLINE;b->f_navProblemStartTime=0;
        c.dir=0;c.retry=t+.65f;
        return false;
    }
    float dist=rem.Length();
    if(dist+4<c.best){c.best=dist;c.progress=t;}
    if(t-c.progress>1.45f){
        // A player or a buildable can close a dismount. Leave by the
        // other end once, then release to ordinary stuck recovery.
        if(!c.fromPost)VulpineBlocked(c.dir>0?c.low:c.high,rungStep(c.dir>0?c.low:c.high,c.dir),c.team,t);
        if(!attached || c.returning){
            c.dir=0;c.retry=t+1.15f;b->current_wp=-1;return false;
        }
        c.dir=-c.dir;c.returning=true;c.progress=t;c.best=1e6f;
    }
    Vector axis=across*float(c.dir), lateral=lo-at;
    lateral.z=0;lateral=lateral-across*DotProduct(lateral,across);
    // Square up to the face before leaving the top ledge. Hold one
    // heading even when the next sample is directly above the player.
    if(!attached && !c.touched && lateral.Length2D()>15){
        Vector to=(c.dir>0?lo:hi)-at;to.z=0;
        aim=lateral+across*std::clamp(DotProduct(to,across),-22.f,22.f);
    }else{
        aim=axis*65+lateral*(attached?.55f:1.65f);
        if(attached && (c.dir>0?at.z<hi.z-2:at.z>lo.z+8))aim.z=c.dir*110.f;
    }
    BotSetFacing(b,v.origin+v.view_ofs+aim);
    b->f_pause_time=b->f_duck_time=0;b->f_bunnyHopTime=b->f_dontEvadeTime=t+.29f;
    b->f_current_wp_deadline=t+BOT_WP_DEADLINE;b->branch_waypoint=-1;b->f_waypoint_drift=0;
    return true;
}
inline void pressRungs(bot_t* b,Vector aim){
    auto& v=b->pEdict->v;aim.z=0;
    const auto dir=aim.Normalize();
    b->f_vertical_speed=0;
    v.button&=~(IN_DUCK|IN_JUMP|IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT);
    directSpeed(b,dir*std::min(b->f_max_speed,155.f));
    if(v.movetype==MOVETYPE_FLY){
        bool facing=b->f_move_speed>85.f;
        b->f_side_speed=0;b->f_move_speed=facing?std::min(185.f,b->f_max_speed):0;
        if(facing)v.button|=IN_FORWARD;
    }else if(b->f_move_speed>125)v.button|=IN_FORWARD;
}
