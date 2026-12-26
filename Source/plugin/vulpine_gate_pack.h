// Modified for Vulpine on 2026-12-25.
// SPDX-License-Identifier: GPL-2.0-or-later
// Opening defense. Use server time and real solid brushes. No changes to
// door state, player velocity, ammunition, or the detpack entity.
// Gate defense has its own five-second timing. The fuse starts
// after the Demoman finishes planting. Keep the door travel allowance
// in the blast target, not in the time spent standing still.
constexpr float gateSetTime=float(WEAP_DETPACK_SETTIME);
constexpr int gateFuse=5;
constexpr float gatePlantShift=.50f;
inline float gateSetAt(float opening,float delay){
    return opening+delay-gateSetTime-gateFuse;
}
// Missing the ideal frame should not send a defender back to the cap.
// Accept a late arrival only while there is time to finish setting and
// get moving before the door actually begins to rise.
inline float gateLastStart(float opening){
    return opening-gateSetTime-.40f;
}
// f_max_speed is the server's sv_maxspeed. On a fast server that can
// be several times the actual speed of a Demoman.
inline float gatePace(const bot_t* b){
    const float speed=b->pEdict->v.maxspeed;
    return std::min(std::min(b->f_max_speed,280.f),speed>=100.f?speed:280.f);
}
// The standing hull extends 16 units behind the player. Leave another
// 24 units between the Demoman's back and the closed gate.
constexpr float gateStand=16.f+24.f;
constexpr float gateStandTolerance=2.5f;
// The closest usable defender waypoint at Dustbowl's first gate is
// over 430 units from the door. Check the whole walk in both directions
// and leave space for the bot to arrive slightly off its waypoint.
constexpr float gateLeg=464.f;
inline bool packWalk(const bot_t* b,const Pack& q,Vector from,Vector to){
    return q.gate?firingWalk(b,from,to,gateLeg+48.f):firingWalk(b,from,to);
}
inline bool dustLift(int stage){
    return gateTime::clock.map==gateTime::Dust && stage==1;
}
inline bool queueLift(int stage,const edict_t& door){
    return dustLift(stage) || (gateTime::clock.map==gateTime::Other &&
        std::fabs(door.v.movedir.z)>.9f && door.v.size.z>=64 &&
        door.v.speed>0 && door.v.size.z/door.v.speed<=5.f);
}
inline float gateLag(int stage,const edict_t& door){
    if(gateTime::clock.map==gateTime::Dust && stage==2){
        // After the manager starts gate_5 and the lift clears the
        // sloped floor, give the front row half a second to move out.
        const float speed=door.v.speed>0?door.v.speed:150.f;
        return 45.f/speed+std::clamp(gpGlobals->frametime,0.f,.10f)+gatePlantShift;
    }
    if(gateTime::clock.map==gateTime::Dam && stage==2){
        // Spillway needs a little more lift than Intake at the ditch.
        return .95f;
    }
    if(gateTime::clock.map==gateTime::Dam && stage==1){
        // The Turbines relay lifts both "link" doors their full height
        // plus 12 (lip -12).
        const float height=door.v.size.z>0?door.v.size.z:448.f;
        const float speed=door.v.speed>0?door.v.speed:389.f;
        return (height+12.f)/speed+.12f+gatePlantShift;
    }
    if(!queueLift(stage,door))return .25f+gatePlantShift;
    // cap1 starts both gate_3 lifts. The stock doors travel their full
    // height plus eight units (lip -8). Use the chosen brush's speed
    // and unpadded height, with the BSP defaults if either is missing.
    // Leave a frame for the manager to start the lift on a 10 Hz server.
    const float height=door.v.size.z>0 ? door.v.size.z : 160.f;
    const float speed=door.v.speed>0 ? door.v.speed : 150.f;
    return (height+(dustLift(stage)?8.f:0.f))/speed+.12f+gatePlantShift;
}
inline bool closedGate(const edict_t* e){
    return e && !e->free && !(e->v.flags&FL_KILLME) && e->v.solid==SOLID_BSP &&
           e->v.velocity.Length()<1;
}
// A horizontal barrier releases players above the landing. Time the
// five-second charge for their arrival using the actual floor and gravity.
inline float dropGateLag(const edict_t& door,Vector spot,float delay){
    const float height=door.v.absmax.z+36.f-spot.z;
    if(height<=0)return delay;
    const float raw=g_engfuncs.pfnCVarGetFloat?CVAR_GET_FLOAT("sv_gravity"):800.f;
    const float gravity=raw>=100.f && raw<=4000.f?raw:800.f;
    const float fall=std::sqrt(2.f*height/gravity);
    return std::max(delay,fall+std::clamp(gpGlobals->frametime,.01f,.10f));
}
inline int gateGoal(){return dualGate()?vulpine::profiles::map.home[0]:longGoal();}
inline bool gateDefense(const bot_t* b){
    if(usesDamLayout())return b->current_team==1 && stageIndex()>=0;
    if(vulpine::profiles::available() && dualGate())return b->current_team==1;
    return vulpine::profiles::available() && (vulpine::profiles::map.kind==vulpine::profiles::Assault || vulpine::profiles::map.kind==vulpine::profiles::Shared)
        && vulpine::profiles::map.attacker>=0 && vulpine::profiles::map.attacker<=1 && b->current_team==1-vulpine::profiles::map.attacker;
}
// Match only the timed exit for this stage. In particular, "link" is the
// actual brush target of the second gate relay on the dam map.
inline bool gateSide(const edict_t* e,int stage,int goal,Vector& out,const char* direct=nullptr){
    const auto& v=e->v;
    if(!v.targetname || !closedGate(e))return false;
    const char* name=STRING(v.targetname);
    // A later relay (for example a bypass) cannot re-arm a different exit.
    if(direct && std::strncmp(direct,name,64))return false;
    if(intakeGraph() && !std::strcmp(name,"gate2")){
        // Only the two door leaves span the walking lane. The underwater
        // seal shares their targetname, and the lifted leaves stay solid.
        if(goal!=4 || std::fabs((v.absmin.x+v.absmax.x)*.5f)>=12 ||
           v.absmin.z>=wp(226).z+36.f || v.absmax.z<=wp(226).z)return false;
        out=Vector(1,0,0);return true;
    }
    const auto& c=gateTime::clock;
    Vector size=v.absmax-v.absmin,mid=(v.absmin+v.absmax)*.5f;
    if(stage>=0 && stage<3 && (c.map==gateTime::Dust || c.map==gateTime::Dam)){
        const bool damLayout=c.map==gateTime::Dam;
        if(std::strcmp(name,stage==0?"gate_1":stage==2?"gate_5":damLayout?"link":"gate_3"))return false;
        out=damLayout?(stage==0?Vector(0,1,0):stage==1?Vector(1,0,0):Vector(0,-1,0)):
                  (stage==0?Vector(1,0,0):stage==1?Vector(0,-1,0):Vector(0,1,0));
        return true;
    }
    if(!indexOK(goal) || !vulpine::profiles::available())return false;
    const bool scheduled=!direct && gateTime::scheduledDoor(name);
    if(direct){
        if(std::strncmp(direct,name,64))return false;
    }else if(c.active>=0 && c.active<c.count && c.schedules[c.active].zone==-2 && !scheduled){
        return false;
    }else if(c.zone){
        if(stage<0 || gateTime::zoneIndex(name,"barrier")!=stage)return false;
    }else if(!scheduled && (c.map!=gateTime::Other ||
             (!std::strstr(name,"gate") && !std::strstr(name,"Gate") && !std::strstr(name,"GATE") &&
              !std::strstr(name,"barrier") && !std::strstr(name,"Barrier"))))return false;
    // Custom A/D maps need an actual countdown AND a gate crossing on
    // the active attacking route. Ignore spawn doors and remote shortcuts.
    int team=dualGate()?0:vulpine::profiles::map.attacker;
    if(team<0 || team>1)return false;
    int at=dualGate()?vulpine::profiles::map.goal[0]:vulpine::profiles::map.home[team];
    if(!indexOK(at))return false;
    const Vector home=wp(at);
    const bool hatch=size.z<=64 && std::min(size.x,size.y)>size.z && std::min(size.x,size.y)>=64;
    if(!hatch && (size.z<62 || std::min(size.x,size.y)>128))return false;
    Vector axis=hatch?Vector(0,0,1):size.x<size.y?Vector(1,0,0):Vector(0,1,0);
    float distance=0;
    for(int k=0;k<64 && indexOK(at) && at!=goal && distance<2000;k++){
        int next=WaypointRouteFromTo(at,goal,team);
        if(next==at || !vulpine::profiles::usable(next,team))break;
        Vector a=wp(at),d=wp(next)-a;
        distance+=d.Length();at=next;
        float delta=DotProduct(d,axis);
        if(std::fabs(delta)<1)continue;
        float u=DotProduct(mid-a,axis)/delta;
        if(u<0 || u>1)continue;
        Vector cross=a+d*u;
        if(cross.z<v.absmin.z-20 || cross.z>v.absmax.z+20 ||
           cross.x<v.absmin.x || cross.x>v.absmax.x || cross.y<v.absmin.y || cross.y>v.absmax.y ||
           (hatch && delta>=0))continue;
        out=axis*(delta>0?1.f:-1.f);return true;
    }
    // A closed gate can sever the route entirely. Only the scheduled
    // barrier may use the nearby attackers' flag to resolve its side.
    if(!direct && (c.zone || scheduled) && (home-mid).Length()<1200){
        const float side=DotProduct(home-mid,axis);
        if(hatch && (side<0 || (home-mid).Length2D()>std::max(size.x,size.y)))return false;
        if(!hatch && std::fabs(side)<std::min(size.x,size.y)*.5f)return false;
        out=axis*(side>0?-1.f:1.f);return true;
    }
    return false;
}
inline void confirmOpening(const bot_t* b){
    auto& c=gateTime::clock;
    const float now=b->f_think_time;
    if(c.map!=gateTime::Other || now<=c.opening || now>gateLastStart(c.pendingUntil) ||
       now<c.nextSearch || c.count>=32 || !gateDefense(b))return;
    const int goal=gateGoal();
    if(!indexOK(goal))return;
    c.nextSearch=now+.5f;
    const gateTime::Countdown::Output* match=nullptr;
    for(const char* cls:{"func_door","func_wall_toggle"}){
        edict_t* e=nullptr;
        while((e=FIND_ENTITY_BY_CLASSNAME(e,cls)) && !FNullEnt(e)){
            if(!closedGate(e))continue;
            for(int i=0;i<c.outputCount;i++){
                const auto& out=c.outputs[i];
                if(now>gateLastStart(out.release) || (match && out.release>=match->release))continue;
                Vector axis;
                if(gateSide(e,-1,goal,axis,out.name))match=&out;
            }
        }
    }
    if(match){
        // Only the matched outputs share this release. A repeated think
        // from the same manager must never re-arm a spent gate.
        gateTime::start(-1,match->release);
        c.active=c.count++;
        c.schedules[c.active]={match->key,match->delay,true,-2,0};
    }
}
inline bool currentOpening(const Pack& q){
    auto& c=gateTime::clock;
    return closedGate(q.gate) && q.gate->serialnumber==q.gateSerial &&
        c.stage==q.openingStage && std::fabs(c.opening-q.opening)<1.5f &&
        q.goal==gateGoal();
}
inline bool gateCrowded(const bot_t* b,Vector site){
    for(int i=1;i<=gpGlobals->maxClients;++i){
        auto* player=INDEXENT(i);
        if(!player || player==b->pEdict || player->free || player->v.health<=0 ||
           player->v.deadflag!=DEAD_NO || player->v.solid==SOLID_NOT)continue;
        Vector d=player->v.origin-site;
        if(std::fabs(d.z)<68 && d.Length2D()<72.f+gateStandTolerance)return true;
    }
    return false;
}
inline bool gateClaimed(const bot_t* b,Vector site){
    if(gateCrowded(b,site))return true;
    for(int i=0;i<32;i++){
        const auto& m=state[i];const auto& p=packs[i];
        if(&bots[i]!=b && bots[i].is_used && m.team==b->current_team && m.mode==Plant &&
           p.gate && std::fabs(m.last-b->f_think_time)<1 && (p.point-site).Length()<86)return true;
    }
    return livePack(site,86);
}
// Continue to the screened refuge, but budget the short fuse to the
// last crossing of the 832-unit safety perimeter. The first corner on
// Dustbowl can be well beyond it. Count the return to the graph and
// every leg that cuts back inside, including chords between outside nodes.
inline bool gateEscape(const bot_t* b,const Pack& q,Vector from,bool planning=false){
    if(!indexOK(q.cover) || !indexOK(q.node))return false;
    const Vector source=from-Vector(0,0,25);
    // A defender may be crouched or briefly slowed at the previous
    // objective. Revalidate at actual speed before pressing +det5.
    const float pace=planning?std::min(b->f_max_speed,280.f):gatePace(b);
    const float limit=pace*(gateFuse-.35f)/1.08f;
    float walked=0,needed=0;
    int id=q.node;
    for(int n=0;n<=96 && vulpine::profiles::usable(id,b->current_team);++n){
        Vector next=wp(id),edge=next-from;
        float length=edge.Length();
        if(length>.01f){
            Vector axis=edge*(1.f/length);
            const float along=DotProduct(source-from,axis);
            const Vector closest=from+axis*along-source;
            const float chord=packSetback*packSetback-DotProduct(closest,closest);
            if(chord>=0){
                float half=std::sqrt(chord);
                if(along+half>=0 && along-half<=length)
                    needed=walked+std::min(length,along+half);
            }
            walked+=length;
        }
        if(needed>limit)return false;
        if(id==q.cover)return (next-source).Length()>=packSetback;
        from=next;
        id=WaypointRouteFromTo(id,q.cover,b->current_team);
    }
    return false;
}
// Defenders may only have a team waypoint above a long slope. Trace to
// its foot and then verify every player-sized step to it AND back.
inline bool gateFloor(const bot_t* b,const Vector& at,Vector& spot){
    TraceResult tr{};
    UTIL_TraceLine(at+Vector(0,0,42),at-Vector(0,0,264),ignore_monsters,b->pEdict,&tr);
    if(tr.fStartSolid || tr.fAllSolid || tr.flFraction>=1 || tr.vecPlaneNormal.z<.85f)return false;
    Vector normal;
    return terrain(b,tr.vecEndPos+Vector(0,0,36),spot,normal) && normal.z>=.85f;
}
// The two Dustbowl ramps slope down into Blue's queue. Check the
// opening after the lift, ignoring only this door in the world trace.
// Aim down the middle and check both shoulders of the waiting lane.
inline bool coversQueue(edict_t* door,Vector stand,Vector axis,Vector span,float depth){
    Vector queue=(door->v.absmin+door->v.absmax)*.5f-axis*(depth+24.f);
    queue.z=door->v.absmin.z+36.f;
    const Vector src=stand-Vector(0,0,32);
    for(float side:{0.f,-1.f,1.f}){
        Vector target=queue+span*side;
        TraceResult tr{};
        UTIL_TraceLine(src,target,ignore_monsters,door,&tr);
        if(tr.fStartSolid || tr.fAllSolid || tr.flFraction<1)return false;
    }
    return true;
}
inline bool turbinesGate(const bot_t* b,const Pack& q){
    return q.gate && q.openingStage==1 && red(b);
}
// Follow the authored route past groups of close turns. Only commit to
// a farther point after checking a standing hull and the floor between
// every step. Return control to normal navigation at a blocked door.
inline bool runTurbines(bot_t* b,Pack& q){
    const float now=b->f_think_time;
    const auto& v=b->pEdict->v;
    const Vector here=standing(v);
    if(indexOK(q.rampVia) && (wp(q.rampVia)-here).Length()<80)q.rampVia=-1;
    const int dest=indexOK(q.rampVia)?q.rampVia:q.node;
    const int team=b->current_team;
    if(!vulpine::profiles::usable(b->current_wp,team) || !vulpine::profiles::usable(dest,team) ||
       v.movetype==MOVETYPE_FLY || v.waterlevel)return false;
    const float remaining=(wp(b->current_wp)-here).Length2D();
    if(q.runTo!=b->current_wp || remaining<84.f || now>=q.runCheck){
        if(!grounded(b))return false;
        if(q.runTo==b->current_wp && now>=q.runCheck && remaining>80.f &&
           remaining>q.runDistance-20.f){
            q.runTo=-1;q.runCheck=now+.55f;
            BotFindCurrentWaypoint(b);
            return false;
        }
        if(q.runTo<0 && now<q.runCheck)return false;
        constexpr int special=W_FL_LADDER|W_FL_LIFT|W_FL_JUMP|W_FL_TFC_JUMP|W_FL_WALK|
                              W_FL_CROUCH|W_FL_PATHCHECK|W_FL_TFC_DETPACK_CLEAR|W_FL_TFC_DETPACK_SEAL;
        int ahead[10],count=0;
        int id=b->current_wp;
        for(int i=0;i<10 && vulpine::profiles::usable(id,team) && !(waypoints[id].flags&special);++i){
            const float d=(wp(id)-here).Length2D();
            if(d>820.f)break;
            if(d>=36.f && d<=695.f)ahead[count++]=id;
            // Keep both bends of the narrow catwalk. A diagonal can
            // graze an inside edge while just one foot has support.
            if(id==dest || ((id==298 || id==297) && d>80.f))break;
            const int next=WaypointRouteFromTo(id,dest,team);
            if(next==id)break;
            id=next;
        }
        q.runTo=-1;
        while(count){
            int next=ahead[--count];
            if(!firingWalk(b,here,wp(next),695.f))continue;
            b->current_wp=q.runTo=next;
            q.runDistance=(wp(next)-here).Length2D();
            break;
        }
        q.runCheck=now+.30f;
        if(q.runTo<0)return false;
    }
    b->branch_waypoint=-1;b->goto_wp=dest;
    steer(b,wp(q.runTo),gatePace(b));
    return true;
}
inline bool planOpening(bot_t* b,Pack& q,const edict_t* preferred=nullptr,int access=-1,
                        bool* hasClosedGate=nullptr){
    const auto& c=gateTime::clock;
    const float left=c.opening-b->f_think_time;
    if(left<=0 || b->f_think_time>gateLastStart(c.opening) || !gateDefense(b))return false;
    int stage=padIndex(defendedPad(b));
    if(c.stage>=0 && stage>=0 && c.stage!=stage)return false;
    if(stage<0)stage=c.stage;
    q.goal=gateGoal();
    if(!indexOK(q.goal))return false;
    const int team=b->current_team;
    const int start=vulpine::profiles::usable(access,team)?access:b->current_wp;
    if(!indexOK(start))return false;
    float best=1.e8f;
    for(auto cls:{"func_door","func_wall_toggle"}){
        edict_t* e=nullptr;
        while((e=FIND_ENTITY_BY_CLASSNAME(e,cls)) && !FNullEnt(e)){
            Vector axis;
            if(!gateSide(e,stage,q.goal,axis))continue;
            if(hasClosedGate)*hasClosedGate=true;
            const float delay=gateLag(stage,*e);
            bool covered=false;
            for(int j=0;j<32;j++)
                if(&bots[j]!=b && bots[j].is_used && state[j].team==team &&
                   packs[j].gate==e && (state[j].mode==Plant || packs[j].guard.player) &&
                   std::fabs(state[j].last-b->f_think_time)<1)covered=true;
            Vector mid=(e->v.absmin+e->v.absmax)*.5f;
            Vector half=(e->v.absmax-e->v.absmin)*.5f;
            const bool ladderMouth=c.map==gateTime::Dust && stage==0 && std::fabs(mid.y-2736)<16;
            if(covered && c.map==gateTime::Dust)continue;
            const bool hatch=axis.z<0;
            const bool lift=!hatch && queueLift(stage,*e);
            Vector tangent(-axis.y,axis.x,0);
            const float depth=std::fabs(DotProduct(half,axis));
            Vector face=mid+axis*depth;
            float width=std::max(0.f,std::fabs(DotProduct(half,tangent))-23.f);
            // Sample only on the dry defender side. Route from a usable
            // node and prove the last leg works in both directions.
            for(int i=0;i<num_waypoints;i++){
                Vector step=wp(i),d=step-face;
                float away=DotProduct(axis,d);
                if(hatch ? (away<64 || away>700 || d.Length2D()>235) :
                   (away<12 || away>505 || std::fabs(d.z)>half.z+(ladderMouth?194:60) ||
                    std::fabs(DotProduct(d,tangent))>width+185))continue;
                if(!vulpine::profiles::usable(i,team) || (waypoints[i].flags&(W_FL_LADDER|W_FL_CROUCH|W_FL_LIFT)))continue;
                int path=WaypointDistanceFromTo(start,i,team);
                if(path<0 || !route(start,i,team))continue;
                Vector foot,n;
                if(!terrain(b,step,foot,n) || std::fabs(foot.z-step.z)>26)continue;
                if(ladderMouth && i==9 && num_waypoints==713){
                    Vector top=wp(15);
                    if(!firingWalk(b,foot,top,gateLeg) || !firingWalk(b,top,foot,gateLeg))continue;
                    foot=top;
                }
                for(float offset:{0.f,-.78f,.78f}){
                    Vector at=face+tangent*(offset*width);
                    // The Red approach starts high on the slope. Using
                    // that waypoint's elevation here starts the floor
                    // trace inside the sloping roof over the lower ramp.
                    if(!lift)at.z=foot.z;
                    if(hatch)at.x+=offset*half.x;
                    // Keep the gap on the flanks too. If a waiting player
                    // blocks the stance through the door, try farther out.
                    for(float back:{gateStand,44.f,56.f,68.f,88.f,104.f,128.f,156.f,184.f}){
                        if(hatch && back!=88.f)continue;
                        if(ladderMouth && back<156)continue;
                        // A refused set can mean a packed doorway, even
                        // if the blocking player has since moved on.
                        if(q.declined && back<56.f)continue;
                        Vector want=hatch?at:at+axis*back,spot;
                        float walk=(want-foot).Length2D();
                        float rank=back+walk*.105f+std::fabs(offset)*11+path*.001f;
                        if(covered)rank+=360;
                        if(preferred && preferred!=e)rank+=180;
                        if(rank>=best || walk>gateLeg)continue;
                        if(!gateFloor(b,want,spot)){
                            if(hatch || mid.z>=want.z)continue;
                            want.z=mid.z;
                            if(!gateFloor(b,want,spot))continue;
                        }
                        if(gateClaimed(b,spot) || !firingWalk(b,foot,spot,gateLeg) ||
                           !firingWalk(b,spot,foot,gateLeg))continue;
                        if(lift && !coversQueue(e,spot,axis,tangent*(.8f*width),depth))continue;
                        Vector mouth=hatch?Vector(at.x,at.y,face.z-6):at+axis*6;
                        if(!hatch)mouth.z=std::clamp(spot.z,e->v.absmin.z+6,e->v.absmax.z-6);
                        if(ladderMouth){
                            if(std::fabs(spot.z+220)>12 || !clear(spot,Vector(-2050,2736,-226)))continue;
                        }else if(!clear(spot,mouth))continue;
                        int refugeID=refuge(i,spot-Vector(0,0,25),team,nullptr,nullptr,-1,true);
                        if(refugeID<0)continue;
                        Pack pick{};
                        pick.gate=e;pick.gateSerial=e->serialnumber;pick.outward=axis;
                        pick.goal=q.goal;pick.longFuse=true;pick.opening=c.opening;pick.openingStage=c.stage;
                        pick.node=i;pick.cover=refugeID;pick.point=pick.drop=spot;pick.gateEntry=foot;
                        pick.travel=(path+walk)/std::max(95.f,gatePace(b));
                        pick.gateDelay=ladderMouth?1.8f:hatch?dropGateLag(*e,spot,delay):delay;
                        if(!gateEscape(b,pick,spot,true))continue;
                        pick.declined=q.declined;
                        q=pick;best=rank;
                    }
                }
            }
        }
    }
    if(turbinesGate(b,q)){
        // From the east half of Red spawn the ordinary shortest path
        // climbs ladder 412. Send the opening runner via the low ramp
        // instead, without changing the exit or the post-plant escape.
        constexpr int ramp=299;
        const auto from=wp(start);
        if(from.y<-1200 && from.z<-1760 && route(start,ramp,team) && route(ramp,q.node,team)){
            q.rampVia=ramp;
            q.travel=(WaypointDistanceFromTo(start,ramp,team)+WaypointDistanceFromTo(ramp,q.node,team)
                      +(q.point-q.gateEntry).Length2D())/std::max(95.f,gatePace(b));
        }
    }
    return q.gate!=nullptr;
}
// A stance anywhere on the dry patch is valid. Measure against the
// actual closed brush so momentum cannot erase the gap behind the hull.
inline bool atGateMark(const bot_t* b,const Pack& q,Vector at){
    if(!q.gate || q.outward.z!=0 || (q.point-at).Length2D()>22 ||
       std::fabs(q.point.z-at.z)>15 || gateCrowded(b,at))return false;
    const auto& door=q.gate->v;
    const Vector mid=(door.absmin+door.absmax)*.5f;
    const Vector span(-q.outward.y,q.outward.x,0);
    const float depth=std::fabs(DotProduct(door.absmax-mid,q.outward));
    return DotProduct(at-mid,q.outward)-depth>=gateStand-gateStandTolerance &&
           std::fabs(DotProduct(at-mid,span))+16<=std::fabs(DotProduct(door.absmax-mid,span)) &&
           !VulpineHazard(at-Vector(0,0,36));
}
