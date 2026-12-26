// Modified for Vulpine on 2026-12-24.
// SPDX-License-Identifier: GPL-2.0-or-later
inline void readGates(bot_t* b){
    if(!gateObjective(b) || !g_engfuncs.pfnFindEntityByString)return;
    auto& a=assembly;auto& c=gateTime::clock;
    const int home=gateOrigin(),goal=dualGate()?vulpine::profiles::map.home[0]:bluePad();
    if(!indexOK(home)||!indexOK(goal))return;
    const float t=b->f_think_time;
    // Script switches at gates_open invalidate navigation costs, not the
    // closed bounds of a brush. Preserve them through the entire lift.
    if(a.level!=gateTime::level || a.home!=home ||
       t<a.last || (c.opening>a.release+3.f && a.release>=0)) {
        a=GateGroup{};a.level=gateTime::level;a.home=home;
    }
    a.graph=vulpineGraphRevision;a.last=t;
    if(a.count || t<a.next)return;
    a.next=t+.25f;
    if(t>std::max(c.pendingUntil,c.opening)+1.f)return;
    for(const char* cls:{"func_door","func_wall_toggle"}){
        edict_t* e=nullptr;
        while(a.count<12 && (e=FIND_ENTITY_BY_CLASSNAME(e,cls)) && !FNullEnt(e)){
            Vector axis;bool match=false;
            if(c.opening>t)match=gateSide(e,c.stage,goal,axis);
            if(match)a.release=c.opening;
            if(!match && c.map==gateTime::Other && c.pendingUntil>=t){
                for(int i=0;i<c.outputCount;i++){
                    const auto& out=c.outputs[i];
                    if(out.release>t && gateSide(e,-1,goal,axis,out.name)){
                        match=true;a.release=out.release;break;
                    }
                }
            }
            if(match)a.doors[a.count++]={e,e->serialnumber,e->v.absmin,e->v.absmax,axis};
        }
    }
}
// Dustbowl's two opening doors share a target name, but the ladder
// tunnel has no sightline to the gun on the ledge. Identify the direct
// opening by its closed bounds, independent of spawn, FWP and brush order.
inline int dustRifleLane(){
    if(gateTime::clock.map!=gateTime::Dust || gateTime::clock.stage!=0)return -1;
    for(int i=0;i<assembly.count;i++){
        const auto& d=assembly.doors[i];
        const Vector mid=(d.low+d.high)*.5f;
        if(d.axis.x>.9f && (mid-Vector(-2216,2368,-408)).Length()<28 && d.blocked())return i;
    }
    return -1;
}
// Choose different gate lanes before looking for targets. Reaching a
// useful viewpoint never entitles us to a shot through a solid brush.
inline bool gateRifle(bot_t* b){
    const auto& v=b->pEdict->v;
    if(v.playerclass!=TFC_CLASS_SNIPER || b->current_team || b->bot_has_flag ||
       b->nadePrimed || v.movetype==MOVETYPE_FLY || v.waterlevel || !rifleAmmo(b) ||
       !assembling(b) || botdontshoot || botdontmove || b->f_blinded_time>b->f_think_time ||
       BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0)return false;
    const int slot=int(b-bots);
    if(gunLocks[slot].valid(b))return false;
    int rank=0,count=0,first=-1;
    for(int j=0;j<32;j++){
        const auto& m=bots[j];
        if(!m.is_used || m.current_team || !m.pEdict || m.pEdict->free ||
           m.pEdict->v.playerclass!=TFC_CLASS_SNIPER || m.bot_has_flag ||
           m.pEdict->v.health<=0 || m.pEdict->v.deadflag!=DEAD_NO)continue;
        if(first<0)first=j;
        ++count;if(j<slot)++rank;
    }
    const Vector at=standing(v);
    // The first Sniper may already be deep in one entrance by the
    // time a second spawns. Assign later arrivals around that position,
    // rather than asking both to exchange places in a narrow tunnel.
    const int direct=dustRifleLane();
    int lead=0;float closest=1e8f;
    if(direct<0 && count>1 && first>=0){
        for(int i=0;i<assembly.count;i++){
            const auto& d=assembly.doors[i];
            if(!d.blocked() || std::fabs(d.axis.z)>.5f)continue;
            const auto delta=(d.low+d.high)*.5f-bots[first].pEdict->v.origin;
            if(delta.Length()<closest){lead=i;closest=delta.Length();}
        }
    }
    int pick=-1;float best=1e8f;
    for(int i=0;i<assembly.count;i++){
        const auto& d=assembly.doors[i];if(!d.blocked() || std::fabs(d.axis.z)>.5f)continue;
        const Vector diff=(d.low+d.high)*.5f-at;
        // The closed ladder passage ends 96 units farther forward.
        // Allow a Sniper already waiting there to return to the fork.
        const float behind=(rank || i==direct)?144.f:18.f;
        if(std::fabs(diff.z)>285 || DotProduct(diff,d.axis)<-behind || diff.Length2D()>1850)continue;
        float score=diff.Length2D();
        if(direct>=0){
            if(i==direct)score-=2500;
        }else if(count>1 && i==(lead+rank)%assembly.count)score-=2000;
        if(score<best){best=score;pick=i;}
    }
    if(pick<0)return false;
    const auto& d=assembly.doors[pick];
    Vector mid=(d.low+d.high)*.5f;
    const Vector axis=d.axis,side(-axis.y,axis.x,0);
    const Vector size=d.high-d.low;
    const float margin=.5f*(std::fabs(axis.x)*size.x+std::fabs(axis.y)*size.y);
    const float width=.5f*(std::fabs(axis.y)*size.x+std::fabs(axis.x)*size.y);
    const float lane=std::min(54.f,std::max(0.f,width-25.f));
    const int row=rank/assembly.count;
    Vector spot=mid-axis*(margin+67.f);
    // Step under the lintel. Once a gun is visible, backFromGate
    // finds the farthest clear shot. Only the normal lock can fire.
    if(pick==direct)spot=mid-axis*(margin+33.f+40.f*(rank/2))+side*(rank%2?-25.f:12.f);
    else if(count>assembly.count)spot=spot+side*(row%2?lane:-lane);
    spot.z=at.z;
    Vector delta=spot-at;
    if(delta.Length2D()>280 || (delta.Length2D()>16 && !walkway(b,at,at+delta.Normalize()*std::min(78.f,delta.Length2D())))){
        // Route to a reachable waypoint on our side, never the door itself.
        if(!indexOK(b->current_wp))return false;
        int via=-1;float cost=320;
        for(int j=0;j<num_waypoints;j++){
            const Vector p=wp(j);
            float dist=(p-spot).Length();
            if(dist>=cost || DotProduct(mid-p,axis)<margin+28 || !normal(j) ||
               !WaypointAvailable(j,0) || !route(b->current_wp,j,0) ||
               VulpineHazard(p-Vector(0,0,36)))continue;
            via=j;cost=dist;
        }
        if(!indexOK(via) || (wp(via)-at).Length()<30)return false;
        return go(b,via);
    }
    if(!grounded(b))return false;
    b->f_current_wp_deadline=b->f_think_time+BOT_WP_DEADLINE;
    b->f_bunnyHopTime=b->f_think_time+.3f;
    b->f_move_speed=b->f_side_speed=0;
    b->f_view_change_time=b->f_think_time+.3f;
    b->pEdict->v.button&=~(IN_JUMP|IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT);
    if(delta.Length2D()>16)steer(b,spot,std::min(204.f,delta.Length2D()*3),false);
    BotSetFacing(b,pick==direct && delta.Length2D()<120 ? Vector(-1866,2211,-220) : at+axis*380+Vector(0,0,35));
    return true;
}
// Keep the middle of each entrance open. Snipers do not occupy one
// of the waiting positions, even when they join the team late.
inline int blueQueueOrder(const bot_t* b){
    int rank=0;
    for(const auto& o:bots){
        if(&o==b)break;
        if(o.is_used && !o.current_team && o.pEdict && !o.pEdict->free &&
           o.pEdict->v.playerclass!=TFC_CLASS_SNIPER)++rank;
    }
    return rank;
}
// At Dustbowl's first fork the rear of the direct gate is a wall.
// Wait in the wide room, leaving both bends of the approach clear.
// Stay between spawn rows and away from the flag pedestal.
inline bool dustQueueSpot(int rank,Vector at,Vector& target){
    if(dustRifleLane()<0 || at.x< -3024 || at.x> -2100 || at.y<2290 || at.y>2900 ||
       std::fabs(at.z+428)>48)return false;
    static constexpr int posts[][2]={
        {-2620,2470},{-2690,2842},{-2750,2350},{-2608,2590},
        {-2860,2468},{-2590,2842},{-2670,2350},{-2800,2842},
        {-2890,2590},{-2732,2470},{-2860,2350},{-2770,2590}
    };
    if(rank<0 || rank>=int(sizeof(posts)/sizeof(posts[0])))return false;
    target=Vector(posts[rank][0],posts[rank][1],-428);
    if(at.x> -2580){
        if(at.x> -2400 && at.y<2688)target=Vector(-2360,2740,-428);
        else target=Vector(-2656,2752,-428);
    }
    return true;
}
inline float queueDepth(int rank){return 416.f+float((rank/2)%4)*64.f;}
inline float queueOffset(int rank){
    return (rank%2?-1.f:1.f)*(108.f+float((rank/8)%3)*72.f);
}
inline bool stageAway(bot_t* b){
    if(!assembling(b) || b->pEdict->v.waterlevel || b->pEdict->v.movetype==MOVETYPE_FLY)return false;
    auto& v=b->pEdict->v;
    const Vector at=standing(v);
    int pick=-1;float best=1e8f,depth=0,lateral=0;
    for(int i=0;i<assembly.count;i++){
        const auto& d=assembly.doors[i];if(!d.blocked())continue;
        Vector mid=(d.low+d.high)*.5f,diff=mid-at;
        if(std::fabs(diff.z)>275)continue;
        float along=DotProduct(diff,d.axis);
        Vector side(-d.axis.y,d.axis.x,0);
        float across=DotProduct(diff,side);
        if(std::fabs(d.axis.z)>.5f){along=diff.Length2D();across=0;}
        if(along< -22 || along>720 || std::fabs(across)>485)continue;
        float score=diff.Length2D();
        if(score<best){pick=i;best=score;depth=along;lateral=across;}
    }
    if(pick<0)return false;
    const auto& d=assembly.doors[pick];
    const int slot=blueQueueOrder(b);
    if(v.playerclass==TFC_CLASS_SNIPER && !b->bot_has_flag && rifleAmmo(b))return true;
    Vector target;
    const bool fork=dustQueueSpot(slot,at,target);
    const float setback=queueDepth(slot);
    if(!fork && depth>setback+65)return false;
    Vector axis=d.axis;
    if(std::fabs(axis.z)>.5f){
        axis=(d.low+d.high)*.5f-at;axis.z=0;
        if(axis.Length()<1)axis=Vector(1,0,0);else axis=axis.Normalize();
    }
    Vector side(-axis.y,axis.x,0);
    if(!fork){
        const float lane=queueOffset(slot);
        target=at+axis*(depth-setback)+side*std::clamp(lateral+lane,-290.f,290.f);
        Vector off=target-wp(assembly.home);
        if(off.Length2D()<143)target=target+side*(DotProduct(off,side)<0?-158.f:158.f);
    }
    v.button&=~(IN_JUMP|IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT);
    b->f_current_wp_deadline=b->f_think_time+BOT_WP_DEADLINE;
    b->f_bunnyHopTime=b->f_think_time+.30f;
    b->f_move_speed=b->f_side_speed=0;
    if(!grounded(b))return true;
    // Try an offset first. Stop at a safe shoulder if a side wall
    // blocks the preferred spot, instead of backing up indefinitely.
    const bool close=depth<setback-25;
    const float drift=DotProduct(target-at,side);
    for(auto next:{target,at+side*drift,close?at-axis*58.f:at}){
        Vector delta=next-at;
        if(delta.Length2D()<14){
            if((target-at).Length2D()<14 || !close)break;
            continue;
        }
        if(delta.Length2D()>84)next=at+delta.Normalize()*84;
        if(!walkway(b,at,next) || !spaceAt(b,next,.22f,45.f))continue;
        steer(b,next,std::min(192.f,delta.Length2D()*3),false);break;
    }
    if(!b->enemy.ptr)BotSetFacing(b,(d.low+d.high)*.5f);
    return true;
}
struct CoverSlot {
    int id=-1,team=-1,goal=-1;
    float next=-1,until=-1;
    bool heavy=false;
    Vector anchor{0,0,0};
    int sight=-1;
};
inline CoverSlot coverSlot[32]{};
inline int flagHeavy(int tm,Vector at){
    struct Guard {unsigned graph=0;int id=-1,anchor=-1;};
    static Guard assigned[2]{};
    if(tm<0 || tm>1)return -1;
    auto& saved=assigned[tm];
    const int anchor=usesDamLayout()?stageIndex():vulpine::profiles::map.defend(tm);
    float best=1e8f;int pick=-1;
    for(int i=0;i<32;i++){
        const auto& o=bots[i];auto* e=o.pEdict;
        if(!o.is_used || !e || e->free || o.current_team!=tm || o.bot_has_flag ||
           e->v.playerclass!=TFC_CLASS_HWGUY || e->v.health<=0 || e->v.deadflag!=DEAD_NO ||
           !indexOK(o.current_wp) || e->v.waterlevel>1)continue;
        if(saved.graph==vulpineGraphRevision && saved.anchor==anchor && saved.id==i)return i;
        float d=(at-e->v.origin).Length();
        if(d<best){best=d;pick=i;}
    }
    saved={vulpineGraphRevision,pick,anchor};
    return pick;
}
inline int frontPost(bot_t* b,Vector at,int goal,bool heavy){
    const int me=int(b-bots),tm=b->current_team;
    auto& s=coverSlot[me];const float t=b->f_think_time;
    if(s.team==tm && s.goal==goal && s.heavy==heavy && (s.anchor-at).Length()<85 &&
       t<s.next && s.next<t+2 && indexOK(s.id) && WaypointAvailable(s.id,tm))return s.id;
    s={-1,tm,goal,t+(heavy?.34f:.94f),t+1.2f,heavy,at};
    Vector axis=wp(goal)-at;axis.z=0;
    if(axis.Length2D()<42)return -1;
    axis=axis.Normalize();
    const Vector side(-axis.y,axis.x,0);
    const Vector dest=at+axis*(heavy?135.f:550.f+84*(me%4))+side*(heavy?0.f:110.f*(me%5-2));
    float best=1e8f;
    for(int i=0;i<num_waypoints;++i){
        if(!normal(i) || !WaypointAvailable(i,tm) || (waypoints[i].flags&W_FL_WALK))continue;
        const Vector p=wp(i),off=p-at;
        const float d=off.Length2D();
        if(std::fabs(off.z)>205 || (heavy?(d<75 || d>315):
           (d>1120 || DotProduct(off,axis)<345 || (p-wp(goal)).Length2D()<175)))continue;
        float rank=(p-dest).Length()+.08f*(p-b->pEdict->v.origin).Length();
        if(rank>=best)continue;
        if(!heavy)for(int k=0;k<32;k++)if(k!=me && coverSlot[k].team==tm &&
            coverSlot[k].until>t && indexOK(coverSlot[k].id) &&
            (wp(coverSlot[k].id)-p).Length2D()<135)rank+=420;
        if(rank>=best || (heavy && !clear(p+Vector(0,0,20),at+Vector(0,0,13))) ||
           !route(b->current_wp,i,tm) || !floorAt(b,p))continue;
        best=rank;s.id=i;
    }
    return s.id;
}
inline bool redPressureClass(const bot_t* b){
    if(b->current_team!=1)return false;
    switch(b->pEdict->v.playerclass){
    case TFC_CLASS_SPY:case TFC_CLASS_PYRO:case TFC_CLASS_MEDIC:return true;
    case TFC_CLASS_SOLDIER:{
        int before=0;
        for(const auto& o:bots){
            if(&o==b)break;
            if(o.is_used && o.current_team==1 && o.pEdict &&
               o.pEdict->v.playerclass==TFC_CLASS_SOLDIER)++before;
        }
        return !(before%2);
    }
    default:return false;
    }
}
// Drive toward the furthest legal approach to the other side. On two-flag
// maps the other team's scoring pad is the Blue end of the field.
inline bool postRefill(bot_t* b,Vector post,float radius);
inline bool pressForward(bot_t* b,int goal,bool choke=false){
    if((!choke && !redPressureClass(b)) || !indexOK(goal) || b->pEdict->v.health<20 ||
       BufferedJobIndex(b,JOB_PICKUP_FLAG)>=0)return false;
    const int me=int(b-bots);auto& s=coverSlot[me];float t=b->f_think_time;
    if(s.team!=1 || s.goal!=goal || s.heavy || s.next<=t || t+4<s.next ||
       !indexOK(s.id) || !WaypointAvailable(s.id,1)){
        s={-1,1,goal,t+1.6f,t+2,false,wp(goal)};
        // Prefer the first junction on the attacking route on the
        // defender side of the gate. Other front-line roles go farther.
        int via=-1;
        if(choke){
            int to=blueObjective(b)?bluePad():vulpine::profiles::map.home[0];
            int cursor=goal;float travel=0;
            for(int k=0;k<72 && indexOK(to) && indexOK(cursor) && cursor!=to;k++){
                int next=WaypointRouteFromTo(cursor,to,0);
                if(!indexOK(next) || next==cursor || !WaypointAvailable(next,0))break;
                travel+=(wp(next)-wp(cursor)).Length2D();cursor=next;
                if(travel>720 && normal(cursor) && WaypointAvailable(cursor,1)){
                    via=cursor;
                    if(travel>1200 || (waypoints[cursor].flags&W_FL_PATHCHECK))break;
                }
            }
        }
        float best=1e8f;
        for(int i=0;i<num_waypoints;i++){
            if(!normal(i) || !WaypointAvailable(i,1) || (waypoints[i].flags&W_FL_WALK))continue;
            const Vector p=wp(i);
            float d=(p-wp(goal)).Length();
            if(d<265 || std::fabs(p.z-wp(goal).z)>520)continue;
            float score=std::fabs(d-(450+85*(me%4)))+.11f*(p-b->pEdict->v.origin).Length();
            if(choke)score=(indexOK(via)?(wp(via)-p).Length():std::fabs(d-1080.f))+
                .08f*(p-b->pEdict->v.origin).Length()+(clear(p+Vector(0,0,15),wp(goal))?0:85);
            if(score>=best)continue;
            for(int k=0;k<32;k++)if(k!=me && coverSlot[k].team==1 && coverSlot[k].until>t &&
                indexOK(coverSlot[k].id) && (wp(coverSlot[k].id)-p).Length()<180)score+=385;
            if(score>=best || !route(b->current_wp,i,1) || !floorAt(b,p))continue;
            best=score;s.id=i;
        }
    }
    if(!indexOK(s.id))return false;
    b->f_pause_time=0;
    if(postRefill(b,wp(s.id),142))return true;
    if((b->pEdict->v.origin-wp(s.id)).Length()>50)return go(b,s.id);
    BotSetFacing(b,wp(goal)+Vector(0,0,20));b->f_move_speed=b->f_side_speed=0;
    b->f_current_wp_deadline=t+BOT_WP_DEADLINE;
    return true;
}
// Store actual arrivals. A distant defender who never reached their
// assignment must not turn around and run back to an open gate.
struct FirstLine {
    const edict_t *who=nullptr;
    int serial=0,home=-1,pad=-1,slot=-1;
    unsigned level=0,graph=0;
    float spawn=0,at=0;
    ReleaseDoor door{};
    Vector post{0,0,0};
    bool active=false;
};
inline FirstLine guards[32]{};
inline void checkIn(bot_t* b,int slot,Vector p,const ReleaseDoor& door){
    if(b->current_team!=1 || !door.blocked() || !grounded(b) ||
       (standing(b->pEdict->v)-p).Length()>162)return;
    guards[b-bots]={b->pEdict,b->pEdict->serialnumber,blueStand(),bluePad(),slot,
        gateTime::level,vulpineGraphRevision,b->last_spawn_time,b->f_think_time,door,p,false};
}
inline bool openingFight(bot_t* b){
    auto& g=guards[b-bots];auto& v=b->pEdict->v;
    if(!g.who)return false;
    if(g.who!=b->pEdict || g.serial!=b->pEdict->serialnumber || g.spawn!=b->last_spawn_time ||
       v.deadflag!=DEAD_NO || v.health<=0 || b->current_team!=1 || specialist(b) ||
       v.playerclass==TFC_CLASS_DEMOMAN || b->f_think_time<g.at ||
       g.level!=gateTime::level || g.graph!=vulpineGraphRevision || g.home!=blueStand() ||
       g.pad!=bluePad() || !indexOK(g.slot) || !blueObjective(b)){
        g=FirstLine{};return false;
    }
    if(g.door.blocked())return false;
    if(!g.active){
        if((standing(v)-g.post).Length()>330){g=FirstLine{};return false;}
        g.active=true;
    }
    if(b->bot_has_flag || b->sentryThrow.gun || b->nadePrimed || v.waterlevel ||
       v.movetype==MOVETYPE_FLY || BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0 ||
       BufferedJobIndex(b,JOB_GET_UNSTUCK)>=0 || BufferedJobIndex(b,JOB_BIN_GRENADE)>=0)return false;
    const Vector here=standing(v),delta=g.post-here;
    b->f_pause_time=0;b->branch_waypoint=-1;
    // Fight within the pocket, letting the normal combat loop aim and
    // strafe. When contact breaks, face the breach again.
    if(postRefill(b,g.post,285))return true;
    if(delta.Length()>145 && indexOK(b->current_wp) && route(b->current_wp,g.slot,1))
        return go(b,g.slot);
    b->f_current_wp_deadline=b->f_think_time+BOT_WP_DEADLINE;
    b->f_move_speed=b->f_side_speed=0;
    if(!b->enemy.ptr){
        if(delta.Length()>52 && walkway(b,here,g.post))steer(b,g.post,b->f_max_speed,false);
        BotSetFacing(b,(g.door.low+g.door.high)*.5f);
    }
    return true;
}
struct ScreenPost{
    unsigned graph=0;
    int slot=-1,door=-1;
    float review=0;
    const edict_t* who=nullptr;
};
inline ScreenPost screens[32]{};
inline bool gateScreen(bot_t* b){
    if(b->current_team!=1 || !blueObjective(b) || assembly.home!=blueStand() ||
       assembly.graph!=vulpineGraphRevision || !assembly.count || !indexOK(b->current_wp))return false;
    bool closed=false;
    for(int i=0;i<assembly.count;i++)closed|=assembly.doors[i].blocked();
    if(!closed)return false;
    const int me=int(b-bots);
    auto& s=screens[me];
    const float now=b->f_think_time;
    if(s.who!=b->pEdict || s.graph!=vulpineGraphRevision || now>=s.review || now+1.4f<s.review ||
       s.door>=assembly.count || (s.door>=0 && !assembly.doors[s.door].blocked())){
        s={vulpineGraphRevision,-1,-1,now+.85f+.07f*(me%5),b->pEdict};
        float best=1e8f;
        for(int k=0;k<assembly.count;k++){
            auto& d=assembly.doors[k];if(!d.blocked())continue;
            const Vector mid=(d.low+d.high)*.5f;
            Vector side(-d.axis.y,d.axis.x,0);
            for(int i=0;i<num_waypoints;i++){
                int flags=waypoints[i].flags;
                if((!normal(i) && (flags&~(W_FL_PATHCHECK|W_FL_TEAM_SPECIFIC|W_FL_TEAM))) ||
                   (flags&W_FL_WALK) || !WaypointAvailable(i,1))continue;
                const Vector p=wp(i),diff=p-mid;
                float depth=DotProduct(diff,d.axis),offset=DotProduct(diff,side);
                if(depth<225 || depth>565 || std::fabs(offset)>330 || std::fabs(diff.z)>188)continue;
                float score=std::fabs(depth-322)+.53f*std::fabs(offset-((me%3)-1)*108)+
                    (k==me%assembly.count?0:75);
                if(score>=best)continue;
                bool occupied=false;
                for(int j=0;j<32;j++){
                    const auto& o=bots[j];
                    if(j==me || !o.is_used || o.current_team!=1 || !o.pEdict || o.pEdict->free)continue;
                    if(engineer(&o) && ((o.pEdict->v.origin-p).Length()<206 ||
                       (liveGun(&o) && (o.sentry_edict->v.origin-p).Length()<210))){occupied=true;break;}
                    const auto& q=screens[j];
                    if(q.who==o.pEdict && q.graph==s.graph && q.review>now && indexOK(q.slot) &&
                       (wp(q.slot)-p).Length()<112)score+=390;
                }
                if(occupied || score>=best || VulpineHazard(p-Vector(0,0,36)) ||
                   !floorAt(b,p) || !route(b->current_wp,i,1))continue;
                best=score;s.slot=i;s.door=k;
            }
        }
    }
    if(!indexOK(s.slot) || !WaypointAvailable(s.slot,1))return false;
    auto& d=assembly.doors[s.door];
    checkIn(b,s.slot,wp(s.slot),d);
    if(postRefill(b,wp(s.slot),384))return true;
    b->f_pause_time=0;
    if((standing(b->pEdict->v)-wp(s.slot)).Length()>45)return go(b,s.slot);
    BotSetFacing(b,(d.low+d.high)*.5f);
    b->f_move_speed=b->f_side_speed=0;b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
    return true;
}
// A Heavy holding a loose flag already stands between it and the attackers.
// Face the nearest visible stretch of their approach, not the item behind
// him. Use the attacker's route so one-way exits point the correct way.
inline Vector guardView(bot_t* b,int post,int source){
    const auto& v=b->pEdict->v;
    auto &s=coverSlot[b-bots];
    if(!indexOK(s.sight)){
        const Vector eye=v.origin+v.view_ofs;
        const int attackers=1-b->current_team;
        const Vector toward=wp(source)-eye;
        s.sight=source;
        float best=1e8f;
        int cursor=source;
        for(int n=0;n<100 && indexOK(cursor) && cursor!=post;++n){
            Vector p=wp(cursor)+Vector(0,0,16);
            Vector d=p-eye;
            float ahead=d.x*toward.x+d.y*toward.y;
            float length=d.Length2D();
            if(ahead>0 && length>130 && length<950 && std::fabs(d.z)<240){
                float score=std::fabs(length-390.f)+.4f*std::fabs(d.z);
                if(score<best && clear(eye,p)){best=score;s.sight=cursor;}
            }
            int next=WaypointRouteFromTo(cursor,post,attackers);
            if(!indexOK(next) || next==cursor || !WaypointAvailable(next,attackers))break;
            cursor=next;
        }
    }
    Vector look=wp(s.sight)+Vector(0,0,16);
    if(s.sight==source)look.z=v.origin.z+v.view_ofs.z;
    return look;
}
inline bool defensiveLine(bot_t* b){
    const int tm=b->current_team;
    if(tm<0 || tm>1 || specialist(b) || b->pEdict->v.playerclass==TFC_CLASS_DEMOMAN ||
       (!usesDamLayout() && !vulpine::profiles::active(b)))return false;
    const auto& map=vulpine::profiles::map;
    const bool assault=blueObjective(b);
    if(tm==1){
        if(assault && gateScreen(b))return true;
        int towardBlue=assault?blueStand():map.goal[0];
        if(!indexOK(towardBlue))towardBlue=map.home[1];
        if(pressForward(b,towardBlue))return true;
    }
    if(assault?tm!=1:!indexOK(map.defend(tm)))return false;
    const int home=assault?blueStand():map.home[1-tm];
    const bool ctf=!assault && map.kind==vulpine::profiles::Capture;
    const int goal=ctf?map.goal[1-tm]:home;
    if(!indexOK(goal) || !indexOK(home))return false;
    Vector at(0,0,0);bool located=false,carried=false;
    if(assault && unclaimedDrop(b)){at=duty.at;located=true;}
    const auto& flag=vulpine::profiles::carried[1-tm];
    if(!located && !usesDamLayout() && flag.valid()){
        auto* holder=flag.e->v.owner;
        if(holder && !holder->free && holder->v.team==2-tm && holder->v.health>0){
            at=holder->v.origin;located=carried=true;
        }else if(flag.dropped()){at=flag.e->v.origin;located=true;}
    }
    if(!located)for(auto& o:bots)if(o.is_used && o.current_team==1-tm && o.bot_has_flag &&
       o.pEdict && !o.pEdict->free && o.pEdict->v.health>0){at=o.pEdict->v.origin;located=carried=true;break;}
    // A human carrier on the original dam layout has no entry in bots[].
    if(!located && usesDamLayout() && g_engfuncs.pfnFindEntityByString){
        edict_t* item=nullptr;
        while((item=FIND_ENTITY_BY_CLASSNAME(item,"item_tfgoal")) && !FNullEnt(item)){
            auto* owner=item->v.owner;
            if(item->v.impulse!=300+home || !owner || owner->free || owner->v.team!=1 || owner->v.health<=0)continue;
            at=owner->v.origin;located=carried=true;break;
        }
    }
    const bool hw=b->pEdict->v.playerclass==TFC_CLASS_HWGUY;
    const bool heavy=hw && flagHeavy(tm,located?at:wp(home))==int(b-bots);
    if(hw && tm==1 && !heavy)return pressForward(b,goal,true);
    if(ctf && heavy && !located){at=wp(home);located=true;}
    if(!located || (!(ctf && heavy) && (at-wp(home)).Length()<100))return false;
    if(ctf && !heavy && (b->pEdict->v.origin-at).Length()>800)return false;
    const int id=frontPost(b,at,goal,heavy);
    if(!indexOK(id))return false;
    b->f_pause_time=0;
    if(!carried && postRefill(b,wp(id),116))return true;
    if((b->pEdict->v.origin-wp(id)).Length()>48)return go(b,id);
    b->f_current_wp_deadline=b->f_think_time+BOT_WP_DEADLINE;
    b->f_move_speed=b->f_side_speed=0;
    duckInCover(b);
    if(heavy && !carried)BotSetFacing(b,guardView(b,id,goal));
    else BotSetFacing(b,(heavy?at:wp(goal))+Vector(0,0,18));
    return true;
}
// An empty stand is never an objective. Only the elected retriever breaks
// off from the attack. The others push through along their normal routes.
inline bool objectivePlay(bot_t* b){
    if(b->bot_has_flag || !indexOK(b->current_wp) || b->nadePrimed)return false;
    auto& v=b->pEdict->v;
    if(v.waterlevel || v.movetype==MOVETYPE_FLY || b->enemy.ptr || b->sentryThrow.gun ||
       BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0 || BufferedJobIndex(b,JOB_GET_UNSTUCK)>=0 ||
       BufferedJobIndex(b,JOB_BIN_GRENADE)>=0 || BufferedJobIndex(b,JOB_USE_TELEPORT)>=0 ||
       BufferedJobIndex(b,JOB_PUSH_BUTTON)>=0)return false;
    if(defensiveLine(b))return true;
    if(!blueObjective(b) || b->current_team || !indexOK(blueStand()) || !indexOK(bluePad()))return false;
    if(!b->current_team && recoveryOwner(b)){
        if(buildingHere(b))return false;
        const Vector delta=duty.at-standing(v);
        if(delta.Length()<310 && std::fabs(delta.z)<58 &&
           walkway(b,standing(v),standing(v)+Vector(delta.x,delta.y,0))){
            b->f_pause_time=0;steer(b,duty.at,b->f_max_speed);return true;
        }
        // Close the gap to a visible flag at home even if the stock
        // pickup job has not acquired it. Never wait on an empty stand.
        if(!unclaimedDrop(b) && delta.Length2D()>112 && delta.Length2D()<860 &&
           b->f_think_time-duty.progress<2.2f && indexOK(duty.home) &&
           route(b->current_wp,duty.home,0)){
            b->f_pause_time=0;
            return go(b,duty.home);
        }
        return false;
    }
    if(specialist(b) || pipeDuty(b) || gateRun(b))return false;
    // A launch already has a carrier. Do not replace the setup with
    // the field team's generic forward order as the Demoman leaves home.
    if(!b->current_team && v.playerclass==TFC_CLASS_DEMOMAN){
        if(boostTeam.demo==b)return false;
        for(auto& mate:bots)if(mate.is_used && !mate.current_team && mate.bot_has_flag &&
            mate.pEdict && mate.pEdict->v.health>0)return false;
    }
    const bool nearby=unclaimedDrop(b) && (duty.at-v.origin).Length()<670;
    if(nearby || (v.origin-wp(blueStand())).Length()<460 || b->goto_wp==blueStand()){
        b->f_pause_time=0;return go(b,bluePad());
    }
    return false;
}
inline bool purposefulFeet(bot_t* b){
    auto& v=b->pEdict->v;
    if(v.waterlevel || v.movetype==MOVETYPE_FLY)return false;
    if(!blueObjective(b)){
        if(!vulpine::profiles::active(b))return false;
        for(auto& item:vulpine::profiles::carried)
            if(item.dropped() && (v.origin-item.e->v.origin).Length()<545)return true;
        return !b->bot_has_flag && std::hypot(b->f_move_speed,b->f_side_speed)<105.f;
    }
    if(assembling(b) || (duty.item && waitingItem(duty.item) && (v.origin-duty.at).Length()<545))return true;
    if(liveGun(b) && (v.origin-b->sentry_edict->v.origin).Length()<155)return true;
    return !b->bot_has_flag && !b->enemy.ptr && (std::hypot(b->f_move_speed,b->f_side_speed)<125 ||
        (indexOK(b->goto_wp) && (v.origin-wp(b->goto_wp)).Length2D()<116));
}

