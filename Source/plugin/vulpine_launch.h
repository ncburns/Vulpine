// Modified for Vulpine on 2026-12-25.
// Modified for Vulpine on 2026-12-24.
// Modified for Vulpine on 2026-12-19.
// SPDX-License-Identifier: GPL-2.0-or-later
// An optional two- or three-pipe assist on an
// identified Blue attack. Bot inputs only. The server owns knockback.
struct Launch {
    int node=-1,via=-1,home=-1,cap=-1;
    Vector floor{0,0,0},center{0,0,0},dir{0,0,0},post{0,0,0};
    float peak=0,offset=0,duration=0;
    Vector trim{0,0,0};
    float lip=0;
    int count=3,preset=-1;
    Vector goal{},bow{};
    float takeoff=36,delay=.065f,cost=0;
};
inline float runway(const Launch& l){return l.preset==2?66.f:105.f;}
inline bool launchThreat(const Launch& l,Vector foe){
 auto entry=l.floor-l.dir*runway(l);
 if((foe-l.floor).Length()>1550 && (foe-l.post).Length()>1550)return false;
 for(Vector p:{l.post,entry,l.floor})
  if(!screenedRay(foe,p+Vector(0,0,3))||!screenedRay(foe,p-Vector(0,0,17)))return true;
 return false;
}
inline bool launchProtected(bot_t* b,const Launch& l,bool holding=false){
 if(!indexOK(l.cap) || b->current_team<0 || b->current_team>=MAX_TEAMS)return false;
 if(!crouchHidden(l.post,wp(l.cap)+Vector(0,0,24)))return false;
 if(VulpineHazard(l.floor-Vector(0,0,36)) || VulpineHazard(l.post-Vector(0,0,36)) ||
    VulpineHazard(l.floor-l.dir*runway(l)-Vector(0,0,36)))return false;
 for(auto& report:contacts[b->current_team])
   if(report.current(b)&&launchThreat(l,report.point))return false;
 const auto& e=b->enemy;
 if(!holding && e.ptr && e.f_lastSeen+.85f>b->f_think_time && launchThreat(l,e.lastLocation+Vector(0,0,20)))return false;
 for(auto& hit:losses[b->current_team])if(hit.owner && hit.graph==vulpineGraphRevision &&
  hit.cap==l.cap && b->f_think_time>=hit.time && b->f_think_time-hit.time<18 &&
  ((hit.at-l.floor).Length()<280 || (hit.at-l.post).Length()<280))return false;
 return true;
}
#include "vulpine_planner.h"
inline bool launchSite(bot_t* b,int home,int cap,Launch& result){
    if(!vulpine::profiles::usable(home,0) || !vulpine::profiles::usable(cap,0) || !indexOK(b->current_wp))return false;
    launchMemory::sync();
    if(intakeGraph() && (cap==4 || (cap==3 && !intakeLanes())))return false;
    int k=launchMark(cap);
    if(k>=0)return markedLane(b,home,cap,k,result);
    int whole=WaypointDistanceFromTo(home,cap,0);
    if(whole<1000)return false;
    float best=1e8f;
    // Bound full hull sweeps. Shortlist by detour and loss history first.
    struct Option {int id,approach;float score;};
    Option shortlist[20];int size=0;
    for(int i=0;i<num_waypoints;i++){
        if(!normal(i) || (waypoints[i].flags&W_FL_WALK) || (wp(i)-wp(cap)).Length2D()>2800)continue;
        int approach=i;
        if(!vulpine::profiles::usable(i,0)){
            // A defender-only node can mark flat ground. Never link to
            // it. Gradually approach from a nearby legal Blue path.
            if(!(waypoints[i].flags&W_FL_TEAM_SPECIFIC) || !(waypoints[i].flags&3) ||
               (wp(i)-wp(cap)).Length()>1700)continue;
            approach=postEntry(b,wp(i));
            if(approach<0 || (wp(approach)-wp(i)).Length()>215)continue;
        }
        int out=WaypointDistanceFromTo(home,approach,0),left=WaypointDistanceFromTo(approach,cap,0);
        int travel=WaypointDistanceFromTo(b->current_wp,approach,0);
        if(out<385 || left<420 || travel<0 || out+left>whole+std::min(1650,whole/3))continue;
        float score=std::fabs(.5f*(out-left))+.33f*(out+left-whole)+.04f*travel;
        // A same-level runway beats a blind boost from a lower yard.
        if((wp(i)-wp(cap)).Length2D()<1000 && std::fabs(wp(i).z-wp(cap).z)<65)score-=1120;
        score+=std::fabs(wp(i).z-wp(cap).z)*1.35f;
        float rank=1e8f;
        for(int count:{2,3})rank=std::min(rank,score+launchMemory::penalty(
            launchMemory::find(launchMemory::key(cap,approach,count)),b->f_think_time));
        if(rank>score+5000)continue;
        int j=size;
        while(j>0 && shortlist[j-1].score>rank){
            if(j<20)shortlist[j]=shortlist[j-1];
            --j;
        }
        if(j<20){shortlist[j]={i,approach,rank};size=std::min(size+1,20);}
    }
    for(int j=0;j<size;++j){
        auto item=shortlist[j];int approach=item.approach;
        if(!route(home,approach,0) || !route(approach,cap,0))continue;
        Launch x;x.home=home;
        if(!prepareLane(b,item.id,cap,x,approach))continue;
        // Apply the chosen pipe count's history once, not twice.
        auto a2=launchMemory::find(launchMemory::key(cap,approach,2));
        auto a3=launchMemory::find(launchMemory::key(cap,approach,3));
        float score=item.score+x.cost-std::min(launchMemory::penalty(a2,b->f_think_time),
                                              launchMemory::penalty(a3,b->f_think_time));
        if(score<best){x.node=approach;best=score;result=x;}
    }
    return best<1e8f;
}
struct Assist {
    unsigned graph=0,profile=0;
    Launch lane{};
    bot_t *demo=nullptr,*runner=nullptr;
    edict_t *source=nullptr,*player=nullptr;
    int sourceSerial=0,playerSerial=0;
    float life=0,carrierLife=0,at=0,deadline=0,ready=-1,commit=-1,jump=-1,fire=-1;
    float next=0,runnerLast=0,refuse=0,stationary=0;
    Vector observed{0,0,0};
    float badSince=-1,checkAt=0,pressureSince=-1;
    int retries=0,turns=0;
    float waitSince=-1,approachSince=-1,frame=.033f;
    bool lining=false;
    // Only for the current volley. Never synthesize a jump on a client.
    edict_t* human=nullptr;
    int humanSerial=0;
    float tap=-1;
};
inline Assist boostTeam{};
inline bool assistGame(){
    return !botdontshoot && (usesDamLayout() ||
        (vulpine::profiles::available() && (vulpine::profiles::map.kind==vulpine::profiles::Assault || vulpine::profiles::relay()) && vulpine::profiles::map.attacker==0)) &&
        (!g_engfuncs.pfnCVarGetFloat || CVAR_GET_FLOAT("mp_friendlyfire")==0);
}
inline bool assistPlayer(const bot_t* b,edict_t* e,int serial,float life){
    return b && e && b->is_used && b->current_team==0 && b->pEdict==e && !e->free &&
        e->serialnumber==serial && b->last_spawn_time==life && e->v.health>0 && e->v.team==1 &&
        e->v.deadflag==DEAD_NO && !b->nadePrimed && !e->v.waterlevel &&
        !b->not_started && b->f_blinded_time<=b->f_think_time &&
        BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)<0 && BufferedJobIndex(b,JOB_GET_UNSTUCK)<0 &&
        BufferedJobIndex(b,JOB_BIN_GRENADE)<0 && BufferedJobIndex(b,JOB_PUSH_BUTTON)<0;
}
inline bool assistCarrier(const Assist& a){
    return assistPlayer(a.runner,a.player,a.playerSerial,a.carrierLife) && a.runner->bot_has_flag &&
        a.player->v.health>=42 && state[a.runner-bots].mode==Free;
}
inline bool sourceOK(const Assist& a){
    return assistPlayer(a.demo,a.source,a.sourceSerial,a.life) && !a.demo->bot_has_flag &&
        a.source->v.playerclass==TFC_CLASS_DEMOMAN && state[a.demo-bots].mode==Free;
}
inline void releasePair(Assist& a,float now){
    if(a.demo)pipeTeamHold[a.demo-bots]=-1;
    a=Assist{};a.graph=vulpineGraphRevision;a.next=now+5;
}
inline bool cluster(const Assist& a,Vector& point,bool locate=false){
    Vector total(0,0,0),mines[3];
    int count=0;edict_t* e=nullptr;
    // detpipe triggers every owned pipe. An extra one anywhere vetoes it.
    while((e=FIND_ENTITY_BY_CLASSNAME(e,"tf_gl_pipebomb")) && !FNullEnt(e)){
        if(e->free || (e->v.flags&FL_KILLME) || e->v.owner!=a.source)continue;
        Vector delta=e->v.origin-a.lane.center;
        if(++count>a.lane.count || !restingPipe(e) || delta.Length2D()>(locate?86.f:41.f) || std::fabs(delta.z)>14 ||
           !clear(a.lane.center+Vector(0,0,8),e->v.origin+Vector(0,0,5)))return false;
        mines[count-1]=e->v.origin;total=total+e->v.origin;
    }
    if(count!=a.lane.count || (count!=2 && count!=3))return false;
    point=total*(1.f/count);
    for(int j=0;j<count;++j){
        float limit=a.lane.preset==1?28.f:39.f;
        if((mines[j]-point).Length2D()>limit || std::fabs(mines[j].z-point.z)>9.f)return false;
    }
    return true;
}
// A tight group can roll together. Recheck runway, trajectory and
// safety from the measured centre before inviting a carrier.
inline bool measuredLane(bot_t* b,Launch& x,const Vector& actual){
    Launch adjusted=x;
    Vector n,feet;
    if(!terrain(b,actual+Vector(0,0,32),feet,n) || n.z<.992f ||
       std::fabs(feet.z-actual.z-32)>10 || (x.post-actual).Length2D()<185)return false;
    if(x.preset>=0 && (actual-x.center).Length2D()>(x.preset==1?36.f:60.f))return false;
    adjusted.floor=feet;adjusted.center=actual;
    adjusted.dir=lineTo(feet,x.goal,x.preset<0?0:marks[x.preset].angle);
    if(!runSpace(b,adjusted) || !launchProtected(b,adjusted) ||
       !launchArc(b,adjusted,285))return false;
    x=adjusted;return true;
}
// An invalid group must never be used to boost a runner. After a miss,
// recycle only the stationary setup shots, well away from players.
inline bool resetVolley(bot_t* b,Assist& a,float now){
    if(a.badSince<0)a.badSince=now;
    if(now-a.badSince<1.3f || a.runner || a.retries>=2 || now<a.checkAt)return false;
    a.checkAt=now+.35f;
    int n=0;edict_t* e=nullptr;
    while((e=FIND_ENTITY_BY_CLASSNAME(e,"tf_gl_pipebomb")) && !FNullEnt(e)){
        if(e->free || e->v.owner!=a.source || e->v.flags&FL_KILLME)continue;
        if(++n>a.lane.count || !restingPipe(e) || (e->v.origin-a.lane.center).Length()>205 ||
           (e->v.origin-a.source->v.origin).Length()<195)return false;
        for(int i=1;i<=gpGlobals->maxClients;++i){
            auto* p=INDEXENT(i);
            if(p && !p->free && p->v.health>0 && (p->v.origin-e->v.origin).Length()<210)return false;
        }
    }
    auto& r=traps[b-bots];
    if(n!=a.lane.count || !r.launch || !retireOld(b,r,true))return false;
    ++a.retries;a.badSince=-1;a.deadline=now+15;r.shotAt=-1;r.full=false;r.volley=false;
    return true;
}
inline bool safeStrip(const Assist& a,Vector center){
    for(int i=1;i<=gpGlobals->maxClients;i++){
        auto* e=INDEXENT(i);
        if(!e || e->free || e==a.player || e->v.team!=1 || e->v.health<=0 || e->v.deadflag!=DEAD_NO)continue;
        if((e->v.origin-center).Length()<179)return false;
    }
    return (a.source->v.origin-center).Length()>178;
}
inline bool launchWindow(const Assist& a,const entvars_t& v,Vector center,bot_t* trace);
inline bool canPulse(const Assist& a,float now){
    Vector center;
    if(a.fire>=0 || a.jump<0 || now<a.jump || now>a.jump+.215f || !sourceOK(a) || !assistCarrier(a) ||
       !assistGame() || now-a.runnerLast>.13f || a.ready<0 || now-a.ready<.26f ||
       !cluster(a,center) || (center-a.observed).Length()>4 || !safeStrip(a,center))return false;
    if(now-a.jump+std::min(.012f,a.frame*.40f)<a.lane.delay)return false;
    return launchWindow(a,a.player->v,center,a.runner);
}
inline bool launchWindow(const Assist& a,const entvars_t& v,Vector center,bot_t* trace){
    if((v.flags&FL_ONGROUND) || v.velocity.z<70 || v.velocity.z>355)return false;
    const auto& x=a.lane;
    const bool carrying=a.human && a.player==a.human;
    Vector axis=x.dir;
    if(carrying && x.preset==0){
        // The ladder deck has a projecting corner. Check the human's
        // departure angle, including a straight run along the deck.
        Vector heading=v.velocity;heading.z=0;
        if(heading.Length2D()<224.99f)return false;
        axis=heading.Normalize();
        if(DotProduct(axis,x.dir)<.93f)return false;
    }
    Vector d=standing(v)-center;float depth=DotProduct(d,axis);
    float forward=DotProduct(v.velocity,axis);
    float drift=std::fabs(d.x*axis.y-d.y*axis.x);
    float window=std::clamp(std::max(.033f,a.frame*.56f)*forward,6.f,16.f);
    // At high frame rates do not trigger on the first edge of the
    // tolerance band. Aim for the closest sample to the planned boost.
    if(carrying && depth+std::max(1.f,a.frame*.56f*forward)<x.takeoff+forward*x.delay)return false;
    if(std::fabs(depth-(x.takeoff+forward*x.delay))>window || depth<8 || drift>std::clamp(depth*.38f,6.f,12.f) ||
       d.z<33 || d.z>81 || forward<145 || forward<v.velocity.Length2D()*.94f ||
       !clear(center+Vector(0,0,7),v.origin))return false;
    // The planned peak is measured from the launch floor. At this
    // instant the jumper has already climbed part of that distance.
    if(!spaceAt(trace,x.goal,x.duration) || !launchProtected(a.demo,x))return false;
    if(x.preset>=0){
        if(forward<224.99f || !measuredArc(trace,x))return false;
        return (axis-x.dir).Length2D()<.01f || measuredArc(trace,x,axis-x.dir);
    }
    Launch check=x;
    return predictArc(trace,check,forward,0);
}
inline bool humanBlue(edict_t* e){
    return e && !e->free && (e->v.flags&FL_CLIENT) && !(e->v.flags&FL_FAKECLIENT) &&
        e->v.team==1 && e->v.health>=42 && e->v.deadflag==DEAD_NO &&
        e->v.movetype==MOVETYPE_WALK && !e->v.waterlevel;
}
// Sample after the server refreshes real flag owners, including on frames
// between bot decisions. A wheel tap can end before the rising window.
inline void sampleCarrier(Assist& a,float now){
    if(!a.demo || a.ready<0 || a.fire>=0 || a.graph!=vulpineGraphRevision ||
       now<a.ready || now>a.deadline)return;
    edict_t* best=nullptr;
    float nearest=300.f;
    for(int i=1;i<=gpGlobals->maxClients;i++){
        auto* e=INDEXENT(i);
        if(!humanBlue(e))continue;
        float distance=(standing(e->v)-a.observed).Length();
        if(distance<nearest && PlayerHasFlag(e)){best=e;nearest=distance;}
    }
    if(!best || best!=a.human || best->serialnumber!=a.humanSerial){
        a.tap=-1;a.human=best;a.humanSerial=best?best->serialnumber:0;
    }
    if(!best)return;
    const auto& v=best->v;
    if(nearest<=145 && ((v.button|v.oldbuttons)&IN_JUMP))a.tap=now;
    if(now<a.tap || (v.velocity.z<0 && !(v.flags&FL_ONGROUND)))a.tap=-1;
}
inline bool humanPulse(const Assist& a,float now){
    Vector center;
    if(a.fire>=0 || a.ready<0 || now-a.ready<.26f ||
       !sourceOK(a) || !assistGame() || !cluster(a,center) || (center-a.observed).Length()>4)return false;
    for(int i=1;i<=gpGlobals->maxClients;i++){
        auto* e=INDEXENT(i);
        if(!humanBlue(e))continue;
        bool carrier=e==a.human && e->serialnumber==a.humanSerial && PlayerHasFlag(e);
        // Reserve the volley for the actual nearby carrier. Away from the
        // carrier, retain the existing voluntary jump for a human teammate.
        if(!carrier && (a.runner || a.human))continue;
        const bool tapped=carrier && a.tap>=a.ready && now>=a.tap && now-a.tap<=.18f;
        if(!tapped && !((e->v.button|e->v.oldbuttons)&IN_JUMP))continue;
        Assist view=a;view.player=e;
        if(safeStrip(view,center) && launchWindow(view,e->v,center,a.demo))return true;
    }
    return false;
}
// An occupied firing post and a safe flight are separate decisions. Keep
// cover through passing contacts. New approaches and both pulse paths
// still require a clear runway, including the Demoman's enemy sightings.
inline bool keepLaunchPost(bot_t* b,Assist& a,float now,bool placed){
    const auto& e=b->enemy;
    if(!placed)return launchProtected(b,a.lane) && !(pressed(b) && e.f_lastSeen+.5f>=now);
    if(!launchProtected(b,a.lane,true) ||
       (b->f_injured_time>0 && b->f_injured_time+.65f>now))return false;
    if(!e.ptr || e.f_lastSeen+.85f<=now){
        a.pressureSince=-1;return true;
    }
    if(e.f_seenDistance<280)return false;
    if(e.f_seenDistance>=760 || !launchThreat(a.lane,e.lastLocation+Vector(0,0,20))){
        a.pressureSince=-1;return true;
    }
    if(a.pressureSince<0)a.pressureSince=now;
    return now-a.pressureSince<2.f;
}
inline bool demoPlay(bot_t* b,Assist& a,float now){
    auto& x=a.lane;auto& v=b->pEdict->v;
    if(a.ready<0 && a.badSince>=0 && now-a.badSince>4.8f){
        auto* r=launchMemory::find(launchMemory::key(x.cap,x.node,x.count),true);
        r->retry=now+24;flightEvent(b,"declined",x.cap);
        releasePair(a,now);return false;
    }
    if(a.runner && (!assistCarrier(a) || now-a.runnerLast>.35f ||
                    (a.jump>=0 && now-a.jump>.22f))){
        a.runner=nullptr;a.jump=-1;a.refuse=now+.65f;
    }
    const bool placed=a.ready>=0 || ((standing(v)-x.post).Length2D()<=12 && CountPipebombs(b)==x.count);
    if(!sourceOK(a) || now>a.deadline || !keepLaunchPost(b,a,now,placed)){
        releasePair(a,now);return false;
    }
    if(now>a.at && now-a.at<=.105f)a.frame=now-a.at;
    a.at=now;pipeTeamHold[b-bots]=now+.20f;
    b->f_pause_time=0;b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
    v.button&=~(IN_ATTACK|IN_ATTACK2);
    if(a.ready<0){
        auto from=standing(v);
        // Do not spend the volley deadline creeping at sub-friction speed
        // a few units from the mark. Still validate the real settled cluster.
        // Climbing is part of the approach. Never fire from a ladder.
        if(v.movetype==MOVETYPE_FLY){
            if(go(b,x.via))return true;
            releasePair(a,now);return false;
        }
        if((x.post-from).Length2D()>8 || std::fabs(x.post.z-from.z)>10){
            if(firingWalk(b,from,x.post)){
                walkTo(b,x.post,true);
                float speed=std::hypot(b->f_move_speed,b->f_side_speed);
                if(speed>0 && speed<40){
                    b->f_move_speed*=40.f/speed;b->f_side_speed*=40.f/speed;
                }
                return true;
            }
            if(vulpine::profiles::usable(x.via,0) && go(b,x.via))return true;
            releasePair(a,now);return false;
        }
        b->f_move_speed=b->f_side_speed=0;
        v.button|=IN_DUCK;v.button&=~IN_JUMP;
        if(!grounded(b))return true;
        int total=CountPipebombs(b);
        if(total>x.count){releasePair(a,now);return false;}
        if(total<x.count){
            if(pipeEmpty(b)){releasePair(a,now);return false;}
            a.stationary=0;
            // Leave room for the final bounce out of the tunnel. The
            // acceptance test is still relative to the original mark.
            const Vector aim=x.preset==1?x.center-Vector(6,18,0):x.center;
            lay(b,aim,aim+x.dir*210,x.count,nullptr,true,true,true);
            return true;
        }
        Vector actual;
        learnBounce(b,traps[b-bots]);
        if(!cluster(a,actual,true)){
            a.stationary=0;resetVolley(b,a,now);return true;
        }
        if(a.stationary==0 || (a.observed-actual).Length()>2){
            a.badSince=-1;a.observed=actual;a.stationary=now;return true;
        }
        if(now-a.stationary<.32f)return true;
        // Let a sighting pass without recycling the volley as a bad shot.
        if(!launchProtected(b,x))return true;
        if(!measuredLane(b,x,actual)){
            resetVolley(b,a,now);return true;
        }
        flightEvent(b,"ready",x.cap);
        a.badSince=-1;a.ready=now;a.deadline=now+50;
        a.waitSince=-1;
        if(a.approachSince>=0)a.approachSince=now;
    }
    Vector actual;
    if(!grounded(b) || v.movetype==MOVETYPE_FLY || (standing(v)-x.post).Length2D()>56 || !cluster(a,actual) || (a.observed-actual).Length()>4){
        releasePair(a,now);return false;
    }
    b->f_move_speed=b->f_side_speed=0;v.button&=~IN_JUMP;v.button|=IN_DUCK;
    // Renew only while the actual pipes and protected post remain intact.
    a.deadline=now+5.f;
    BotSetFacing(b,a.observed+Vector(0,0,30));
    const bool human=humanPulse(a,now);
    if(human || (!a.human && canPulse(a,now))){
        // A stale bot claim after a flag handoff cannot block a human or
        // take learning credit for a flight outside our movement control.
        if(human){a.runner=nullptr;a.jump=-1;}
        if(a.runner){trackFlight(a.runner,x.cap,4);launchMemory::start(a.runner,x);}
        flightEvent(b,a.runner?"pulse":"human_pulse",x.cap);
        a.fire=now;pipeTeamHold[b-bots]=-1;
        FakeClientCommand(b->pEdict,"detpipe",nullptr,nullptr);
    }
    return true;
}
inline bool ridePlay(bot_t* b,Assist& a,float now){
    auto& v=b->pEdict->v;auto& x=a.lane;
    if(a.fire>=0){
        if(a.runner!=b)return false;
        if(!assistCarrier(a) || grounded(b) || now-a.fire>5.8f){
            if(grounded(b)){b->f_bunnyHopTime=now-.001f;BotFindCurrentWaypoint(b);}
            releasePair(a,now);return false;
        }
        v.button&=~(IN_JUMP|IN_ATTACK|IN_ATTACK2);
        Vector aim=x.goal;
        return airSteer(b,aim,true,true);
    }
    if(now<a.refuse || (a.runner && a.runner!=b) || now-a.at>.23f ||
       !sourceOK(a) || v.health<42 || state[b-bots].mode!=Free ||
       !assistPlayer(b,b->pEdict,b->pEdict->serialnumber,b->last_spawn_time))return false;
    const bool ready=a.ready>=0;
    const Vector pos=standing(v);
    Vector center=x.center;
    const int laid=ready?x.count:CountPipebombs(a.demo);
    if(ready){
        if(!cluster(a,center) || (center-a.observed).Length()>4)return false;
    }else if(laid<1 || laid>x.count || (!a.runner && a.badSince>=0) ||
             (standing(a.source->v)-x.post).Length2D()>22)return false;
    Vector rel=pos-center;
    float along=DotProduct(rel,x.dir),side=rel.x*x.dir.y-rel.y*x.dir.x;
    Vector entry=x.floor-x.dir*runway(x);
    float forward=DotProduct(v.velocity,x.dir);
    float lateral=v.velocity.x*x.dir.y-v.velocity.y*x.dir.x;
    bool local=v.movetype!=MOVETYPE_FLY && rel.Length2D()<375 && std::fabs(pos.z-x.floor.z)<19 &&
        (firingWalk(b,pos,entry) ||
         (along>=-110 && along<=58 && std::fabs(side)<8 && firingWalk(b,pos,x.floor)));
    if(!a.runner){
        if(recentShortLanding(v.playerclass,x.cap,x.floor,now))return false;
        // Do not call a runner back after he has passed the cluster.
        if(along>54 && (rel.Length2D()<375 ||
           (pos-wp(x.cap)).Length2D()+60<(center-wp(x.cap)).Length2D()))return false;
        if(!local){
            if(!indexOK(b->current_wp))return false;
            int to=WaypointDistanceFromTo(b->current_wp,x.node,0);
            int direct=WaypointDistanceFromTo(b->current_wp,x.cap,0);
            // Aim for the runway while shots are settling. A distant
            // carrier can cover most of the approach during setup.
            const float pace=std::max(160.f,runningSpeed(b));
            if(!ready && to<((x.count-laid)*.55f+.36f)*pace && laid<2)return false;
            if(to<0 || direct<410 || to>(ready?5200:3120) || to+int(x.duration*pace)>direct+(ready?1050:x.preset>=0?650:340) ||
               !route(b->current_wp,x.node,0) || !route(x.node,x.cap,0))return false;
        }else if(!ready && laid<2 && rel.Length2D()<165){
            return false;
        }
        a.runner=b;a.player=b->pEdict;a.playerSerial=b->pEdict->serialnumber;
        flightEvent(b,"pair",x.cap);
        a.carrierLife=b->last_spawn_time;a.commit=now;a.jump=-1;
        a.turns=0;a.lining=false;a.waitSince=a.approachSince=-1;
    }
    if(!assistCarrier(a))return false;
    auto cancel=[&](){
        flightEvent(b,"break",x.cap);
        a.runner=nullptr;a.jump=-1;a.refuse=now+1.65f;b->branch_waypoint=-1;return false;
    };
    a.runnerLast=now;
    if(!launchProtected(a.demo,x) || now-a.commit>(ready?26.f:15.f) || now>a.deadline || (a.jump>=0 && now-a.jump>.215f))return cancel();
    b->f_pause_time=b->f_duck_time=0;b->flag_toss_target_index=0;
    if(local || rel.Length2D()<400)b->f_bunnyHopTime=b->f_dontEvadeTime=now+.24f;
    b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
    v.button&=~(IN_ATTACK|IN_ATTACK2|IN_JUMP|IN_DUCK);
    if(a.jump>=0){
        steer(b,x.floor+x.dir*280,b->f_max_speed);
        return true;
    }
    if(!local){
        if(a.approachSince>=0){
            // A carrier can arrive in a hop. Finish landing first.
            if(!grounded(b) && rel.Length2D()<340 && along<56 && now-a.approachSince<1.15f){
                steer(b,entry,b->f_max_speed);return true;
            }
            return cancel();
        }
        // The route smoother may already have assigned the staging node
        // while the carrier is still hundreds of units away.
        if(!indexOK(b->current_wp) || (b->current_wp==x.node &&
           (wp(x.node)-pos).Length()<36) || !go(b,x.node))return cancel();
        return true;
    }
    if(a.approachSince<0)a.approachSince=now;
    // A rolling volley needs time to settle. Only wait for a live
    // setup on a clear runway, and break off under pressure.
    if(now-a.approachSince>(ready?5.8f:6.6f) || along>x.takeoff+35 ||
       (!ready && (a.badSince>=0 && now-a.badSince>2.6f)))return cancel();
    b->branch_waypoint=-1;
    bool wait=!ready || now-a.ready<.26f || !safeStrip(a,center);
    if(wait){
        if(a.waitSince<0)a.waitSince=now;
        if(now-a.waitSince>(ready?1.15f:2.5f) ||
           (!ready && b->enemy.ptr && b->enemy.f_lastSeen+.55f>=now))return cancel();
    }else a.waitSince=-1;
    // Turn onto the measured runway before accelerating, instead of
    // chasing the nearest node across the middle of the pipes.
    bool lined=std::fabs(side)<5 && std::fabs(lateral)<34 && forward>=-12;
    if(wait || !grounded(b) || along< -122 || (!lined && along< -46) ||
       (along> -runway(x)+28 && (!lined || forward<145) && !a.lining))a.lining=true;
    auto back=[&](){
        if(!firingWalk(b,pos,entry))return cancel();
        Vector delta=entry-pos;float dist=delta.Length2D();
        steer(b,entry,dist<4.f?0.f:std::min(b->f_max_speed,dist*6.2f),false);
        BotSetFacing(b,x.floor+x.dir*280);return true;
    };
    if(a.lining){
        if(wait || !grounded(b) || !lined || along> -runway(x)+12 || along< -122)return back();
        a.lining=false;
    }
    if(!firingWalk(b,pos,x.floor))return cancel();
    Vector point=x.floor+x.dir*(along+49.f);
    point.z=pos.z;
    steer(b,point,b->f_max_speed);
    if(along< -72)return true;
    auto realign=[&](){
        if(++a.turns>1 || along>54)return cancel();
        a.lining=true;return back();
    };
    if(forward<145 || forward<v.velocity.Length2D()*.95f || std::fabs(side)>9.f)
        return along< -28?true:realign();
    if(along<x.takeoff-std::min(4.f,.25f*a.frame*forward))return true;
    const char* veto=nullptr;
    if(boostBlocked(b,standing(v)))veto="blocked";
    else if(!jumpHeadroom(b,standing(v)))veto="headroom";
    else if(!launchArc(b,x,forward))veto="arc";
    else if(!spaceAt(b,x.goal,x.duration))veto="occupied";
    else if(x.preset>=0 && forward<225)veto="speed";
    if(veto){flightEvent(b,veto,x.cap);return cancel();}
    if(along>x.takeoff+15 || (v.oldbuttons&IN_JUMP) || !clear(center+Vector(0,0,6),v.origin))
        return realign();
    v.button|=IN_JUMP;a.jump=now;steer(b,x.floor+x.dir*280,b->f_max_speed);
    return true;
}
inline bool teamPlay(bot_t* b,int home,int cap){
    if(assembling(b) || (unclaimedDrop(b) && !b->bot_has_flag &&
       (recoveryOwner(b) || (boostTeam.demo!=b && (b->pEdict->v.origin-duty.at).Length()<545))))return false;
    if(b->current_team || !b->pEdict || (!b->bot_has_flag && b->pEdict->v.playerclass!=TFC_CLASS_DEMOMAN) ||
       !vulpine::profiles::usable(home,0) || !vulpine::profiles::usable(cap,0) || !assistGame())return false;
    auto& a=boostTeam;float t=b->f_think_time;
    unsigned profile=usesDamLayout()?0:vulpine::profiles::map.serial;
    // Keep an already staged, unclaimed volley across a brief interruption.
    // Do not request a jump, acquire a passenger or issue detpipe here.
    if(a.demo && a.graph==vulpineGraphRevision && a.profile==profile && a.lane.home==home &&
       a.lane.cap==cap && !a.runner && a.fire<0 && !sourceOK(a) &&
       t>=a.at && t-a.at<.8f && t<a.deadline && a.demo->is_used &&
       a.source && a.demo->pEdict==a.source && !a.source->free &&
       a.source->serialnumber==a.sourceSerial && a.demo->last_spawn_time==a.life &&
       a.source->v.health>0 && a.source->v.deadflag==DEAD_NO && !a.demo->bot_has_flag &&
       a.source->v.team==1 && a.source->v.playerclass==TFC_CLASS_DEMOMAN &&
       state[a.demo-bots].mode==Free){
        pipeTeamHold[a.demo-bots]=t+.2f;return false;
    }
    if(a.demo && a.fire<0 && a.source && a.graph==vulpineGraphRevision &&
       a.source==a.demo->pEdict && !a.source->free && a.source->serialnumber==a.sourceSerial &&
       (a.source->v.health<=0 || a.source->v.deadflag!=DEAD_NO) &&
       (a.source->v.origin-a.lane.post).Length()<350){
        auto id=launchMemory::key(a.lane.cap,a.lane.node,a.lane.count);
        launchMemory::find(id,true)->retry=t+45.f;
    }
    if(a.graph!=vulpineGraphRevision || t+.5f<a.at || a.next>t+6 || (a.demo &&
       (a.lane.cap!=cap || a.lane.home!=home || a.profile!=profile ||
        (a.fire<0?(!sourceOK(a) || t-a.at>(a.ready>=0 && !a.runner?.85f:.65f) || t>a.deadline):t-a.fire>5.9f)))){
        releasePair(a,t);a.next=t;
    }
    if(b->bot_has_flag){
        if(!a.demo)return false;
        if(ridePlay(b,a,t))return true;
        const auto& lane=a.lane;
        if((lane.preset<0 && a.ready<0) || a.runner || a.fire>=0 || t<a.refuse || a.badSince>=0 ||
           !assistPlayer(b,b->pEdict,b->pEdict->serialnumber,b->last_spawn_time) ||
           t-a.at>.23f || !indexOK(b->current_wp) || !indexOK(a.demo->current_wp) || b->pEdict->v.health<45 ||
           !launchProtected(a.demo,lane) || !route(b->current_wp,lane.node,0))return false;
        int to=WaypointDistanceFromTo(b->current_wp,lane.node,0);
        int left=WaypointDistanceFromTo(b->current_wp,cap,0);
        int volunteer=WaypointDistanceFromTo(a.demo->current_wp,lane.via,0);
        // Only approach a volunteer who is already ahead, or has pipes
        // down. Let the normal driver handle the last part of the run.
        if(to<420 || left<950 || (to>left+1050) || volunteer<0 ||
           (a.ready<0 && volunteer+680>to && CountPipebombs(a.demo)==0) ||
           (standing(b->pEdict->v)-lane.floor).Length2D()<375 ||
           pastFork(b->current_wp,lane.node,cap,0))return false;
        b->branch_waypoint=-1;
        return go(b,lane.node);
    }
    if(a.fire>=0 || t<a.next || (a.demo && b!=a.demo))return false;
    if(!a.demo){
        if(!assistPlayer(b,b->pEdict,b->pEdict->serialnumber,b->last_spawn_time) ||
           !indexOK(b->current_wp) || (b->enemy.ptr && b->enemy.f_seenDistance<460 &&
           b->enemy.f_lastSeen+.48f>=t) || b->pEdict->v.health<45 ||
           pipeEmpty(b))return false;
        int owned=CountPipebombs(b);
        const auto& setup=traps[b-bots];
        const bool resume=owned>0 && owned<=3 && setup.launch && setup.player==b->pEdict &&
            setup.spawn==b->last_spawn_time && t>=setup.refreshed && t-setup.refreshed<65;
        if(owned && !resume)return false;
        // One volunteer. Don't delay flag collection or abandon a
        // breaching detpack. Start ahead of a runner or between waves.
        bool partner=false;
        for(auto& o:bots)if(&o!=b && o.is_used && o.pEdict && !o.current_team && o.pEdict->v.health>0 &&
            (o.bot_has_flag || (o.pEdict->v.playerclass!=TFC_CLASS_SNIPER &&
             o.pEdict->v.playerclass!=TFC_CLASS_ENGINEER))){
            partner=true;break;
        }
        if(!partner)for(int i=1;i<=gpGlobals->maxClients;i++)if(humanBlue(INDEXENT(i))){partner=true;break;}
        if(!partner || recoveryOwner(b))return false;
        a.next=t+1.25f;
        Launch x;
        if(!launchSite(b,home,cap,x)){
            flightEvent(b,"no_lane",cap);
            a.next=t+4.f;
            return false;
        }
        if(resume && (owned>x.count || (setup.base-x.center).Length()>86))return false;
        int left=WaypointDistanceFromTo(b->current_wp,cap,0);
        if(left<425 || WaypointDistanceFromTo(b->current_wp,x.via,0)>left+(x.preset>=0?1500:260))return false;
        if(flightLog()){
            char msg[220];snprintf(msg,sizeof msg,"[flight] plan cap=%d wp=%d pipes=%d profile=%d start=%.1f delay=%.3f\n",cap,x.node,x.count,x.preset,x.takeoff,x.delay);
            g_engfuncs.pfnServerPrint(msg);
        }
        a={};a.graph=vulpineGraphRevision;a.profile=profile;a.at=t;a.lane=x;a.demo=b;a.life=b->last_spawn_time;
        a.source=b->pEdict;a.sourceSerial=a.source->serialnumber;
        a.deadline=t+std::clamp(9.f+WaypointDistanceFromTo(b->current_wp,x.via,0)/174.f,11.f,53.f);
        flightEvent(b,"setup",cap);
        if(!resume)traps[b-bots]={};
    }
    return demoPlay(b,a,t);
}
