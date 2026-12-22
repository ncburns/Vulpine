// SPDX-License-Identifier: GPL-2.0-or-later
// Included in namespace vulpine::ai.
// Dustbowl, second courtyard: from the lower sentry site to the upper
// resupply and back. The top node lies on the ledge, outside the stock
// 20-unit ladder radius. Finish the crossing even if a job changes.
struct LadderTrip {
    edict_t* who=nullptr;
    unsigned graph=0;
    float spawn=0,last=-20,progress=-20,started=0,height=0,retry=0;
    int dir=0;
    bool attached=false;
};
inline LadderTrip climbs[32]{};
inline bool ladderExit(bot_t* b,Vector& aim){
    if(!b->pEdict || b->current_team!=1 || b->pEdict->v.playerclass!=TFC_CLASS_ENGINEER ||
       b->bot_has_flag || b->nadePrimed || b->pEdict->v.health<=0)return false;
    auto& v=b->pEdict->v;const auto at=v.origin;
    if(at.x< -1200 || at.x> -1060 || std::fabs(at.y+1280)>80 || at.z< -116 || at.z>71 ||
       v.waterlevel || !vulpine::profiles::active(b) || padIndex(vulpine::profiles::map.defend(1))!=1 ||
       BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0)return false;
    // Bind to the actual layout, never to a waypoint number alone.
    if(!vulpine::profiles::usable(267,1) || !vulpine::profiles::usable(269,1) || !vulpine::profiles::usable(270,1) ||
       !(waypoints[267].flags&W_FL_LADDER) || !(waypoints[270].flags&W_FL_AMMO) ||
       (wp(267)-Vector(-1116,-1276,-76)).Length()>12 ||
       (wp(269)-Vector(-1096,-1269,36)).Length()>12 ||
       (wp(270)-Vector(-980,-1228,36)).Length()>12 ||
       WaypointRouteFromTo(267,270,1)!=269 || WaypointRouteFromTo(269,95,1)!=267)return false;
    auto& c=climbs[b-bots];const float t=b->f_think_time;
    if(c.who!=b->pEdict || c.graph!=vulpineGraphRevision || c.spawn!=b->last_spawn_time ||
       t<c.last || t>c.last+1.5f)c={b->pEdict,vulpineGraphRevision,b->last_spawn_time};
    if(t<c.retry)return false;
    const bool attached=v.movetype==MOVETYPE_FLY;
    if(!attached && v.movetype!=MOVETYPE_WALK)return false;
    int current=b->current_wp,dest=b->goto_wp;
    bool ascent=dest==269 || dest==270;
    if(!c.dir || t>c.last+.45f || (!attached && !c.attached && ascent!=(c.dir>0))){
        if(!attached && current!=267 && current!=269)return false;
        if(!attached && (ascent?at.x> -1105 && at.z>33:at.z< -60))return false;
        if(attached && (std::fabs(at.y+1280)>36 || std::fabs(at.x+1110)>20))return false;
        if(!vulpine::profiles::usable(dest,1) && !attached)return false;
        c.dir=ascent?1:-1;c.progress=c.started=t;c.height=at.z;c.attached=false;
    }
    c.last=t;c.attached=c.attached || attached;
    bool up=c.dir>0;
    if(!attached && ((up && at.z>=34 && at.x>=-1099) ||
       (!up && at.z<=-63 && at.x<=-1130 && (v.flags&FL_ONGROUND)))){
        b->current_wp=up?269:267;b->branch_waypoint=-1;
        b->f_current_wp_deadline=t+BOT_WP_DEADLINE;
        b->f_navProblemStartTime=0;c.dir=0;return false;
    }
    if((at.z-c.height)*c.dir>6){c.height=at.z;c.progress=t;}
    bool stuck=t-c.progress>1.45f || t-c.started>3.2f;
    // Don't insist on a blocked upper bag. Use the lower landing, then
    // give the normal supply planner a chance to find another source.
    if(stuck){
        if(up)supply[b-bots]={t+9,270,t+1};
        if(!attached || !up){c.dir=0;c.retry=t+1.25f;return false;}
        c.dir=-1;up=false;c.height=at.z;c.progress=c.started=t;
    }
    float dy=std::clamp(-1280.f-at.y,-66.f,66.f);
    float dx=up?65.f:-65.f;
    // Align to the center first, then stay on one side of the plane.
    if(!attached && !c.attached && std::fabs(dy)>18)dx=up?std::clamp(-1138.f-at.x,-27.f,27.f):
                                                          std::clamp(-1091.f-at.x,-27.f,27.f);
    aim=Vector(dx,dy*(attached?.34f:1.4f),attached && (up?at.z<34:at.z> -58)?(up?108.f:-108.f):0.f);
    BotSetFacing(b,at+v.view_ofs+aim);
    b->f_pause_time=b->f_duck_time=0;b->f_dontEvadeTime=b->f_bunnyHopTime=t+.26f;
    b->f_current_wp_deadline=t+BOT_WP_DEADLINE;b->branch_waypoint=-1;
    b->f_waypoint_drift=0;
    return true;
}
inline void ladderInput(bot_t* b,Vector aim){
    auto& v=b->pEdict->v;
    const float yaw=v.v_angle.y*.01745329252f;
    auto desired=Vector(aim.x,aim.y,0).Normalize();
    float face=desired.x*std::cos(yaw)+desired.y*std::sin(yaw);
    float side=desired.x*std::sin(yaw)-desired.y*std::cos(yaw);
    v.button&=~(IN_FORWARD|IN_BACK|IN_DUCK|IN_JUMP|IN_MOVELEFT|IN_MOVERIGHT);
    b->f_vertical_speed=0;
    if(v.movetype==MOVETYPE_FLY){
        // GoldSrc ladder physics reads the button bits and view direction.
        // Do not hold forward against a rung while facing the wrong way.
        b->f_side_speed=0;b->f_move_speed=0;
        if(aim.x<0 && v.origin.z< -57){
            Vector clearOfWall=v.origin-Vector(49,0,0);
            TraceResult tr{};
            g_engfuncs.pfnTraceHull(v.origin,clearOfWall,0,1,b->pEdict,&tr);
            if(!tr.fStartSolid && !tr.fAllSolid && tr.flFraction>=1 && floorAt(b,clearOfWall)){
                v.button|=IN_JUMP;return;
            }
        }
        if(face>.7f){v.button|=IN_FORWARD;b->f_move_speed=std::min(185.f,b->f_max_speed);}
    }else{
        float speed=std::min(b->f_max_speed,150.f);
        b->f_move_speed=speed*face;b->f_side_speed=speed*side;
        if(face>.8f)v.button|=IN_FORWARD;
    }
}