// Ordinary runners clear the return point. A specialist passing a loose
// flag takes the unobstructed shoulder, leaving a lane for the retriever.
// Even a non-carrier job can steer through a flag touch. If the route
// actually intersects the pickup, skirt it on dry ground. Never cancel
// the movement of a carrier, a committed jump or an emergency escape.
inline void skirtFlag(bot_t* b){
    auto& v=b->pEdict->v;
    if(v.playerclass!=TFC_CLASS_SPY || b->current_team || b->bot_has_flag ||
       b->nadePrimed || v.waterlevel || v.movetype==MOVETYPE_FLY || !grounded(b) ||
       state[b-bots].mode!=Free || state[b-bots].assisting || v.button&IN_USE ||
       BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0)return;
    auto* item=blueObjective(b) && duty.level==gateTime::level && duty.home==blueStand() &&
        duty.item && duty.item->serialnumber==duty.serial?duty.item:nullptr;
    const auto& drop=vulpine::profiles::carried[0];
    if(!item && drop.dropped())item=drop.e;
    if(!waitingItem(item))return;
    const Vector at=standing(v);
    Vector rel=item->v.origin-at;
    if(std::fabs(rel.z)>58 || rel.Length2D()>116.f || rel.Length2D()<1.f)return;
    rel.z=0;
    float angle=v.v_angle.y*.01745329252f;
    const Vector f(std::cos(angle),std::sin(angle),0),r(f.y,-f.x,0);
    Vector wish=f*b->f_move_speed+r*b->f_side_speed;
    if(wish.Length2D()<10)wish=Vector(v.velocity.x,v.velocity.y,0);
    const float speed=wish.Length2D();
    if(speed<10 || DotProduct(rel,wish)<=0 ||
       (rel-wish*std::clamp(DotProduct(rel,wish)/(speed*speed),0.f,.36f)).Length2D()>52 ||
       !spyExposed(b,item->v.origin))return;
    const Vector toward=rel.Normalize();
    Vector side(-toward.y,toward.x,0);
    if(DotProduct(side,wish)<0)side=-side;
    v.button&=~(IN_JUMP|IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT);
    b->f_bunnyHopTime=b->f_think_time+.2f;
    for(float k:{1.f,-1.f,0.f}){
        Vector next=at+side*(k*80)-toward*(k?16.f:51.f);
        if(walkway(b,at,next)){steer(b,next,std::min(260.f,speed),false);return;}
    }
    b->f_move_speed=b->f_side_speed=0;
}
inline void clearStand(bot_t* b){
    if(b->current_team || b->bot_has_flag || !blueObjective(b) || !indexOK(blueStand()) ||
       recoveryOwner(b) || b->nadePrimed || b->enemy.ptr || !grounded(b) || buildingHere(b) ||
       liveGun(b) || state[b-bots].mode!=Free || state[b-bots].assisting ||
       BufferedJobIndex(b,JOB_GET_UNSTUCK)>=0 || BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0)return;
    const auto& v=b->pEdict->v;
    const bool loose=waitingItem(duty.item) && duty.home==blueStand();
    const Vector at=standing(v);
    auto delta=at-(loose?duty.at:wp(blueStand()));
    if(std::fabs(delta.z)>55 || delta.Length2D()>114 ||
       (unclaimedDrop(b) && !specialist(b)))return;
    int next=indexOK(b->current_wp) && indexOK(bluePad()) ? WaypointRouteFromTo(b->current_wp,bluePad(),0):-1;
    if(!indexOK(next))return;
    Vector dir=wp(next)-at;dir.z=0;
    if(dir.Length2D()<10)dir=wp(bluePad())-at;
    dir.z=0;if(dir.Length2D()<1)return;
    dir=dir.Normalize();
    if(DotProduct(dir,delta)>38 && b->f_move_speed>70)return;
    Vector side(-dir.y,dir.x,0);
    if(DotProduct(side,delta)<0)side=side*-1;
    for(float k:{1.f,-1.f}){
        Vector aim=at+dir*48.f+side*(k*78.f);
        if(!walkway(b,at,aim))continue;
        b->f_pause_time=0;
        steer(b,aim,b->f_max_speed,false);return;
    }
}

