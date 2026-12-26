// Modified for Vulpine on 2026-12-19.
// SPDX-License-Identifier: GPL-2.0-or-later
// Included in namespace vulpine::ai.
// The game owns health, build costs and wrench range. Keep FoXBot's
// current job intact throughout a short service trip.
struct Part {
    edict_t* e=nullptr;
    int serial=0;
    float high=0,retry=0;
};
struct Service {
    edict_t* player=nullptr;
    float spawn=0,last=0,next=0,until=0,stall=0,hp=0,best=0;
    int slot=-1,via=-1;
    Part part[4]{}; // Own equipment plus one nearby friendly device.
    bool localOnly=false,viaStand=false,flagHold=false;
    int remaining=INT_MAX;
    float swing=-1,stepUntil=0;
    int approach=0;
    Vector step{0,0,0};
};
inline Service serviceTrips[32]{};
// Treat an unattended flag on the pad as a live threat too. Test the
// item, not just the carrier. A hidden, inactive item is not a drop.
inline bool flagNearDevice(const bot_t* b,const edict_t* device,int cap){
    const int known=padIndex(cap);
    edict_t* item=nullptr;
    while((item=FIND_ENTITY_BY_CLASSNAME(item,"item_tfgoal")) && !FNullEnt(item)){
        if(item->free || (item->v.flags&FL_KILLME))continue;
        if(known>=0 && item->v.impulse-300!=known)continue;
        auto* p=item->v.owner;
        if(p){
            if(p->free || p->v.health<=0 || p->v.team!=2-b->current_team)continue;
            Vector delta=p->v.origin-device->v.origin;
            if(delta.Length()<=545 || (delta+p->v.velocity*.4f).Length()<400)return true;
        }else if(!(item->v.effects&EF_NODRAW) && item->v.solid!=SOLID_NOT &&
                 (known>=0 || vulpine::profiles::objectiveItem(item,1-b->current_team)) &&
                 (item->v.origin-device->v.origin).Length()<405)return true;
    }
    return false;
}
// A teammate's equipment is an opportunity for a stationary swing, never
// a destination. Revalidate our gun every frame, even on an untagged map.
inline float sentryCapacity(const edict_t* g){
    if(g->v.max_health>0)return g->v.max_health;
    const auto* name=g->v.model?STRING(g->v.model):"";
    if(std::strstr(name,"sentry3.mdl"))return 216.f;
    if(std::strstr(name,"sentry2.mdl"))return 180.f;
    return 150.f;
}
inline bool freeWrench(const bot_t* b){
    const auto& v=b->pEdict->v;
    if(!grounded(b) || v.movetype==MOVETYPE_FLY || v.waterlevel || metal(b)<45 ||
       (b->enemy.ptr && b->enemy.f_lastSeen+.65f>b->f_think_time) || buildingHere(b) ||
       b->sentryThrow.gun || BufferedJobIndex(b,JOB_BUILD_SENTRY)>=0)return false;
    if(!b->has_sentry)return true;
    auto* gun=b->sentry_edict;
    if(!gun || gun->free || (gun->v.flags&FL_KILLME) || gun->v.health<=0 ||
       gun->v.health+.5f<sentryCapacity(gun) || !gun->v.model ||
       !std::strstr(STRING(gun->v.model),"sentry3.mdl") ||
       (b->sentry_ammo>=0 && b->sentry_ammo<100))return false;
    const Vector diff=v.origin-gun->v.origin;
    return diff.Length2D()<=55 && std::fabs(diff.z)<=55;
}
inline bool fieldRepair(bot_t* b,bool friendsOnly=false){
    auto& v=b->pEdict->v;
    if(v.playerclass!=TFC_CLASS_ENGINEER || b->bot_has_flag || (!friendsOnly && !tactics(b)) || b->current_team<0 || b->current_team>=MAX_TEAMS)return false;
    auto& trip=serviceTrips[b-bots];
    float now=b->f_think_time;
    if(trip.player!=b->pEdict || trip.spawn!=b->last_spawn_time || now<trip.last){
        trip={};trip.player=b->pEdict;trip.spawn=b->last_spawn_time;
    }
    trip.last=now;
    if(friendsOnly && trip.slot>=0 && trip.slot!=3)trip.slot=-1;
    edict_t* parts[]={b->dispenser_edict,b->tpEntrance,b->tpExit,trip.part[3].e};
    const int tags[]={-1,b->tpEntranceWP,b->tpExitWP,-1};
    auto usableDevice=[&](edict_t* e,int k){
        if(!e || e->free || !e->v.classname || e->v.health<=0 ||
           (e->v.flags&FL_KILLME) || (e->v.effects&EF_NODRAW))return false;
        bool depot=!std::strcmp(STRING(e->v.classname),"building_dispenser");
        bool sentry=!std::strcmp(STRING(e->v.classname),"building_sentrygun");
        if(!depot && !sentry && std::strcmp(STRING(e->v.classname),"building_teleporter"))return false;
        if(sentry && k!=3)return false;
        if(k==3 && (e==b->sentry_edict || e==b->dispenser_edict || e==b->tpEntrance || e==b->tpExit))return false;
        if(k<3 && depot!=(k==0))return false;
        int tm=BotTeamColorCheck(e);
        if((e->v.team && e->v.team!=b->current_team+1) || (tm>=0 && tm!=b->current_team))return false;
        auto* owner=e->v.owner;
        if(!owner)owner=e->v.euser1;
        bool known=owner && !owner->free && (owner->v.flags&(FL_CLIENT|FL_FAKECLIENT));
        if(known && owner!=b->pEdict && owner->v.team!=b->current_team+1)return false;
        if(k==3 && known && owner==b->pEdict)return false;
        // TFC can clear team, owner and colormap on a finished dispenser.
        // Use the builder's equipment record, never distance or skin.
        if(k==3 && !known && !e->v.team && tm<0){
            for(auto& maker:bots){
                if(!maker.is_used || !maker.pEdict || maker.pEdict->free ||
                   maker.pEdict->v.playerclass!=TFC_CLASS_ENGINEER)continue;
                if(sentry ? (maker.has_sentry && maker.sentry_edict==e) :
                   depot ? (maker.has_dispenser && maker.dispenser_edict==e) :
                   (maker.tpEntrance==e || maker.tpExit==e))
                    return &maker!=b && maker.current_team==b->current_team &&
                           maker.pEdict->v.team==b->current_team+1;
            }
            return false;
        }
        if(k==3)return e->v.team==b->current_team+1 || tm==b->current_team ||
                         (known && owner->v.team==b->current_team+1);
        return !known || owner==b->pEdict;
    };
    auto valid=[&](int k){return usableDevice(parts[k],k);};
    auto limit=[](const edict_t* e){
        if(!std::strcmp(STRING(e->v.classname),"building_sentrygun"))return sentryCapacity(e);
        if(e->v.max_health>0)return e->v.max_health;
        return std::strcmp(STRING(e->v.classname),"building_dispenser")?80.f:150.f;
    };
    auto full=[&](int k){
        const auto& h=trip.part[k];
        return std::max(h.high,limit(h.e));
    };
    auto finish=[&](float delay){
        if(trip.slot>=0){
            trip.part[trip.slot].retry=now+delay;
            trip.slot=-1;trip.next=now+.14f;
            if(!friendsOnly && liveGun(b)){b->goto_wp=b->sentryWaypoint;b->branch_waypoint=-1;}
        }
        return false;
    };
    // A refilling job can stay buffered while a real repair is in progress.
    // A gun under attack, an upgrade and an active build still have priority.
    const auto* history=completedSites(b);
    const bool gate=gateDuty(b);
    const bool pad=watchingPad(b);
    // Keep checking a damaged, armed cap dispenser even when another
    // job is active. On a return, reconsider it on the very next frame.
    const bool damagedPad=pad && valid(0) && parts[0]->v.health+.5f<limit(parts[0]) &&
        pads[b-bots].cap==defendedPad(b);
    const bool danger=damagedPad && flagNearDevice(b,parts[0],pads[b-bots].cap);
    const bool resumed=damagedPad && !danger && trip.flagHold;
    trip.flagHold=danger;
    if(resumed){
        trip.next=trip.part[0].retry=0;
        if(trip.slot>0)trip.slot=-1;
    }
    const bool posted=gate || postOwner(b) || (guardGun(b) && !pad && (!history || history->prior<0));
    const auto nearby=[&](edict_t* e){
        if(gate)return !needsMetal(b) && (e->v.origin-v.origin).Length()<55 &&
            (v.origin-b->sentry_edict->v.origin).Length2D()<62;
        if(!posted)return true;
        if((e->v.origin-v.origin).Length()<91)return true;
        return (v.origin-b->sentry_edict->v.origin).Length2D()<=122 &&
            (e->v.origin-b->sentry_edict->v.origin).Length2D()<=142 &&
            std::fabs(e->v.origin.z-b->sentry_edict->v.origin.z)<58;
    };
    const auto busy=[&](int job){
        int id=BufferedJobIndex(b,job);
        return id>=0 && b->job[id].phase>0;
    };
    if(b->nadePrimed || requested(b) || (b->enemy.ptr && b->enemy.f_lastSeen+.65f>now &&
       b->enemy.f_seenDistance<600) || b->f_injured_time+.65f>now || metal(b)<2 || v.waterlevel>1 ||
       urgentRepair(b) || upgrading(b) || gateClaim(b) ||
       busy(JOB_BUILD_SENTRY) || busy(JOB_BUILD_DISPENSER) || busy(JOB_BUILD_TELEPORT) ||
       BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0 || BufferedJobIndex(b,JOB_GET_UNSTUCK)>=0 ||
       BufferedJobIndex(b,JOB_PUSH_BUTTON)>=0 || BufferedJobIndex(b,JOB_BIN_GRENADE)>=0 ||
       (!pad && BufferedJobIndex(b,JOB_BUILD_DISPENSER)>=0) ||
       ((replacePad(b) || (afterLoss(b) && !b->has_dispenser)) && !dispenserAt(defendedPad(b))))
       return finish(.16f);
    const bool localOnly=posted || !indexOK(b->current_wp) || buildingHere(b) ||
        (!pad && BufferedJobIndex(b,JOB_BUILD_SENTRY)>=0) || (liveGun(b) && waves[b-bots].quietAt>now) ||
        (BufferedJobIndex(b,JOB_GET_AMMO)>=0 && metal(b)<24);
    auto assigned=[&](const edict_t* e){
        for(const auto& other:serviceTrips)
            if(&other!=&trip && other.slot>=0 && other.last>=now-.32f && other.last<=now &&
               other.part[other.slot].e==e && other.part[other.slot].serial==e->serialnumber)return true;
        return false;
    };
    auto threatened=[&](int k){
        if(!k && pad)return damagedPad?danger:flagNearDevice(b,parts[k],pads[b-bots].cap);
        if(k==3 && !std::strcmp(STRING(parts[k]->v.classname),"building_dispenser")){
            for(auto& owner:bots)
                if(owner.is_used && owner.dispenser_edict==parts[k] && watchingPad(&owner))
                    return flagNearDevice(&owner,parts[k],pads[&owner-bots].cap);
        }
        return false;
    };
    if(trip.slot<0){
        if(now<trip.next)return false;
        trip.next=now+.25f;
        // No approach route or shoulder steps for a teammate's equipment.
        float nearest=55.01f;
        parts[3]=nullptr;
        if(freeWrench(b))for(const char* cls:{"building_sentrygun","building_dispenser","building_teleporter"}){
            edict_t* unit=nullptr;
            while((unit=FIND_ENTITY_BY_CLASSNAME(unit,cls)) && !FNullEnt(unit)){
                if(unit==parts[0] || unit==parts[1] || unit==parts[2] || !usableDevice(unit,3) ||
                   unit->v.health+.5f>=limit(unit) || assigned(unit))continue;
                float dist=(v.origin-unit->v.origin).Length2D();
                if(dist<nearest && std::fabs(v.origin.z-unit->v.origin.z)<56 && nearby(unit)){parts[3]=unit;nearest=dist;}
            }
        }
        float best=1e8f;
        for(int k=friendsOnly?3:0;k<4;k++){
            if(!valid(k) || !nearby(parts[k]) || assigned(parts[k]))continue;
            auto* e=parts[k];auto& h=trip.part[k];
            if(h.e!=e || h.serial!=e->serialnumber)h={e,e->serialnumber,e->v.health,0};
            h.high=std::max(h.high,e->v.health);
            if(now<h.retry || e->v.health+.5f>=full(k))continue;
            if((!k && !red(b) && b->f_dispenserDetTime>0) || threatened(k))continue;
            float dist=(e->v.origin-v.origin).Length();
            int via=-1,tm=b->current_team;bool viaStand=false;
            TraceResult sight{};
            UTIL_TraceLine(v.origin+v.view_ofs,e->v.origin+Vector(0,0,8),dont_ignore_monsters,b->pEdict,&sight);
            if(dist>136 || (sight.pHit!=e && (sight.flFraction<1 || sight.fStartSolid || sight.fAllSolid))){
                // The cap can be several thousand units away and marked
                // for attackers only. Reuse the bidirectional approach to
                // the original construction stance, including on Dustbowl.
                const auto& watch=pads[b-bots];
                if(!k && damagedPad && !danger && !posted && !buildingHere(b) &&
                   indexOK(b->current_wp) && (watch.stand-e->v.origin).Length()<130){
                    via=padAccess(b,watch.cap,watch.stand);
                    if(indexOK(via)){
                        dist=WaypointDistanceFromTo(b->current_wp,via,tm);
                        viaStand=dist>=0;
                    }
                }
                if(!viaStand){
                    if(k==3 || localOnly || (indexOK(tags[k]) && !WaypointAvailable(tags[k],b->current_team)))continue;
                    // A gun on the other side of a one-way tag must have a
                    // reachable return station. A direct link to its marker
                    // is optional on the stock graph.
                    const int back=liveGun(b)?approachSite(b,b->sentryWaypoint):-1;
                    if(liveGun(b) && !indexOK(back))continue;
                    float low=1e8f;
                    for(int i=0;i<num_waypoints;i++){
                        if(!vulpine::profiles::usable(i,tm) || waypoints[i].flags&(W_FL_LADDER|W_FL_LIFT|W_FL_JUMP))continue;
                        auto diff=wp(i)-e->v.origin;
                        if(diff.Length2D()>224 || std::fabs(diff.z)>62)continue;
                        int cost=WaypointDistanceFromTo(b->current_wp,i,tm);
                        if(cost<0 || cost>3150 || cost+1.6f*diff.Length()>=low || !route(b->current_wp,i,tm) ||
                           !clear(wp(i)+Vector(0,0,12),e->v.origin+Vector(0,0,8)))continue;
                        if(liveGun(b) && !route(i,back,tm))continue;
                        via=i;low=cost+1.6f*diff.Length();
                    }
                    if(via<0){h.retry=now+.8f;continue;}
                    dist=low;
                }
            }
            float score=dist+e->v.health/full(k)*200;
            if(k==0 && pad)score=-1; // safe, damaged cap trap before ancillary devices
            if(score<best){best=score;trip.slot=k;trip.via=via;trip.viaStand=viaStand;}
        }
        if(trip.slot<0)return false;
        trip.localOnly=!trip.viaStand && (localOnly || trip.slot==3);
        trip.hp=parts[trip.slot]->v.health;trip.best=1e6f;
        trip.remaining=trip.viaStand?WaypointDistanceFromTo(b->current_wp,trip.via,b->current_team):INT_MAX;
        trip.until=now+(trip.slot==3?2.5f:18.f)+(trip.viaStand?std::min(trip.remaining/160.f,55.f):0.f);
        trip.stall=now+3.5f;
        trip.swing=-1;trip.approach=0;trip.stepUntil=0;
    }
    int k=trip.slot;auto& h=trip.part[k];auto* e=parts[k];
    if(e!=h.e || !valid(k) || h.serial!=e->serialnumber || e->v.health+.5f>=full(k))
        return finish(0);
    h.high=std::max(h.high,e->v.health);
    if(k==3 && (!freeWrench(b) || (e->v.origin-v.origin).Length2D()>55 ||
       std::fabs(e->v.origin.z-v.origin.z)>=56))return finish(.3f);
    if(!nearby(e) || threatened(k) || (!k && !red(b) && b->f_dispenserDetTime>0))return finish(.4f);
    if(trip.viaStand){
        if(!damagedPad || posted || !indexOK(trip.via))return finish(.2f);
        // A good route can lead away from the pad before it comes back.
        if(indexOK(b->current_wp)){
            const int left=WaypointDistanceFromTo(b->current_wp,trip.via,b->current_team);
            if(left>=0 && left<trip.remaining){trip.remaining=left;trip.stall=now+3.5f;}
        }
    }
    if(now>trip.until || now>trip.stall)return finish(1.5f);
    Vector face=e->v.absmax.z>e->v.absmin.z?center(e):e->v.origin+Vector(0,0,6);
    float d=(face-v.origin).Length2D();
    if(d<trip.best-9 || e->v.health>trip.hp){trip.stall=now+3.5f;trip.best=d;}
    if(e->v.health>trip.hp){trip.swing=-1;trip.stepUntil=0;trip.approach=0;}
    trip.hp=e->v.health;
    if(k!=3)b->branch_waypoint=-1;
    b->f_pause_time=0;b->f_dontEvadeTime=now+.3f;
    b->f_bunnyHopTime=now+.4f;
    v.button&=~(IN_ATTACK|IN_ATTACK2|IN_RELOAD);
    TraceResult tr{};
    UTIL_TraceLine(v.origin+v.view_ofs,face,dont_ignore_monsters,b->pEdict,&tr);
    const bool screened=tr.pHit!=e && (tr.flFraction<1 || tr.fStartSolid || tr.fAllSolid);
    if(k==3){
        // Keep the existing post. Stop at once on a blocked swing, a lost
        // target or a lack of progress. Never enter the movement code below.
        if(screened || d>55 || (trip.swing>=0 && now-trip.swing>.9f))return finish(1.f);
        v.button&=~(IN_FORWARD|IN_BACK|IN_JUMP|IN_MOVELEFT|IN_MOVERIGHT);
        b->f_move_speed=b->f_side_speed=0;
        BotSetFacing(b,face);
        v.button|=IN_DUCK;b->f_duck_time=now+.14f;
        if(b->current_weapon.iId!=TF_WEAPON_SPANNER)UTIL_SelectItem(b->pEdict,"tf_weapon_spanner");
        else if(linedUp(b,face,.976f)){
            Vector forward;
            UTIL_MakeVectorsPrivate(v.v_angle,forward,nullptr,nullptr);
            TraceResult contact{};const auto eye=v.origin+v.view_ofs;
            UTIL_TraceLine(eye,eye+forward*64,dont_ignore_monsters,b->pEdict,&contact);
            if(contact.pHit==e && !contact.fStartSolid && !contact.fAllSolid){
                v.button|=IN_ATTACK;
                if(trip.swing<0)trip.swing=now;
            }
        }
        return true;
    }
    if(trip.viaStand && serviceCrossing(b,trip.via))return true;
    if(trip.viaStand && (d>132 || std::fabs(face.z-v.origin.z)>62 || screened)){
        auto stand=pads[b-bots].stand;
        const Vector here=standing(v);
        if(grounded(b) && v.movetype!=MOVETYPE_FLY && (here-stand).Length()<382 &&
           (here-stand).Length2D()>5 && firingWalk(b,here,stand)){
            walkTo(b,stand,true);return true;
        }
        if(!WaypointAvailable(trip.via,b->current_team))return finish(.3f);
        b->goto_wp=trip.via;
        if(!BotNavigateWaypoints(b,false))return finish(.5f);
        return true;
    }
    if((d>139 && (d>230 || !indexOK(trip.via) || (standing(v)-wp(trip.via)).Length()>74)) ||
       std::fabs(face.z-v.origin.z)>62 ||
       screened){
        if(localOnly || trip.localOnly || !vulpine::profiles::usable(trip.via,b->current_team))return finish(.36f);
        b->goto_wp=trip.via;
        if(!BotNavigateWaypoints(b,false))return finish(3);
        return true;
    }
    if(!grounded(b) || v.movetype==MOVETYPE_FLY)return finish(.18f);
    b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
    v.button&=~(IN_FORWARD|IN_BACK|IN_JUMP|IN_MOVELEFT|IN_MOVERIGHT);
    BotSetFacing(b,face);
    b->f_move_speed=b->f_side_speed=0;
    // A low teleporter is easy to miss from standing height. Aim at
    // its actual bounds, close to the near edge and crouch. Move to a
    // different shoulder if a series of swings restores no health.
    Vector here=standing(v),radial=here-face;radial.z=0;
    if(d<1)radial=Vector(1,0,0);
    radial=radial.Normalize();
    if(trip.swing>=0 && now-trip.swing>.86f && trip.stepUntil<=now){
        trip.swing=-1;
        if(trip.approach>=2)return finish(3);
        Vector side(-radial.y,radial.x,0);
        if(trip.approach++ & 1)side=-side;
        for(float shift : {23.f,-23.f,14.f,-14.f}){
            Vector step=face+radial*33.f+side*shift;step.z=here.z;
            if(posted && (step-b->sentry_edict->v.origin).Length2D()>120)continue;
            if(walkway(b,here,step) && clear(step,face)){
                trip.step=step;trip.stepUntil=now+.6f;
                trip.stall=now+2.7f;break;
            }
        }
    }
    if(now<trip.stepUntil && (trip.step-here).Length2D()>4.f){
        if(walkway(b,here,trip.step)){
            steer(b,trip.step,100,false);return true;
        }
    }
    trip.stepUntil=0;
    if(d>42 || d<24){
        Vector next=face+radial*38.f;next.z=here.z;
        if(posted && (next-b->sentry_edict->v.origin).Length2D()>120 && d>91)return finish(.35f);
        if(!firingWalk(b,here,next))return finish(.65f);
        steer(b,next,std::clamp(std::fabs(d-38)*5.f,34.f,151.f),false);
    }
    if(d<=61){
        v.button|=IN_DUCK;b->f_duck_time=now+.14f;
        if(b->current_weapon.iId!=TF_WEAPON_SPANNER)UTIL_SelectItem(b->pEdict,"tf_weapon_spanner");
        else if(linedUp(b,face,.976f) && (face-v.origin-v.view_ofs).Length()<66){
            Vector forward;
            UTIL_MakeVectorsPrivate(v.v_angle,forward,nullptr,nullptr);
            TraceResult aim{};
            UTIL_TraceLine(v.origin+v.view_ofs,v.origin+v.view_ofs+forward*std::min(64.f,(face-v.origin-v.view_ofs).Length()),dont_ignore_monsters,b->pEdict,&aim);
            if(aim.pHit!=e && (aim.pHit || aim.flFraction<1 || aim.fStartSolid || aim.fAllSolid))return true;
            v.button|=IN_ATTACK;
            if(trip.swing<0)trip.swing=now;
        }
    }
    return true;
}
