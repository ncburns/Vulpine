// Modified for Vulpine on 2026-12-19.
// SPDX-License-Identifier: GPL-2.0-or-later
// Included in namespace vulpine::ai.
// A live sighting belongs to the team defending against that carrier.
// Without an identified carrier, defend the authored objective only.
inline int anchorNear(bot_t* b,Vector where,int skip=-1,bool fire=false,bool drop=false){
    float best=1e8f;int id=-1,tm=b->current_team;
    for(int i=0;i<num_waypoints;i++){
        if(i==skip || !vulpine::profiles::usable(i,tm) ||
           (waypoints[i].flags&(W_FL_LADDER|W_FL_LIFT|W_FL_PATHCHECK|W_FL_TFC_JUMP|W_FL_JUMP)))continue;
        auto d=wp(i)-where;
        if(std::fabs(d.z)>105 || d.Length2D()>(fire?maximumSetback-10:680) ||
           d.Length2D()<(fire?(drop?flagMinimum:minimumSetback)+10:165))continue;
        int path=WaypointDistanceFromTo(b->current_wp,i,tm);
        if(path<0)continue;
        float cost=(drop?0.f:.07f*path)+std::fabs(d.Length2D()-(fire?(drop?firstFlagRange:226.f):320))+std::fabs(d.z-28.f)*1.6f;
        if(waypoints[i].flags&W_FL_TFC_PIPETRAP)cost-=(fire && drop?8.f:80.f);
        if(cost>=best || !route(b->current_wp,i,tm) || !floorAt(b,wp(i)) ||
           !clear(wp(i)-Vector(0,0,6),where+Vector(0,0,8)))continue;
        id=i;best=cost;
    }
    return id;
}
// Compare travel distances to the two bases from a shared lane
// node. On disconnected geometry use the two physical flag homes.
inline bool ownHalf(int team,Vector drop){
    int home=vulpine::profiles::map.defend(team),away=vulpine::profiles::map.home[team];
    if(!indexOK(home)||!indexOK(away))return false;
    float own=(drop-wp(home)).Length(),other=(drop-wp(away)).Length();
    if(std::min(own,other)<120)return own<=other;
    int local=-1;float nearest=215;
    for(int i=0;i<num_waypoints;i++)if(vulpine::profiles::usable(i,0) && vulpine::profiles::usable(i,1)){
        float len=(wp(i)-drop).Length();
        if(len<nearest){nearest=len;local=i;}
    }
    if(local>=0){
        int a=WaypointDistanceFromTo(local,home,1-team),z=WaypointDistanceFromTo(local,away,team);
        if(a>=0 && z>=0)return a<=z;
    }
    return own<=other;
}
inline bool assignGuard(bot_t* b,Watch& u,int anchor,edict_t* item,Vector where){
    auto& v=b->pEdict->v;const int tm=b->current_team;
    const float now=b->f_think_time;
    const bool drop=item!=nullptr;
    // The stock waypoint is 16 units off the centreline. Align the
    // sampling rays with the actual pad, keeping the navigation anchor.
    if(!drop && !usesDamLayout() && padIndex(anchor)==1)where=padCenter(1)+Vector(0,0,34);
    if(!indexOK(b->current_wp) || botdontshoot)return false;
    // Let one Demoman take a given trap. A live drop can recall the
    // current pad guard, leaving another teammate free to cover the pad.
    for(int i=0;i<32;i++){
        auto& o=bots[i];auto& other=watch[i];
        if(&o==b || !o.is_used || o.current_team!=tm || !other.live ||
           !o.pEdict || o.pEdict->v.health<=0 || o.pEdict->v.playerclass!=TFC_CLASS_DEMOMAN ||
           other.key!=vulpine::profiles::map.serial || other.player!=o.pEdict || other.spawn!=o.last_spawn_time ||
           now<other.last || now>other.last+.6f)continue;
        if(other.flag==item && other.anchor==anchor && !pipeEmpty(&o))return false;
    }
    Vector under,n;
    if(drop?!treadAt(b,where,under,n):!terrain(b,where,under,n))return false;
    int post=anchorNear(b,where);
    if(!indexOK(post))return false;
    auto& p=u.place;p=Placement{};p.origin=where;p.item=item;p.player=b->pEdict;
    p.slope=n.z<.998f;p.previous=standing(v);
    float rise=16.f*(std::fabs(n.x)+std::fabs(n.y))/n.z;
    p.floorOffset=drop ? under.z+std::clamp(where.z-under.z,9.f,16.f)-where.z :
                         under.z-27.125f-rise-where.z;
    u.player=b->pEdict;u.team=tm;u.key=vulpine::profiles::map.serial;u.spawn=b->last_spawn_time;
    u.flag=item;u.serial=item?item->serialnumber:0;u.post=post;u.anchor=anchor;
    u.entry=vulpine::profiles::map.kind==vulpine::profiles::Capture?vulpine::profiles::map.goal[1-tm]:vulpine::profiles::map.home[1-tm];
    // On an isolated pad the usual apron can be acid. Keep all eight
    // targets on the island instead of continually retrying that strip.
    u.ring=vulpine::profiles::map.kind==vulpine::profiles::Capture || drop;
    if(!u.ring && VulpineAutomatic()){
        Vector dir=inboundLane(anchor);
        for(int k=4;k<8;k++){
            Vector goal=capSlot(where,dir,k)-Vector(0,0,36),ground,normal;
            if(VulpineHazard(goal) || !terrain(b,goal+Vector(0,0,36),ground,normal) ||
               std::fabs(ground.z-where.z)>18)u.ring=true;
        }
    }
    u.settled=false;u.blocked=u.aimBlocked=-1;
    u.live=true;u.check=now;u.last=now;u.travel=now;u.nearest=1e6f;u.deadline=now+19+std::max(0,WaypointDistanceFromTo(b->current_wp,post,tm))/175.f;
    auto& r=traps[b-bots];r=Trap{};r.player=b->pEdict;r.spawn=b->last_spawn_time;
    r.ctf=vulpine::profiles::map.kind==vulpine::profiles::Capture;
    r.flag=item;r.drop=drop;r.pad=!u.ring;r.refreshed=now;r.base=where+Vector(0,0,p.floorOffset);
    return true;
}
// Dustbowl 2 has a sloping 128-unit pad between two tapered walls.
// Choose a reachable stance inside it only after normal pad fire fails.
// Recheck the walls, hull, and the dispenser on each attempted post.
inline bool recessPost(bot_t* b,Watch& u,Trap& r){
    if(u.flag || u.ring || b->current_team!=1 || usesDamLayout() || padIndex(u.anchor)!=1)return false;
    auto& p=u.place;
    const auto* device=dispenserAt(u.anchor);
    const Vector pad(-1632,-1864,r.base.z);
    const Vector offsets[]={{-20,0,0},{-39,0,0},{-32,32,0},{-32,-32,0},{18,0,0}};
    for(int j=0;j<5;++j){
        Vector stand,n,aim;
        if(!terrain(b,pad+offsets[(j+r.misses)%5],stand,n) || n.z<.96f ||
           (stand-pad).Length2D()>47)continue;
        if(device){
            Vector d=stand-device->v.origin;
            if(std::fabs(d.x)<36 && std::fabs(d.y)<36)continue;
        }
        const Vector eye=stand-Vector(0,0,6);
        if(!sideContact(b,eye,pad,0,0,aim))continue;
        int via=-1;float best=1e8f;
        for(int i=0;i<num_waypoints;++i){
            if(!vulpine::profiles::usable(i,1) || (waypoints[i].flags&(W_FL_LADDER|W_FL_LIFT|W_FL_JUMP)))continue;
            float d=(wp(i)-stand).Length();
            if(d>310 || d>=best || !route(b->current_wp,i,1) || !firingWalk(b,wp(i),stand))continue;
            via=i;best=d;
        }
        if(via<0)continue;
        p.pose=stand;p.via=via;p.local=p.picked=true;p.wait=0;p.seen=r.failed;
        p.legBest=1e6f;p.retreat=false;
        u.check=b->f_think_time;u.travel=b->f_think_time;u.nearest=1e6f;
        r.sideBank=true;r.volley=false;
        return true;
    }
    return false;
}
inline bool guardOther(bot_t* b){
    auto& v=b->pEdict->v;int tm=b->current_team;
    auto& u=watch[b-bots];auto& r=traps[b-bots];
    float now=b->f_think_time;
    const bool ctf=vulpine::profiles::map.kind==vulpine::profiles::Capture;
    if(v.playerclass!=TFC_CLASS_DEMOMAN || b->bot_has_flag || b->nadePrimed ||
       botdontshoot || pressed(b) || !indexOK(b->current_wp))return false;
    const bool empty=pipeEmpty(b);
    const int owned=CountPipebombs(b);
    // The last shot may empty both the clip and the reserve before
    // its first landing report. Finish evaluating an active eight-pipe set.
    const bool fullSet=owned>=pipeLimit;
    if(empty && (!owned || (!ctf && !(u.live && (r.full || fullSet ||
       (u.flag && owned>0 && samePost(b,u) && flagProtected(b,r.base)))))))return false;
    const int anchor=vulpine::profiles::map.defend(tm);
    if(!indexOK(anchor))return false;
    auto& item=vulpine::profiles::carried[1-tm];
    // Once identified by a carrier or home sighting, keep the team's
    // own uncarried CTF flag in sync even after a drop out of view.
    if(ctf && item.dropped()){item.pos=item.e->v.origin;item.spotted=now;}
    const bool automatic=VulpineAutomatic();
    // Retain a stationary confirmed drop while walking into position.
    // A new owner, a moving item, or a new round still cancels the post.
    bool tracking=u.live && samePost(b,u) && u.anchor==anchor &&
        u.flag==item.e && u.serial==item.serial && item.dropped() &&
        (item.e->v.origin-u.place.origin).Length()<14;
    if(tracking && now-item.spotted>2 && (item.pos-v.origin).Length()<650 &&
       clear(v.origin+v.view_ofs,item.pos+Vector(0,0,8)))item.spotted=now;
    bool spotted=item.dropped() && item.spotted>=0 && item.spotted<=now &&
        (item.pos-item.e->v.origin).Length()<=30 &&
        (ctf || (item.pos-wp(vulpine::profiles::map.home[1-tm])).Length()>100) &&
        (ctf || tracking || now-item.spotted<=4.f);
    if(ctf && item.valid()){
        bool home=item.dropped() && (item.e->v.origin-wp(anchor)).Length()<100;
        if(!home && (!spotted || (!(u.live && u.flag==item.e && samePost(b,u) &&
             (u.place.origin-item.pos).Length()<12) && !ownHalf(tm,item.pos)))){
            // Picking up the flag or crossing midfield ends this assignment.
            // A new drop on our side must not inherit its retry timer.
            u.live=false;u.until=0;u.flag=nullptr;return false;
        }
    }
    // Team-sighted flag takes precedence. A/D always retains cap duty
    // when the sighting expires, independent of the random mission roll.
    edict_t* flag=spotted?item.e:nullptr;
    // Don't approach a stale observation or prime the shot at a spot the
    // flag has already rolled through. Replan from the new resting place.
    if(flag){
        item.pos=flag->v.origin;
        if(flag->v.velocity.Length2D()>18.f || std::fabs(flag->v.velocity.z)>45.f){
            u.live=false;u.until=0;return false;
        }
    }
    auto& p=u.place;
    auto stop=[&](){u.live=false;u.until=now+1.2f;return false;};
    if(u.live && (!samePost(b,u) || u.flag!=flag || u.anchor!=anchor ||
        (flag && (u.serial!=item.serial || (p.origin-item.pos).Length2D()>(tracking && r.shot.measured?12.f:flagTolerance) || (p.origin-item.pos).Length()>18)))){u.live=false;u.until=0;}
    if(!u.live){
        if(flag && (u.flag!=flag || u.serial!=flag->serialnumber ||
           (p.origin-item.pos).Length()>18.f))u.until=0;
        if(u.until>now && u.until<now+2)return false;
        u.until=now+.55f;
        if(!assignGuard(b,u,anchor,flag,spotted?item.pos:wp(anchor)))return false;
    }
    u.last=now;r.refreshed=now;
    if(!vulpine::profiles::usable(u.post,tm) || !indexOK(u.entry))return stop();
    Vector target=r.base,axis=wp(u.entry)-target;axis.z=0;
    axis=axis.Length2D()<1?Vector(1,0,0):axis.Normalize();
    if(!flag && !ctf)axis=inboundLane(anchor);
    if(!flag && tm==1 && padIndex(anchor)>=0){
        const Vector approaches[]={Vector(0,1,0),Vector(1,0,0),Vector(0,-1,0)};
        axis=approaches[padIndex(anchor)];
    }
    int limit=pipeLimit,bits;
    learnBounce(b,r);
    if(now>=u.check){
        int before=p.count;
        p.count=pipeLayout(b,target,axis,limit,bits,!u.ring,r.sideBank);
        r.full=trapReady(p.count,limit,flag || ctf);
        if(p.count>before){
            u.deadline=now+16;u.travel=now;flagSuccess(p);
            if(flag && p.picked && !p.retreat && (standing(v)-p.pose).Length()<20){
                // Keep the actual stance that produced a settled hit. It can
                // differ slightly from the route endpoint on stairs or ramps.
                p.pose=standing(v);p.seen=r.failed;u.settled=true;u.aimBlocked=-1;
            }
        }else if(p.count<before && !r.full && (!flag || !p.count))resetAim(p,r,b);
        if(r.full)p.seen=r.failed;
        u.check=now+.15f;
    }
    // Count precision hits for steering, but keep any useful CTF ring
    // once the pipe budget or ammunition is spent. A drop elsewhere
    // starts a new assignment and re-evaluates the physical projectiles.
    if(ctf){
        bool held=r.full;
        r.full=p.count>=protectedFlag || ((fullSet || empty) && flagProtected(b,target));
        if(r.full){
            if(!held || !p.retreat)u.deadline=now+16;
            p.tries=0;p.seen=r.failed;
        }else if(held || p.retreat){
            p.picked=p.retreat=false;p.wait=0;p.tries=0;u.deadline=now+16;
            u.travel=now;u.nearest=1e6f;
        }
    }
    // If all slots or ammunition have been spent, go to cover with
    // the useful part of the set. Resume placement if a slot opens up.
    if(flag && p.count>0 && (fullSet || empty))r.full=true;
    if(!r.full && !fullSet && p.retreat){
        p.retreat=p.picked=false;p.wait=0;u.deadline=now+16;u.travel=now;
    }
    if(!r.full && !fullSet && (empty || now>u.deadline))return stop();
    b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
    b->f_bunnyHopTime=now+.33f;
    v.button&=~(IN_ATTACK|IN_ATTACK2|IN_JUMP);
    if(r.shotAt>=0 && !r.full){
        v.button&=~(IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT);
        b->f_dontEvadeTime=now+.28f;
        b->f_move_speed=b->f_side_speed=0;v.button|=IN_DUCK;return true;
    }
    if(!r.full && p.seen!=r.failed){
        // One outlier during a good volley is an aim correction. Let
        // pending rounds resolve before blacklisting a proven post.
        if(flag && p.count>0 && p.picked && (r.misses<2 || pendingMask(r))){
            if(!pendingMask(r) || r.misses<2)p.seen=r.failed;
            p.wait=0;
        }else{
            resetAim(p,r,b);u.nearest=1e6f;u.travel=now;
        }
    }
    if(!fullSet && !r.full && p.tries>=(flag?7:4))return stop();
    // Eight owned projectiles can be an old apron, an earlier drop or a
    // mix. Check the actual radius before deciding to sit on that set.
    // Preserve every close hit. Only retire a completely misplaced set.
    const bool thin=p.count==0;
    if(fullSet && !r.full && thin && !pendingMask(r) && now>r.nextShot+.2f &&
       !pipeEmpty(b) && !(b->enemy.ptr && b->enemy.f_lastSeen+.48f>=now &&
       (b->enemy.lastLocation-target).Length()<310.f) && retireOld(b,r,true)){
        p.picked=p.retreat=false;p.wait=0;p.count=0;p.tries=0;
        u.check=now+.2f;u.deadline=now+20.f;u.travel=now;r.volley=false;
        u.last=now;return true;
    }
    // A short bank still in flight has not secured the pad. Stay
    // crouched until it settles, then retreat without emptying the trap.
    if(r.sideBank && fullSet && pendingMask(r)){
        b->f_move_speed=b->f_side_speed=0;v.button|=IN_DUCK;return true;
    }
    const bool hide=r.full || fullSet;
    if(hide){
        // Keep a safe observation post instead of re-ranking the map
        // on a timer. A hit or invalid route makes this cover unsafe.
        if(!p.retreat || !vulpine::profiles::usable(p.cover,tm) || exposedPost(b,p)){
            p.retreat=true;p.picked=false;p.check=now;p.scanCover=now+.55f;
            p.cover=defendFromCover(b,p,u.post,u.entry);
            if(!indexOK(p.cover)){p.retreat=false;return stop();}
            u.nearest=1e6f;u.travel=now;
        }
        p.pose=p.hide;p.via=p.cover;
    }else if(!p.picked){
        u.settled=false;u.blocked=u.aimBlocked=-1;
        p.retreat=false;p.picked=true;p.wait=0;
        const bool retryPad=!flag && !ctf && !usesDamLayout() && padIndex(anchor)==1;
        r.sideBank=false;
        if(!(retryPad && (p.tries || r.failed) && recessPost(b,u,r))){
            p.local=pickPosition(b,p);
            if(!p.local && retryPad)recessPost(b,u,r);
        }
        if(!p.local){
            int node=anchorNear(b,target,p.tries?p.via:-1,true,flag!=nullptr);
            if(!indexOK(node))return stop();
            p.pose=wp(node);p.via=node;
        }
        u.nearest=1e6f;u.travel=now;
    }
    auto from=standing(v);
    const float range=(p.pose-from).Length();
    if(progressVia(b,p,from))u.travel=now;
    if(range+6<u.nearest){u.nearest=range;u.travel=now;}
    const bool tooClose=flag && (target-from).Length2D()<flagMinimum;
    bool move=(!hide && flag ? ((p.pose-from).Length2D()>(tooClose?1.5f:8.f) ||
        std::fabs(p.pose.z-from.z)>9.f) : range>(hide?6.f:9.f));
    if(hide){
        u.settled=(v.flags&FL_ONGROUND) && !v.waterlevel && v.movetype!=MOVETYPE_FLY &&
            (p.pose-from).Length2D()<=(u.settled?18.f:9.f) && std::fabs(p.pose.z-from.z)<=16.f;
        if(u.settled)move=false;
    }
    if(hide && !move && spawnPost(b,p,from))move=true;
    if(r.sideBank && !hide){
        move=range>6;
        b->f_dontEvadeTime=now+.28f;
    }
    if((automatic || flag) && !hide && !r.sideBank){
        const float radius=(target-from).Length2D();
        const bool safe=radius>=(flag?flagStandMin(p.pose,target,r.shot.measured):minimumSetback) && radius<=maximumSetback;
        const bool grounded=(v.flags&FL_ONGROUND) && !v.waterlevel && v.movetype!=MOVETYPE_FLY;
        // Use a wider tolerance for holding a good stance than for
        // entering it. A crouch or a minor nudge is not a failed shot.
        u.settled=grounded && safe && (p.pose-from).Length2D()<=(u.settled?18.f:10.f)
            && std::fabs(p.pose.z-from.z)<=(u.settled?17.f:11.f);
        move=!u.settled && (safe || range>2.f);
        if(u.settled)u.blocked=-1;
    }
    if(move || !(v.flags&FL_ONGROUND) || v.waterlevel || v.movetype==MOVETYPE_FLY){
        bool settling=hide && (from-p.pose).Length2D()<70.f && std::fabs(from.z-p.pose.z)<18.f;
        if(now-u.travel>(hide?5.8f:3.6f)){
            if(!hide && !flag && !r.sideBank && !usesDamLayout() && padIndex(anchor)==1){
                resetAim(p,r,b);u.travel=now;u.nearest=1e6f;return true;
            }
            if(!hide && flag && p.tries<6){
                resetAim(p,r,b);u.travel=now;u.nearest=1e6f;return true;
            }
            if(hide && indexOK(p.cover)){
                avoidCover(b,p);p.cover=-1;u.travel=now;
                BotFindCurrentWaypoint(b);return true;
            }
            return stop();
        }
        if(!v.waterlevel && v.movetype!=MOVETYPE_FLY && firingWalk(b,from,p.pose)){
            u.blocked=-1;
            walkTo(b,p.pose,flag || settling || automatic || r.sideBank);
            if((automatic || flag) && range<78){
                // Brake in the direction of travel before crossing the
                // stance. Preserve the stand-off distance on a ramp.
                Vector d=p.pose-from;d.z=0;
                float speed=DotProduct(d.Normalize(),v.velocity);
                float scale=std::clamp(1.f-speed*.075f/std::max(1.f,d.Length2D()),0.f,1.f);
                b->f_move_speed*=scale;b->f_side_speed*=scale;
            }
            if(settling)v.button|=IN_DUCK;
            return true;
        }
        if(!vulpine::profiles::usable(p.via,tm) || !go(b,p.via)){
            if(automatic && indexOK(p.via)){
                if(u.blocked<0)u.blocked=now;
                if(now-u.blocked<.58f){b->branch_waypoint=-1;return true;}
            }
            if(hide && indexOK(p.cover)){
                avoidCover(b,p);p.cover=-1;u.travel=now;
                BotFindCurrentWaypoint(b);return true;
            }
            if(!hide && !flag && !r.sideBank && !usesDamLayout() && padIndex(anchor)==1){
                resetAim(p,r,b);return true;
            }
            if(flag && !hide && p.tries<6){resetAim(p,r,b);u.travel=now;return true;}
            return stop();
        }
        u.blocked=-1;
        return true;
    }
    b->f_move_speed=b->f_side_speed=0;
    if(automatic || flag || r.sideBank){
        v.button&=~(IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT|IN_JUMP);
        b->f_dontEvadeTime=now+.28f;
    }
    if(hide){
        if(now>u.deadline && !r.full && !fullSet)return stop();
        v.button&=~(IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT|IN_JUMP);
        b->f_dontEvadeTime=now+.26f;
        holdPost(b,p,target+Vector(0,0,14));
        if(r.full)u.deadline=now+12;
        return true;
    }
    if(!p.wait)p.wait=now+3.6f;
    if((!r.sideBank && (target-from).Length2D()<(flag?flagMinimum:minimumSetback)) || (target-from).Length2D()>maximumSetback || now>p.wait){
        resetAim(p,r,b);return true;
    }
    bool busy=lay(b,target,target+axis*220,limit,flag,p.local,!u.ring,false,u.ring);
    if(r.shotAt>=0)p.wait=0;
    else if(!busy && !r.full && now>r.nextShot+.5f){
        if(u.aimBlocked<0)u.aimBlocked=now;
        if((!automatic && !flag) || now-u.aimBlocked>.62f)resetAim(p,r,b);
    }else u.aimBlocked=-1;
    return true;
}