// A contact in front of the player is a local steering problem. Retain
// the travel axis and side during a pass so that two teammates moving in
// opposite directions naturally keep to their own right.
struct Passing {
    edict_t *player=nullptr,*blocker=nullptr;
    int serial=0;
    unsigned graph=0;
    float spawn=0,until=0,sign=1,next=0;
    Vector axis{0,0,0};
};
inline Passing passing[32]{};
inline bool passingRoom(const bot_t* b,Vector from,Vector dest){
    Vector lift(0,0,3);TraceResult hull{};
    g_engfuncs.pfnTraceHull(from+lift,dest+lift,0,1,b->pEdict,&hull);
    return !hull.fStartSolid && !hull.fAllSolid && hull.flFraction>=1 &&
           walkway(b,from,dest);
}
inline bool passAround(bot_t* b,edict_t* e,Vector axis,float pace){
    const auto& v=b->pEdict->v;
    const Vector from=standing(v);
    auto& last=passing[b-bots];const float now=b->f_think_time;
    const bool depot=dispenser(e),danger=depot && enemyDepot(b,e);
    if(!e || e==b->pEdict || e->free || e->v.solid==SOLID_NOT || e->v.health<=0 ||
       (!depot && !(e->v.flags&(FL_CLIENT|FL_FAKECLIENT))))return false;
    if(!depot && (e==b->enemy.ptr ||
        (b->currentJob>=0 && b->currentJob<JOB_BUFFER_MAX && b->job[b->currentJob].player==e)) &&
       (b->current_weapon.iId==TF_WEAPON_MEDIKIT || b->current_weapon.iId==TF_WEAPON_KNIFE ||
        b->current_weapon.iId==TF_WEAPON_SPANNER || b->current_weapon.iId==TF_WEAPON_AXE))return false;
    if(depot && !danger && b->currentJob>=0 && b->currentJob<JOB_BUFFER_MAX &&
       b->job[b->currentJob].object==e && (b->jobType[b->currentJob]==JOB_MAINTAIN_OBJECT ||
       b->jobType[b->currentJob]==JOB_PICKUP_ITEM))return false;
    bool keep=last.player==b->pEdict && last.spawn==b->last_spawn_time &&
        last.graph==vulpineGraphRevision && last.blocker==e && last.serial==e->serialnumber &&
        last.until>=now && last.until-now<=.6f && DotProduct(last.axis,axis)>.35f;
    if(keep)axis=last.axis;
    Vector rel=e->v.origin-from;
    if(std::fabs(rel.z)>68)return false;
    rel.z=0;
    const Vector right(axis.y,-axis.x,0);
    float along=DotProduct(rel,axis),across=DotProduct(rel,right);
    const float width=danger?115.f:depot?57.f:46.f;
    if(along< -8 || along>(danger?216.f:125.f) || std::fabs(across)>width+8)return false;
    const bool facing=!depot && DotProduct(e->v.velocity,axis)<-30;
    float first=keep?last.sign:(facing || std::fabs(across)<7?1.f:across>0?-1.f:1.f);
    for(float sign:{first,-first}){
        // Do not swap shoulders at the last instant just because another
        // player momentarily blocked the selected one.
        if(keep && sign!=first && last.until-now>.26f)break;
        float outward=std::max(0.f,width+sign*across);
        float forward=std::max(0.f,along-(danger?86.f:depot?49.f:40.f));
        Vector wish=axis*forward+right*(sign*outward);
        if(wish.Length2D()<1)return false;
        wish=wish.Normalize();
        float step=std::clamp(std::hypot(forward,outward),28.f,72.f);
        if(!passingRoom(b,from,from+wish*step)){
            wish=right*sign;
            if(!passingRoom(b,from,from+wish*39))continue;
        }
        if(!keep || sign!=first)last={b->pEdict,e,e->serialnumber,vulpineGraphRevision,
            b->last_spawn_time,now+.46f,sign,now+.1f,axis};
        directSpeed(b,wish*std::min(pace,std::max(115.f,b->f_max_speed)));
        return true;
    }
    // No safe shoulder. Leave room for a crossing player or back off
    // from a hostile building. Let the normal stuck handler re-route.
    if(danger && along<118 && passingRoom(b,from,from-axis*40))directSpeed(b,axis*(-105.f));
    else directSpeed(b,Vector(0,0,0));
    return true;
}
inline bool groundTraffic(const bot_t* b){
    const auto& v=b->pEdict->v;
    return (v.flags&FL_ONGROUND) && v.movetype!=MOVETYPE_FLY && !v.waterlevel &&
        !(v.flags&FL_FROZEN) && g_engfuncs.pfnTraceHull && g_engfuncs.pfnPointContents;
}
// Some local resupply lines pass directly through the gun just built.
// The normal close-range maintenance exemption still applies to wrench
// work. Use a short, hull-tested sidestep only on the outward ammo trip.
inline bool leaveGun(bot_t* b){
    const int task=b->currentJob;
    if(task<0 || task>=JOB_BUFFER_MAX || b->jobType[task]!=JOB_GET_AMMO ||
       b->job[task].phase || !liveGun(b) || b->nadePrimed)return false;
    const int bag=b->job[task].waypoint;
    if(!indexOK(bag))return false;
    const auto from=standing(b->pEdict->v);
    auto rel=b->sentry_edict->v.origin-from,leg=waypoints[bag].origin-from;
    if(std::fabs(rel.z)>58 || rel.Length2D()>111 || leg.Length2D()<47 ||
       std::fabs(leg.z)>48)return false;
    leg.z=rel.z=0;
    const auto axis=leg.Normalize(),side=Vector(axis.y,-axis.x,0);
    const float ahead=DotProduct(rel,axis),offset=DotProduct(rel,side);
    if(ahead<2 || ahead>leg.Length2D() || std::fabs(offset)>=47)return false;
    const float sign=offset>0?-1.f:1.f;
    for(float dir:{sign,-sign}){
        const float width=57+dir*offset;
        Vector delta=side*(dir*width)+axis*std::max(0.f,ahead-51.f);
        if(!passingRoom(b,from,from+delta) || !dryCorridor(b,from,from+delta))continue;
        b->pEdict->v.button&=~(IN_DUCK|IN_JUMP);
        float speed=std::min(187.f,.9f*delta.Length2D()/std::max(.05f,moveSeconds[b-bots]));
        directSpeed(b,delta.Normalize()*speed);
        return true;
    }
    return false;
}
#include "vulpine_passing.h"
inline bool stepOffPad(bot_t* b){
    auto& a=pads[b-bots];const auto& v=b->pEdict->v;
    if(b->current_team!=1 || !engineer(b) || b->f_think_time>=a.leaveUntil ||
       a.leaveUntil>b->f_think_time+1.36f || a.life!=b->last_spawn_time || !a.confirmed ||
       !watchingPad(b) || b->nadePrimed || (v.flags&FL_FROZEN) || (v.button&IN_USE) ||
       BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0)return false;
    auto from=standing(v),base=a.unit->v.origin;
    if((from-base).Length2D()>105 || (from-a.clearance).Length2D()<12){
        a.leaveUntil=0;return false;
    }
    if((from-a.clearance).Length2D()>130 ||
       !passingRoom(b,from,a.clearance) || !safePickupLeg(b,from,a.clearance)){
        if(!padExit(b,from,base,a.clearance))return false;
    }
    directSpeed(b,(a.clearance-from).Normalize()*b->f_max_speed);return true;
}
// Retain collision steering on the trip to the gate, including the
// straight approach and the sprint out. Never deflect a stationary planting command.
inline bool packInTransit(const bot_t* b){
    const auto& q=packs[b-bots];
    if(state[b-bots].mode!=Plant || !q.gate)return false;
    if(q.step==LeavePack)return q.guard.mine(b);
    return (q.step==ApproachPack || q.step==SettlePack) &&
        (q.point-standing(b->pEdict->v)).Length2D()>52;
}
inline void trafficInput(bot_t* b){
    if(!groundTraffic(b) || stepOffPad(b))return;
    if(b->pEdict->v.playerclass==TFC_CLASS_ENGINEER && leaveGun(b))return;
    auto& v=b->pEdict->v;
    auto& m=state[b-bots];
    const bool plantingRun=packInTransit(b);
    if((m.mode!=Free && m.mode!=Tunnel && !plantingRun) || m.assisting || b->nadePrimed ||
       (v.button&IN_USE) || (indexOK(b->current_wp) && (waypoints[b->current_wp].flags&
       (W_FL_LADDER|W_FL_LIFT|W_FL_JUMP|W_FL_TFC_JUMP))) ||
       (liveGun(b) && (v.origin-b->sentry_edict->v.origin).Length2D()<65) ||
       (v.playerclass==TFC_CLASS_ENGINEER && buildingHere(b) && std::hypot(b->f_move_speed,b->f_side_speed)<90))return;
    const float speed=std::hypot(b->f_move_speed,b->f_side_speed);
    if(speed<30)return;
    const float yaw=v.v_angle.y*.01745329252f;
    Vector axis=Vector(std::cos(yaw)*b->f_move_speed+std::sin(yaw)*b->f_side_speed,
        std::sin(yaw)*b->f_move_speed-std::cos(yaw)*b->f_side_speed,0).Normalize();
    Vector from=standing(v),start=from+Vector(0,0,3);
    TraceResult tr{};
    g_engfuncs.pfnTraceHull(start,start+axis*174,0,1,b->pEdict,&tr);
    if(overtake(b,tr.flFraction<1?tr.pHit:nullptr,axis,speed))return;
    if(tr.flFraction<.615f && passAround(b,tr.pHit,axis,speed))return;
    auto& last=passing[b-bots];const float now=b->f_think_time;
    if(last.graph!=vulpineGraphRevision || last.spawn!=b->last_spawn_time ||
       last.player!=b->pEdict || last.next>now+.2f)last={};
    if(last.blocker && last.until>=now && last.blocker->serialnumber==last.serial &&
       passAround(b,last.blocker,axis,speed))return;
    if(plantingRun)return;
    if(now<last.next || !g_engfuncs.pfnFindEntityInSphere){scoop(b,axis,speed);return;}
    last.next=now+.11f;last.graph=vulpineGraphRevision;last.player=b->pEdict;last.spawn=b->last_spawn_time;
    edict_t* e=nullptr;edict_t* nearestDepot=nullptr;float best=220;
    while((e=FIND_ENTITY_IN_SPHERE(e,from,220.f)) && !FNullEnt(e)){
        if(!enemyDepot(b,e) || e->v.solid==SOLID_NOT)continue;
        Vector rel=e->v.origin-from;
        if(std::fabs(rel.z)>68 || DotProduct(rel,axis)<0 ||
           std::fabs(rel.x*axis.y-rel.y*axis.x)>120.f || rel.Length()>=best)continue;
        TraceResult sight{};
        UTIL_TraceLine(from+Vector(0,0,12),e->v.origin,ignore_monsters,b->pEdict,&sight);
        if(sight.flFraction<1 && sight.pHit!=e)continue;
        best=rel.Length();nearestDepot=e;
    }
    if(!nearestDepot || !passAround(b,nearestDepot,axis,speed))scoop(b,axis,speed);
}
// A waiting teammate can be stationary, so ordinary overtaking will
// not move them out of the way. Yield to human and bot Snipers, only
// on the Blue side of a live gate, and only on a verified walkable step.
struct GateStep {
    edict_t* player=nullptr;
    float spawn=0,until=0;
    unsigned level=0;
    Vector goal{0,0,0};
};
inline GateStep gateSteps[32]{};
inline bool yieldToGateSniper(bot_t* b){
    auto& v=b->pEdict->v;
    if(b->current_team || v.playerclass==TFC_CLASS_SNIPER || b->nadePrimed ||
       v.waterlevel || v.movetype==MOVETYPE_FLY || v.button&IN_USE ||
       !grounded(b) || !assembling(b) || !g_engfuncs.pfnPEntityOfEntIndex)return false;
    const Vector at=standing(v);
    float best=900;int pick=-1;
    for(int j=0;j<assembly.count;j++){
        const auto& d=assembly.doors[j];
        if(!d.blocked())continue;
        Vector gap=(d.low+d.high)*.5f-at;
        if(std::fabs(gap.z)>270 || gap.Length2D()>=best ||
           (std::fabs(d.axis.z)<.5f && DotProduct(gap,d.axis)<-18))continue;
        best=gap.Length2D();pick=j;
    }
    if(pick<0)return false;
    auto& step=gateSteps[b-bots];const float now=b->f_think_time;
    if(step.player==b->pEdict && step.spawn==b->last_spawn_time && step.level==gateTime::level &&
       now<step.until && step.until-now<=.55f){
        Vector delta=step.goal-at;
        if(delta.Length2D()<10){directSpeed(b,Vector(0,0,0));return true;}
        if(passingRoom(b,at,step.goal)){
            steer(b,step.goal,std::min(225.f,delta.Length2D()*6),false);return true;
        }
    }
    step={};
    const auto& door=assembly.doors[pick];
    const Vector mid=(door.low+door.high)*.5f;
    for(int k=1;k<=gpGlobals->maxClients;k++){
        auto* e=INDEXENT(k);
        if(!e || e->free || e->v.team!=1 || e->v.playerclass!=TFC_CLASS_SNIPER ||
           e->v.health<=0 || e->v.deadflag!=DEAD_NO || e->v.solid==SOLID_NOT ||
           e->v.movetype==MOVETYPE_NOCLIP)continue;
        Vector src=standing(e->v),rel=at-src;
        if(std::fabs(rel.z)>62 || rel.Length2D()>176)continue;
        Vector axis=e->v.velocity;axis.z=0;
        if(axis.Length2D()<48){
            axis=mid-src;axis.z=0;
            if(rel.Length2D()>96 || axis.Length2D()<1)continue;
        }
        axis=axis.Normalize();
        const Vector side(-axis.y,axis.x,0);
        const float forward=DotProduct(rel,axis),lateral=DotProduct(rel,side);
        if(forward< -20 || std::fabs(lateral)>52 || !clear(at,src))continue;
        const float sign=lateral<0?-1.f:1.f;
        for(float dist:{76.f,54.f})for(float dir:{sign,-sign}){
            if(dir!=sign && std::fabs(lateral)>16)continue;
            Vector dest=at+side*(dir*dist-lateral);
            if((dest-wp(assembly.home)).Length2D()<115 || !passingRoom(b,at,dest) ||
               !safePickupLeg(b,at,dest) || !spaceAt(b,dest,.25f,45.f))continue;
            step={b->pEdict,b->last_spawn_time,now+.55f,gateTime::level,dest};
            directSpeed(b,(dest-at).Normalize()*220.f);
            return true;
        }
    }
    return false;
}
inline void steadyPost(bot_t* b){
    auto& v=b->pEdict->v;
    if(!(v.flags&FL_ONGROUND) || !(v.button&IN_DUCK) || v.waterlevel || v.movetype==MOVETYPE_FLY ||
       v.button&(IN_JUMP|IN_USE|IN_ATTACK|IN_ATTACK2) || b->nadePrimed || b->enemy.ptr ||
       v.playerclass==TFC_CLASS_ENGINEER || state[b-bots].mode!=Free || state[b-bots].assisting ||
       b->sentryThrow.gun || std::hypot(b->f_move_speed,b->f_side_speed)>15)return;
    if(turnDistance(v.ideal_yaw,v.v_angle.y)<.8f)v.ideal_yaw=v.v_angle.y;
    if(turnDistance(v.idealpitch,-v.v_angle.x)<.8f)v.idealpitch=-v.v_angle.x;
    if(v.playerclass==TFC_CLASS_DEMOMAN && watch[b-bots].live && watch[b-bots].settled)
        b->f_move_speed=b->f_side_speed=0;
}

