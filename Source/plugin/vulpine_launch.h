// Modified for Vulpine on 2026-12-19.
// SPDX-License-Identifier: GPL-2.0-or-later
// An optional three-pipe assist on an
// identified Blue attack. Bot inputs only. The server owns knockback.
struct Launch {
    int node=-1,via=-1,home=-1,cap=-1;
    Vector floor{0,0,0},center{0,0,0},dir{0,0,0},post{0,0,0};
    float peak=0,offset=0,duration=0;
};
// For each hull-clear peak estimate the change in velocity needed after
// a running jump. The ratio of horizontal to vertical impulse gives the
// desired forward offset from the cluster while the jumper is rising.
inline bool launchArc(bot_t* b,Launch& x,float speed){
    Vector delta=wp(x.cap)-x.floor;float range=delta.Length2D();
    if(range<395 || range>1870 || delta.z>452 || delta.z< -340)return false;
    const float g=launchGravity(b);
    float best=1e8f;
    for(float peak:{184.f,245.f,310.f,375.f,455.f,536.f,610.f}){
        if(peak<delta.z+38.f)continue;
        float duration=std::sqrt(2*peak/g)+std::sqrt(2*(peak-delta.z)/g);
        float up=std::sqrt(2*g*peak)-232.f;
        float ahead=(range-42)/duration-speed;
        if(ahead<24 || up<60 || std::hypot(ahead,up)>860)continue;
        float off=std::clamp(49.f*ahead/up,13.f,68.f);
        float cost=std::fabs(off-39.f)*3+std::fabs(peak-340.f);
        if(cost>=best || !arcClear(b,x.floor+x.dir*off,wp(x.cap),peak) ||
           !arcClear(b,x.floor+x.dir*off+Vector(0,0,15),wp(x.cap),peak-15))continue;
        x.offset=off;x.peak=peak;x.duration=duration;best=cost;
    }
    return best<1e8f;
}
inline bool prepareLane(bot_t* b,int id,int cap,Launch& x){
    Vector normal;
    if(!terrain(b,wp(id),x.floor,normal) || std::fabs(x.floor.z-wp(id).z)>14 || normal.z<.992f)return false;
    Vector d=wp(cap)-x.floor;d.z=0;
    if(d.Length()<395)return false;
    x.node=id;x.cap=cap;x.dir=d.Normalize();x.center=x.floor-Vector(0,0,32);
    if(!walkway(b,x.floor,x.floor-x.dir*115.f) || !walkway(b,x.floor,x.floor+x.dir*57.f) ||
       !launchArc(b,x,230) || !launchArc(b,x,285))return false;
    // Select a flanking crouch position. Never block the runway.
    Vector side(-x.dir.y,x.dir.x,0);
    for(float back:{0.f,88.f,-74.f,155.f})for(float across:{198.f,-198.f,237.f,-237.f}){
        Vector post,n;
        if(!terrain(b,x.floor+side*across-x.dir*back,post,n) || n.z<.955f ||
           std::fabs(post.z-x.floor.z)>10 || !clear(post-Vector(0,0,6),x.center+Vector(0,0,6)) ||
           !firingWalk(b,post,x.floor))continue;
        int via=postEntry(b,post);
        if(via<0)continue;
        x.via=via;x.post=post;return true;
    }
    return false;
}
inline bool launchSite(bot_t* b,int home,int cap,Launch& result){
    if(!vulpine::profiles::usable(home,0) || !vulpine::profiles::usable(cap,0) || !indexOK(b->current_wp))return false;
    int whole=WaypointDistanceFromTo(home,cap,0);
    if(whole<1000)return false;
    float best=1e8f;
    for(int i=0;i<num_waypoints;i++){
        if(!normal(i) || !vulpine::profiles::usable(i,0) || (waypoints[i].flags&W_FL_WALK))continue;
        int out=WaypointDistanceFromTo(home,i,0),left=WaypointDistanceFromTo(i,cap,0);
        int travel=WaypointDistanceFromTo(b->current_wp,i,0);
        if(out<385 || left<420 || travel<0 || out+left>whole+std::min(1650,whole/3))continue;
        float score=std::fabs(.5f*(out-left))+.33f*(out+left-whole)+.04f*travel;
        if(score>=best || !route(home,i,0) || !route(i,cap,0))continue;
        Launch x;x.home=home;
        if(!prepareLane(b,i,cap,x))continue;
        best=score;result=x;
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
    float badSince=-1,checkAt=0;
    int retries=0,turns=0;
    float waitSince=-1,approachSince=-1,frame=.033f;
    bool lining=false;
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
        e->v.deadflag==DEAD_NO && !b->nadePrimed && !e->v.waterlevel && e->v.movetype!=MOVETYPE_FLY &&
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
        if(++count>3 || !restingPipe(e) || delta.Length2D()>(locate?86.f:38.f) || std::fabs(delta.z)>14 ||
           !clear(a.lane.center+Vector(0,0,8),e->v.origin+Vector(0,0,5)))return false;
        mines[count-1]=e->v.origin;total=total+e->v.origin;
    }
    if(count!=3)return false;
    point=total*(1.f/3.f);
    for(const Vector& mine:mines)
        if((mine-point).Length2D()>30.f || std::fabs(mine.z-point.z)>9.f)return false;
    return true;
}
// A tight group can roll together. Recheck runway, trajectory and
// safety from the measured centre before inviting a carrier.
inline bool measuredLane(bot_t* b,Launch& x,const Vector& actual){
    Launch adjusted=x;
    Vector n,feet;
    if(!terrain(b,actual+Vector(0,0,32),feet,n) || n.z<.992f ||
       std::fabs(feet.z-actual.z-32)>10 || (x.post-actual).Length2D()<185)return false;
    Vector d=wp(x.cap)-feet;d.z=0;
    if(d.Length2D()<395)return false;
    adjusted.floor=feet;adjusted.center=actual;adjusted.dir=d.Normalize();
    if(!walkway(b,feet,feet-adjusted.dir*115.f) || !walkway(b,feet,feet+adjusted.dir*57.f) ||
       !launchArc(b,adjusted,230) || !launchArc(b,adjusted,285))return false;
    x=adjusted;return true;
}
// An invalid group must never be used to boost a runner. After a miss,
// recycle only the three stationary setup shots, well away from players.
inline bool resetVolley(bot_t* b,Assist& a,float now){
    if(a.badSince<0)a.badSince=now;
    if(now-a.badSince<1.3f || a.runner || a.retries>=2 || now<a.checkAt)return false;
    a.checkAt=now+.35f;
    int n=0;edict_t* e=nullptr;
    while((e=FIND_ENTITY_BY_CLASSNAME(e,"tf_gl_pipebomb")) && !FNullEnt(e)){
        if(e->free || e->v.owner!=a.source || e->v.flags&FL_KILLME)continue;
        if(++n>3 || !restingPipe(e) || (e->v.origin-a.lane.center).Length()>205 ||
           (e->v.origin-a.source->v.origin).Length()<195)return false;
        for(int i=1;i<=gpGlobals->maxClients;++i){
            auto* p=INDEXENT(i);
            if(p && !p->free && p->v.health>0 && (p->v.origin-e->v.origin).Length()<210)return false;
        }
    }
    auto& r=traps[b-bots];
    if(n!=3 || !r.launch || !retireOld(b,r,true))return false;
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
inline bool canPulse(const Assist& a,float now){
    Vector center;
    if(a.fire>=0 || a.jump<0 || now<a.jump || now>a.jump+.215f || !sourceOK(a) || !assistCarrier(a) ||
       !assistGame() || now-a.runnerLast>.13f || a.ready<0 || now-a.ready<.26f ||
       !cluster(a,center) || (center-a.observed).Length()>4 || !safeStrip(a,center))return false;
    const auto& v=a.player->v;
    if((v.flags&FL_ONGROUND) || v.velocity.z<70 || v.velocity.z>355)return false;
    const auto& x=a.lane;
    Vector d=standing(v)-center;float depth=DotProduct(d,x.dir);
    float forward=DotProduct(v.velocity,x.dir);
    float drift=std::fabs(d.x*x.dir.y-d.y*x.dir.x);
    float window=std::clamp(std::max(.033f,a.frame*.56f)*forward,6.f,16.f);
    if(std::fabs(depth-x.offset)>window || depth<8 || drift>std::clamp(depth*.38f,6.f,12.f) ||
       d.z<33 || d.z>81 || forward<145 || forward<v.velocity.Length2D()*.94f ||
       !clear(center+Vector(0,0,7),v.origin))return false;
    // The planned peak is measured from the launch floor. At this
    // instant the jumper has already climbed part of that distance.
    return spaceAt(a.runner,wp(x.cap),x.duration) &&
           arcClear(a.runner,standing(v),wp(x.cap),x.floor.z+x.peak-standing(v).z);
}
inline bool demoPlay(bot_t* b,Assist& a,float now){
    auto& x=a.lane;auto& v=b->pEdict->v;
    if(a.runner && (!assistCarrier(a) || now-a.runnerLast>.35f ||
                    (a.jump>=0 && now-a.jump>.22f))){
        a.runner=nullptr;a.jump=-1;a.refuse=now+.65f;
    }
    if(!sourceOK(a) || now>a.deadline || (pressed(b) && b->enemy.f_lastSeen+.5f>=now)){
        releasePair(a,now);return false;
    }
    if(now>a.at && now-a.at<=.105f)a.frame=now-a.at;
    a.at=now;pipeTeamHold[b-bots]=now+.20f;
    b->f_pause_time=0;b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
    v.button&=~(IN_ATTACK|IN_ATTACK2);
    if(a.ready<0){
        auto from=standing(v);
        if((x.post-from).Length2D()>5 || std::fabs(x.post.z-from.z)>10){
            if(firingWalk(b,from,x.post)){walkTo(b,x.post,true);return true;}
            if(vulpine::profiles::usable(x.via,0) && go(b,x.via))return true;
            releasePair(a,now);return false;
        }
        b->f_move_speed=b->f_side_speed=0;
        v.button|=IN_DUCK;v.button&=~IN_JUMP;
        int total=CountPipebombs(b);
        if(total>3){releasePair(a,now);return false;}
        if(total<3){
            if(pipeEmpty(b)){releasePair(a,now);return false;}
            a.stationary=0;
            lay(b,x.center,x.center+x.dir*210,3,nullptr,true,true,true);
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
        if(!measuredLane(b,x,actual)){
            resetVolley(b,a,now);return true;
        }
        a.badSince=-1;a.ready=now;a.deadline=now+50;
    }
    Vector actual;
    if(!cluster(a,actual) || (a.observed-actual).Length()>4){
        releasePair(a,now);return false;
    }
    b->f_move_speed=b->f_side_speed=0;v.button&=~IN_JUMP;v.button|=IN_DUCK;
    BotSetFacing(b,a.observed+Vector(0,0,30));
    if(canPulse(a,now)){
        a.fire=now;pipeTeamHold[b-bots]=-1;
        FakeClientCommand(b->pEdict,"detpipe",nullptr,nullptr);
    }
    return true;
}
inline bool ridePlay(bot_t* b,Assist& a,float now){
    auto& v=b->pEdict->v;auto& x=a.lane;
    if(a.fire>=0){
        if(a.runner!=b)return false;
        if(!assistCarrier(a) || grounded(b) || now-a.fire>3.3f){
            if(grounded(b)){b->f_bunnyHopTime=now-.001f;BotFindCurrentWaypoint(b);}
            releasePair(a,now);return false;
        }
        v.button&=~(IN_JUMP|IN_ATTACK|IN_ATTACK2);
        return airSteer(b,wp(x.cap),true);
    }
    if(now<a.refuse || (a.runner && a.runner!=b) || now-a.at>.23f ||
       !sourceOK(a) || v.health<42 || state[b-bots].mode!=Free ||
       !assistPlayer(b,b->pEdict,b->pEdict->serialnumber,b->last_spawn_time))return false;
    const bool ready=a.ready>=0;
    const Vector pos=standing(v);
    Vector center=x.center;
    const int laid=ready?3:CountPipebombs(a.demo);
    if(ready){
        if(!cluster(a,center) || (center-a.observed).Length()>4)return false;
    }else if(laid<1 || laid>3 || a.badSince>=0 ||
             (standing(a.source->v)-x.post).Length2D()>22)return false;
    Vector rel=pos-center;
    float along=DotProduct(rel,x.dir),side=rel.x*x.dir.y-rel.y*x.dir.x;
    Vector entry=x.floor-x.dir*105;
    float forward=DotProduct(v.velocity,x.dir);
    float lateral=v.velocity.x*x.dir.y-v.velocity.y*x.dir.x;
    bool local=rel.Length2D()<375 && std::fabs(pos.z-x.floor.z)<19 &&
        (firingWalk(b,pos,entry) ||
         (along>=-110 && along<=58 && std::fabs(side)<8 && firingWalk(b,pos,x.floor)));
    if(!a.runner){
        if(along>54 && rel.Length2D()<375)return false;
        if(!local){
            if(!indexOK(b->current_wp))return false;
            int to=WaypointDistanceFromTo(b->current_wp,x.node,0);
            int direct=WaypointDistanceFromTo(b->current_wp,x.cap,0);
            // Aim for the runway while shots are settling. A distant
            // carrier can cover most of the approach during setup.
            const float pace=std::max(160.f,runningSpeed(b));
            if(!ready && to<((3-laid)*.55f+.36f)*pace && laid<2)return false;
            if(to<0 || direct<410 || to>3120 || to+int(x.duration*pace)>direct+340 ||
               !route(b->current_wp,x.node,0) || !route(x.node,x.cap,0))return false;
        }else if(!ready && laid<2 && rel.Length2D()<165){
            return false;
        }
        a.runner=b;a.player=b->pEdict;a.playerSerial=b->pEdict->serialnumber;
        a.carrierLife=b->last_spawn_time;a.commit=now;a.jump=-1;
        a.turns=0;a.lining=false;a.waitSince=a.approachSince=-1;
    }
    if(!assistCarrier(a))return false;
    auto cancel=[&](){
        a.runner=nullptr;a.jump=-1;a.refuse=now+1.65f;b->branch_waypoint=-1;return false;
    };
    a.runnerLast=now;
    if(now-a.commit>15.f || now>a.deadline || (a.jump>=0 && now-a.jump>.215f))return cancel();
    b->f_pause_time=b->f_duck_time=0;b->flag_toss_target_index=0;
    b->f_bunnyHopTime=b->f_dontEvadeTime=now+.24f;
    b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
    v.button&=~(IN_ATTACK|IN_ATTACK2|IN_JUMP|IN_DUCK);
    if(a.jump>=0){
        steer(b,wp(x.cap),b->f_max_speed);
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
    if(now-a.approachSince>4.2f || along>78)return cancel();
    b->branch_waypoint=-1;
    bool wait=!ready || now-a.ready<.26f || !safeStrip(a,center);
    if(wait){
        if(a.waitSince<0)a.waitSince=now;
        if(now-a.waitSince>(ready?1.1f:1.85f))return cancel();
    }else a.waitSince=-1;
    // Turn onto the measured runway before accelerating, instead of
    // chasing the nearest node across the middle of the three pipes.
    bool lined=std::fabs(side)<8 && std::fabs(lateral)<46 && forward>=-12;
    if(wait || !grounded(b) || along< -122 || (!lined && along< -46) ||
       (along> -60 && (!lined || forward<145) && !a.lining))a.lining=true;
    auto back=[&](){
        if(!firingWalk(b,pos,entry))return cancel();
        Vector delta=entry-pos;float dist=delta.Length2D();
        steer(b,entry,dist<4.f?0.f:std::min(b->f_max_speed,dist*6.2f),false);
        BotSetFacing(b,wp(x.cap));return true;
    };
    if(a.lining){
        if(wait || !grounded(b) || !lined || along> -84 || along< -122)return back();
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
    if(!launchArc(b,x,forward) || !spaceAt(b,wp(x.cap),x.duration))return realign();
    const float eta=(x.offset-along)/forward;
    if(eta>std::clamp(.050f+.85f*a.frame,.083f,.133f))return true;
    if(eta<.014f || (v.oldbuttons&IN_JUMP) || !clear(center+Vector(0,0,6),v.origin))
        return realign();
    v.button|=IN_JUMP;a.jump=now;steer(b,wp(x.cap),b->f_max_speed);
    return true;
}
inline bool teamPlay(bot_t* b,int home,int cap){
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
    if(a.graph!=vulpineGraphRevision || t+.5f<a.at || a.next>t+6 || (a.demo &&
       (a.lane.cap!=cap || a.lane.home!=home || a.profile!=profile ||
        (a.fire<0?(!sourceOK(a) || t-a.at>(a.ready>=0 && !a.runner?.85f:.65f) || t>a.deadline):t-a.fire>3.4f)))){
        releasePair(a,t);a.next=t;
    }
    if(b->bot_has_flag)return a.demo && ridePlay(b,a,t);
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
        bool partner=false,carried=false,collecting=false;
        for(auto& o:bots)if(&o!=b && o.is_used && o.pEdict && !o.current_team && o.pEdict->v.health>0 &&
            (o.bot_has_flag || (o.pEdict->v.playerclass!=TFC_CLASS_SNIPER &&
             o.pEdict->v.playerclass!=TFC_CLASS_ENGINEER))){
            partner=true;if(o.bot_has_flag)carried=true;
            if(BufferedJobIndex(&o,JOB_PICKUP_FLAG)>=0)collecting=true;
        }
        if(!partner || (!carried && !collecting && BufferedJobIndex(b,JOB_PICKUP_FLAG)>=0))return false;
        a.next=t+1.25f;
        Launch x;
        if(!launchSite(b,home,cap,x))return false;
        if(resume && (setup.base-x.center).Length()>86)return false;
        int left=WaypointDistanceFromTo(b->current_wp,cap,0);
        if(left<425 || WaypointDistanceFromTo(b->current_wp,x.via,0)>left+260)return false;
        a={};a.graph=vulpineGraphRevision;a.profile=profile;a.at=t;a.lane=x;a.demo=b;a.life=b->last_spawn_time;
        a.source=b->pEdict;a.sourceSerial=a.source->serialnumber;
        a.deadline=t+std::clamp(9.f+WaypointDistanceFromTo(b->current_wp,x.via,0)/174.f,11.f,53.f);
        if(!resume)traps[b-bots]={};
    }
    return demoPlay(b,a,t);
}