// After finding a target, follow the sightline back along safe floor.
// Work in short sections, so no fixed distance from the gate is required.
struct RifleRetreat {
    const edict_t *gun=nullptr,*who=nullptr;
    int serial=0;
    float next=0,spawn=0;
    unsigned level=0;
    Vector step{0,0,0};
};
inline RifleRetreat rifleRetreat[32]{};
inline bool backFromGate(bot_t* b){
    const auto& v=b->pEdict->v;const float t=b->f_think_time;
    if(b->current_team || !b->enemy.ptr || !groundTraffic(b) || !assembling(b) ||
       b->bot_has_flag || b->nadePrimed || botdontmove || botdontshoot ||
       b->f_blinded_time>t || v.playerclass!=TFC_CLASS_SNIPER || !rifleAmmo(b) ||
       BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0)return false;
    // Do not walk back once the rifle has started charging.
    if(heldGateShot(b,charges[b-bots]))return false;
    // Keep the final few seconds for a full, stationary charge.
    const float until=std::max(assembly.release,gateTime::clock.opening);
    if(until>0 && until-t<chargeSeconds+.75f)return false;
    const auto* gun=b->enemy.ptr;
    Vector point;int gate=-1;
    if(!gateView(b,gun,v.origin+v.view_ofs,point,gate))return false;
    const auto& d=assembly.doors[gate];
    if(std::fabs(d.axis.z)>.5f || d.door->v.velocity.Length()>1)return false;
    auto& r=rifleRetreat[b-bots];
    const Vector at=standing(v);
    // Predict from the eye height that acquired the target. Terrain
    // returns standing origins even when the current stance is low.
    const Vector eyeOffset=v.origin+v.view_ofs-at;
    // Leave room for knockback under the first Dustbowl lintel.
    const float clearance=gate==dustRifleLane()?104.f:24.f;
    if(r.gun!=gun || r.serial!=gun->serialnumber || r.who!=b->pEdict ||
       r.level!=gateTime::level || r.spawn!=b->last_spawn_time || t>=r.next || t+.45f<r.next){
        r={gun,b->pEdict,gun->serialnumber,t+.11f,b->last_spawn_time,gateTime::level,at};
        Vector away=at-point;away.z=0;away=away.Normalize();
        const Vector normal=-d.axis;
        float best=0;
        // Bias toward the continuation of the exact ray through the bars.
        for(float step:{58.f,26.f,10.f}){
            for(auto dir:{away,normal,(away+normal).Normalize()}){
                const float gain=DotProduct(dir,normal)*step;
                if(gain<4 || gain<=best)continue;
                Vector dest=at+dir*step,floor,n;int other=-1;Vector sight;
                if(!terrain(b,dest+Vector(0,0,8),floor,n) || std::fabs(floor.z-at.z)>16 ||
                   !gateView(b,gun,floor+eyeOffset,sight,other) || other!=gate ||
                   !gateView(b,gun,floor+eyeOffset+dir*clearance,sight,other) || other!=gate ||
                   !gateView(b,gun,(floor+at)*.5f+eyeOffset,sight,other) || other!=gate ||
                   !passingRoom(b,at,floor) || !safePickupLeg(b,at,floor))continue;
                best=gain;r.step=floor;
            }
            if(best>=step*.65f)break;
        }
        if(!best)r.next=t+.4f;
    }
    Vector delta=r.step-at;delta.z=0;
    if(delta.Length2D()<5 || DotProduct(delta,-d.axis)<=0)return false;
    directSpeed(b,delta.Normalize()*std::min({b->f_max_speed,120.f,delta.Length2D()*4.5f}));
    return true;
}

inline bool looseGrenade(const edict_t* e){
    if(!e || e->free || !e->v.classname || (e->v.flags&FL_KILLME) || (e->v.effects&EF_NODRAW))return false;
    const char* name=STRING(e->v.classname);
    if(std::strncmp(name,"tf_",3))return false;
    for(const char* kind:{"tf_weapon_normalgrenade","tf_weapon_mirvgrenade","tf_weapon_mirvbomblet",
        "tf_weapon_gasgrenade","tf_weapon_empgrenade","tf_weapon_nailgrenade","tf_weapon_napalmgrenade",
        "tf_weapon_concussiongrenade","tf_weapon_concgrenade","tf_gl_grenade"})
        if(!std::strcmp(name,kind))return true;
    return false; // never treat a friendly pipe runway as a loose grenade
}
struct GrenadeStep {
    const edict_t *who=nullptr,*nearby=nullptr;
    int serial=0;
    float next=0,life=0;
    unsigned graph=0;
    Vector direction{0,0,0};
};
inline GrenadeStep grenadeSteps[32]{};
inline bool evadeLoose(bot_t* b){
    auto& v=b->pEdict->v;const auto& m=state[b-bots];
    if(!groundTraffic(b) || !g_engfuncs.pfnFindEntityInSphere || !g_engfuncs.pfnFindEntityByString ||
       v.health<=0 || v.deadflag!=DEAD_NO || v.button&IN_USE ||
       (m.mode!=Free && m.mode!=SpyThrow && m.mode!=SpyEscape && m.mode!=SpyApproach) ||
       (m.assisting && boostTeam.runner==b && boostTeam.jump>=0) ||
       (indexOK(b->current_wp) && (waypoints[b->current_wp].flags&(W_FL_LADDER|W_FL_LIFT))))return false;
    auto& a=grenadeSteps[b-bots];float t=b->f_think_time;
    Vector from=standing(v);
    if(a.who!=b->pEdict || a.graph!=vulpineGraphRevision || a.life!=b->last_spawn_time || t+.13f<a.next)
        a={b->pEdict,nullptr,0,0,b->last_spawn_time,vulpineGraphRevision,{}};
    if(t>=a.next){
        Vector risks[8];int count=0;
        const Vector old=a.direction;
        a.nearby=nullptr;a.direction=Vector(0,0,0);a.next=t+.095f;
        edict_t* e=nullptr;float nearest=310;
        while((e=FIND_ENTITY_IN_SPHERE(e,v.origin,310)) && !FNullEnt(e)){
            if(!looseGrenade(e))continue;
            Vector at=e->v.origin+Vector(0,0,5);
            if(!clear(v.origin,at) && !clear(v.origin+v.view_ofs,at))continue;
            Vector ahead=at+e->v.velocity*.15f;
            if((ahead-from).Length()<(at-from).Length() && clear(at,ahead))at=ahead;
            float d=(at-from).Length();
            if(d>235 || std::fabs(at.z-from.z)>134)continue;
            if(d<nearest){a.nearby=e;a.serial=e->serialnumber;nearest=d;}
            if(count<8)risks[count++]=at;
        }
        if(!count)return false;
        float best=0;
        for(int i=0;i<12;i++){
            float yaw=i*.52359878f;Vector dir(std::cos(yaw),std::sin(yaw),0);
            for(float length:{123.f,65.f}){
                Vector dest=from+dir*length;
                float minGap=1e6f;
                for(int j=0;j<count;j++){
                    if(DotProduct(from-risks[j],dir)<-16 && (from-risks[j]).Length()<105){minGap=0;break;}
                    minGap=std::min(minGap,(dest-risks[j]).Length());
                }
                float gain=minGap-nearest;
                float score=gain+DotProduct(old,dir)*18;
                if(gain<9 || score<=best || !passingRoom(b,from,dest) ||
                   !safePickupLeg(b,from,dest))continue;
                best=score;a.direction=dir;break;
            }
        }
    }
    if(!a.nearby || a.nearby->serialnumber!=a.serial || !looseGrenade(a.nearby) ||
       a.direction.Length2D()<.8f)return false;
    b->f_pause_time=b->f_duck_time=0;
    v.button&=~IN_DUCK;
    directSpeed(b,a.direction*b->f_max_speed);
    return true;
}
