// Modified for Vulpine on 2026-12-24.
// Modified for Vulpine on 2026-12-19.
// SPDX-License-Identifier: GPL-2.0-or-later
// Real map geometry and graph, synthetic game responses.
#include "engineering56.inc"
        {
            for(float dt:{.016f,.05f,.10f,.16f,.25f}){
                Vector distance(58,-40,0),speed(-95,60,0);
                for(int k=0;k<90 && distance.Length2D()>6;k++){
                    speed=buildApproach(distance,speed,dt,225);
                    auto after=distance-speed*dt;
                    check(DotProduct(after,distance)>0,"placement correction must not overshoot");
                    distance=after;
                }
                check(distance.Length2D()<=6,"arrive in build range at variable intervals");
            }
            setup(TFC_CLASS_ENGINEER,room,1);
            b.jobType[0]=JOB_BUILD_SENTRY;b.currentJob=0;
            b.m_rgAmmo[3]=200;weapon_defs[TF_WEAPON_SPANNER].iAmmo1=3;
            windows[0]=GateBuild{};
            if(stage==2){
                check(rateSite(905,5).id<0,"reject screened side lane");
                for(int k:{709,867}){
                    Vector d=wp(WaypointFindNearestAiming(wp(k)))-wp(k);
                    d.z=0;d=d.Normalize();
                    auto st=station(k,0,d);
                    check(walkway(&b,wp(k),st) && walkway(&b,st,st+d*64) &&
                          finalAim(k,st+d*64,d) && floorAt(&b,st+d*64),"03 and offset SG have both a sightline and footing");
                }
            }
            auto& gate=b.job[0];gate.waypoint=room;
            Vector dir=wp(WaypointFindNearestAiming(wp(room)))-wp(room);dir.z=0;dir=dir.Normalize();
            if(!stage){dir=Vector(-1,0,0);v.origin=bayStand(-1,0);}
            if(stage==2){dir=spillwayAim();v.origin=station(room,0,dir);}
            forwardDir=dir;
            for(int i=0;i<5;i++){
                Vector stand=stage?station(room,i,dir):bayStand(-1,i);
                if(stage==2){
                    auto base=stand+dir*64;
                    check(base.y<=-3054 && base.y>=-3080 && base.x>2552 && base.x<2696 &&
                          walkway(&b,base,base+dir*60.f) && walkway(&b,wp(629),stand),
                          "room to walk up and build with reserve at the inner trim");
                    for(float x:{2312.f,2432.f,2552.f})
                        check(clear(base,Vector(x,-1862,-1712)),"low gun sees the gate landing");
                    if(i){
                        Vector step=stand-station(room,i-1,dir);
                        check(step.y<0 && step.Length2D()>32,"change footprint and gain clearance after refusal");
                    }
                }
                check(walkway(&b,stand,stand+dir*64),"full build footprint and clear route to gun");
            }
            v.flags|=FL_DUCKING;v.origin.z-=18;
            check(buildWindow(&b,gate)==JOB_UNDERWAY && command.empty() && !(v.button&IN_DUCK),"stand up at window");
            v.flags=FL_ONGROUND;v.origin=stage?station(room,0,dir):bayStand(-1,0);b.f_think_time+=.15f;
            buildWindow(&b,gate);b.f_think_time+=.2f;
            check(buildWindow(&b,gate)==JOB_UNDERWAY && command=="build" && cmdArg=="2","first window build");
            command.clear();
            if(stage==2){constructionReply("#Build_noroom");b.f_think_time+=.04f;}
            else b.f_think_time+=1.6f;
            check(buildWindow(&b,gate)==JOB_UNDERWAY && !gate.phase && windows[0].attempt==1,"unacknowledged attempt retries");
            buildWindow(&b,gate);
            check(std::hypot(b.f_move_speed,b.f_side_speed)>40,"step to next window station");
            v.origin=stage?station(room,1,dir):bayStand(-1,1);
            buildWindow(&b,gate);b.f_think_time+=.21f;buildWindow(&b,gate);
            check(command=="build" && gate.phase==1,"second build from another station");
            command.clear();
            edict_t base{},engine{};
            base.v.origin=windows[0].expected-Vector(0,0,31);base.v.owner=b.pEdict;
            if(stage!=1)sgBase=&base;
            if(stage==2)b.m_rgAmmo[3]=70;
            b.f_think_time+=.3f;buildWindow(&b,gate);
            check(command.empty() && gate.phase==(stage==1?1:2) &&
                assess_JobBuildSentry(&b,gate)==PRIORITY_MAXIMUM,"hold through base or delayed acknowledgement");
            b.f_think_time+=stage==1?.2f:5.f;
            sgBase=nullptr;gunEnt=&engine;engine.v.health=91;engine.v.owner=b.pEdict;
            engine.v.origin=base.v.origin;
            if(stage==2)engine.v.owner=&base;
            gateTime::beginMap(VULPINE_DAM_MAP);
            gateTime::think(stage==0?"gate_1_mm":stage==1?"cap1":"cap2",b.f_think_time-7);
            auto interrupted=pendingSentries[0];
            check(buildWindow(&b,gate)==JOB_TERMINATED && b.sentry_edict==&engine && b.has_sentry &&
                 b.sentryWaypoint==room && command.empty(),"hold completed gate gun with or without observing the base");
            check(gateDuty(&b),"Dam gate assignment survives build");
            // Replay a real interruption. The scheduler has lost the
            // old job, the entity and the private receipt still exist.
            check(interrupted.player==b.pEdict,"request recorded before server confirmation");
            pendingSentries[0]=interrupted;b.has_sentry=false;b.sentry_edict=nullptr;b.sentryWaypoint=-1;
            constructionReply("#Sentry_built");
            check(!pendingSentries[0].finished,"team announcement is not personal proof");
            constructionReply("#Sentry_finish");
            auto* actual=engine.v.owner;edict_t wrong{};wrong.v.flags=FL_CLIENT;
            engine.v.owner=&wrong;reconcileSentry(&b);
            check(!b.has_sentry && pendingSentries[0].finished,"reject a different engineer's sentry");
            engine.v.owner=actual;reconcileSentry(&b);
            check(b.has_sentry && b.sentry_edict==&engine && b.sentryWaypoint==room &&
                  !pendingSentries[0].player,"recover interrupted window construction exactly once");
            b.f_think_time+=42.99f;rotateGateGun(&b);check(command.empty(),"Dam hold until ten");
            b.f_think_time+=.02f;rotateGateGun(&b);
            check(command=="rotatesentry180","Dam ten second gate turn");
            gateTime::beginMap("");
            gunEnt=nullptr;
        }
        {
            setup(TFC_CLASS_DEMOMAN,post,1);
            places[0]=Placement{};
            b.current_weapon.iId=TF_WEAPON_PL;b.current_weapon.iClip=5;
            job_struct cap{};cap.waypoint=post;
            b.current_wp=approachPad(stage+3);v.origin=wp(b.current_wp);
            check(holdCap(&b,cap)==JOB_UNDERWAY && !(v.button&IN_ATTACK) && std::hypot(b.f_move_speed,b.f_side_speed)>0,
                "a walkable last leg from the Red approach");
            auto& place=places[0];
            Vector first=place.pose;
            v.flags=FL_ONGROUND|FL_DUCKING;v.origin=first-Vector(0,0,18);v.view_ofs.z=12;
            forwardDir=Vector(1,0,0);holdCap(&b,cap);
            forwardDir=(look-v.origin-v.view_ofs).Normalize();holdCap(&b,cap);
            check((v.button&IN_ATTACK) && forwardDir.z<-.935f && forwardDir.z>-.99999f && (v.origin-wp(stage+3)).Length2D()>=minimumSetback,"crouch and fire from dry offset");
            edict_t miss{};miss.v.owner=b.pEdict;
            miss.v.origin=wp(stage+3)+Vector(0,94,-71);
            pipeEnt=&miss;pipes=1;
            int bits=0;
            check(!pipeLayout(&b,traps[0].base,frontOfCap(stage),8,bits,true),"reject pipe below rim");
            b.f_think_time+=1.25f;holdCap(&b,cap);
            check(place.tries==1 && (place.pose-first).Length2D()>28 && !(v.button&IN_ATTACK),"move after losing shot below cap");
            pipeEnt=nullptr;pipes=0;
            // Test all four dry stances, including the extremes.
            for(int i=0;i<4;i++){
                Vector at=capPose(stage+3,i);
                check(firingWalk(&b,at,wp(pipeApproach(stage+3))),"safe retreat from each cap stance");
            }
        }
        {
            int near=std::array<int,3>{90,244,478}[stage];
            setup(TFC_CLASS_DEMOMAN,near,1);
            b.current_weapon.iId=TF_WEAPON_PL;b.current_weapon.iClip=4;
            flag=edict_t{};flag.v.impulse=300+stage;flag.v.origin=wp(near)-Vector(0,0,24);
            places[0]=Placement{};shootFlag=&flag;
            observe(&b,&flag);
            auto& job=b.job[0];
            check(b.jobType[0]==JOB_DEFEND_FLAG && valid(&b,job),"nearby drop assigned");
            auto& place=places[0];auto& trap=traps[0];
            guard(&b,job);
            check(place.picked && place.local,"close dry position by dropped flag");
            v.flags=FL_DUCKING|FL_ONGROUND;v.view_ofs.z=12;
            v.origin=place.pose-Vector(0,0,18);
            forwardDir=Vector(1,0,0);
            guard(&b,job);
            forwardDir=(look-v.origin-v.view_ofs).Normalize();
            v.velocity.x=11.f;
            guard(&b,job);
            check(!(v.button&IN_ATTACK),"finish braking before the unmeasured opener");
            v.velocity.x=0;
            guard(&b,job);
            check(trap.shotAt>0 && (v.button&IN_ATTACK),"actually send launcher fire at an undefended drop");
            Vector before=place.pose;
            b.f_think_time+=.49f;guard(&b,job);
            check(!(v.button&IN_ATTACK) && !place.tries,"wait for first landing");
            b.f_think_time+=.78f;
            guard(&b,job);
            check(place.tries==1 && (place.pose-before).Length2D()>=26 && !(v.button&IN_ATTACK),"missing round changes launch position");
            before=place.pose;
            v.origin=before-Vector(0,0,18);
            b.f_think_time+=.25f;
            forwardDir=Vector(1,0,0);guard(&b,job);forwardDir=(look-v.origin-v.view_ofs).Normalize();guard(&b,job);
            check(v.button&IN_ATTACK,"retry from new position");
            edict_t salvo[8]{};pipes=seriesN=1;series=salvo;
            for(int k=0;k<8;k++){
                salvo[k].v.origin=flag.v.origin+Vector(std::cos(k*.785398f),std::sin(k*.785398f),0)*24;
                salvo[k].v.owner=b.pEdict;
            }
            b.f_think_time+=.57f;guard(&b,job);
            check(place.count==1 && !place.tries,"close observed landing counts");
            salvo[0].v.velocity.x=130;
            b.f_think_time+=.2f;guard(&b,job);
            check(!place.count && place.tries==1 && !(v.button&IN_ATTACK),"pipe rolling away requires reposition");
            salvo[0].v.velocity.x=0;seriesN=pipes=5;
            b.f_think_time+=.3f;guard(&b,job);
            check(place.count==5 && place.retreat && trap.full && indexOK(place.cover) &&
                (b.goto_wp==place.cover || walkway(&b,standing(v),place.hide)) &&
                (place.hide-flag.v.origin).Length2D()>190,"withdraw outside blast after laying ring");
            check(!generated.rooms.marked.empty() && !VulpineSpawnRoom(wp(place.cover)) &&
                  !VulpineSpawnRoom(place.hide),"flag trap cover clears both teams' spawn rooms");
            const auto view=postView(&b,place,place.hide);
            check(view && (place.hide-watchMark(place)).Length2D()<=watchRange &&
                  walkway(&b,wp(place.cover),place.hide),"reachable watch overlooks flag or final approach");
            check(place.screen?crouchHidden(place.hide,place.watch):view==CrouchView,
                  "use a direct crouched watch if no screened observer is available");
            std::cout<<"Stage "<<stage+1<<" guard WP "<<place.cover<<" lane "<<place.watch.x<<","<<place.watch.y<<","<<place.watch.z<<" corner "<<place.corner<<" screened "<<place.screen<<"."<<std::endl;
            v.origin=place.hide-Vector(0,0,18);b.current_wp=place.cover;
            b.f_think_time+=.4f;guard(&b,job);
            check(!(v.button&IN_ATTACK) && ((v.button&IN_DUCK) || view==StandingView),"watch from cover");
            // Remain on the confirmed drop even past the normal sighting timeout.
            for(int tick=0;tick<85;++tick){
                b.f_think_time+=.42f;v.button=0;
                check(guard(&b,job)==JOB_UNDERWAY && place.retreat && ((v.button&IN_DUCK) || view==StandingView) &&
                      !(v.button&IN_ATTACK),"hold a stationary trap from concealment");
            }
            gpGlobals->maxClients=1;other.v.solid=SOLID_SLIDEBOX;other.v.team=1;
            other.v.origin=flag.v.origin+Vector(0,0,25);
            other.v.view_ofs=Vector(0,0,28);
            if(view==StandingView){v.flags=FL_ONGROUND;v.origin=place.hide;v.view_ofs.z=28;}
            command.clear();b.f_think_time+=.07f;
            const bool observed=seesEntrant(v.origin+v.view_ofs,other.v);
            check(trapCheck(&b) && (observed?command=="detpipe":command.empty()),"respond only to an observable trigger");
            gpGlobals->maxClients=0;
            series=nullptr;seriesN=pipes=0;
            flag.v.owner=&other;
            check(guard(&b,job)==JOB_TERMINATED,"role resets when carried");
            shootFlag=nullptr;
        }
        if(stage==0){
            int ramp=99;
            setup(TFC_CLASS_DEMOMAN,ramp,1);
            b.current_weapon.iId=TF_WEAPON_PL;b.current_weapon.iClip=5;
            places[0]=Placement{};flag=edict_t{};flag.v.impulse=300;
            Vector normal,stand;
            flag.v.origin=wp(ramp)-Vector(0,0,24);
            check(terrain(&b,flag.v.origin,stand,normal) && normal.z<.998f,"actual pitched surface");
            observe(&b,&flag);
            auto& j=b.job[0];
            check(valid(&b,j),"reachable ramp drop");
            guard(&b,j);
            check(places[0].local && places[0].slope,"use offset stance immediately for ramp");
            v.origin=places[0].pose-Vector(0,0,18);v.flags|=FL_DUCKING;v.view_ofs.z=12;
            forwardDir=Vector(0,1,0);guard(&b,j);
            b.f_think_time+=.2f;forwardDir=(look-v.origin-v.view_ofs).Normalize();guard(&b,j);
            check((v.button&IN_ATTACK) && (v.origin-flag.v.origin).Length2D()>=flagMinimum && forwardDir.z<-.96f,"steep shot on actual ramp");
        }
#include "volley52.inc"
        {
            // Follow the real next-hop chain from each attack lane, rather
            // than starting at a preselected launch. The fixture advances
            // time and positions. It does not apply server impulses.
            const int lanes[3][3]={{103,79,-1},{259,300,294},{500,547,-1}};
            int passed=0;
            for(int via:lanes[stage]){
                if(via<0)continue;
                for(int cls:{TFC_CLASS_SOLDIER,TFC_CLASS_MEDIC,TFC_CLASS_SCOUT,TFC_CLASS_DEMOMAN,TFC_CLASS_SPY}){
                    setup(cls,via,0);
                    b.bot_has_flag=true;b.f_think_time=30;b.last_spawn_time=2;
                    m.spawn=2;m.last=30;m.chosen=true;m.routePicked=true;
                    b.goto_wp=stage+3;b.branch_waypoint=-1;
                    b.grenades[0]=b.grenades[1]=1;v.armorvalue=70;v.health=90;
                    if(cls==TFC_CLASS_SOLDIER){b.current_weapon.iId=TF_WEAPON_RPG;b.current_weapon.iClip=1;}
                    else if(cls!=TFC_CLASS_DEMOMAN && cls!=TFC_CLASS_SPY){v.health=50;v.armorvalue=0;}
                    b.f_max_speed=cls==TFC_CLASS_SCOUT?370.f:cls==TFC_CLASS_MEDIC?310.f:245.f;
                    v.maxspeed=b.f_max_speed;
                    int capID=stage+3;
                    bool started=false;
                    for(int at=via,k=0;k<82 && at!=capID && indexOK(at);k++){
                        b.current_wp=at;v.origin=wp(at);
                        b.f_think_time+=.45f;v.button=0;
                        drive(&b);
                        if(m.mode==Air || m.mode==RunUp){started=true;break;}
                        at=WaypointRouteFromTo(at,capID,0);
                    }
                    if(!started || m.land!=capID)std::cerr<<"stage, lane, class, at, land "<<stage<<" "<<via<<" "<<cls<<" "<<b.current_wp<<" "<<m.land<<"\n";
                    check(started && m.land==capID && m.carrying,"commit the boost to the cap along each approach");
                    if(cls==TFC_CLASS_SOLDIER){
                        // A stationary carrier needs a few strides on long launches.
                        // Supply run-up velocity as the fixture has no player physics.
                        if(m.mode==RunUp){
                            check(m.boost==Rocket && !(v.button&(IN_ATTACK|IN_JUMP)) &&
                                (wp(capID)-v.origin).Length2D()>455.f &&
                                std::hypot(b.f_move_speed,b.f_side_speed)>180.f,
                                "accelerate along the clear long rocket runway");
                            Vector to=wp(capID)-v.origin;to.z=0;
                            v.velocity=to.Normalize()*v.maxspeed;
                            b.f_think_time+=.04f;v.button=0;drive(&b);
                        }
                        check(m.mode==Air && m.boost==Rocket && (v.button&IN_JUMP),"carrier launch from live approach");
                        b.f_think_time+=.02f;v.flags=0;v.velocity.z=240;v.button=0;
                        drive(&b);
                        check((v.button&IN_ATTACK) && v.v_angle.x>60,"fire down during initial rise");
                        b.current_weapon.iClip=0;v.button=0;b.f_think_time+=.09f;
                        drive(&b);check(!(v.button&IN_ATTACK),"no second press after ammo consumed");
                    }else{
                        const bool frag=cls==TFC_CLASS_DEMOMAN || cls==TFC_CLASS_SPY;
                        check(command==(frag?"+gren1":"+gren2") && m.mode==RunUp,"select handheld fuse on route");
                        float t=m.prime;
                        // Move to the chosen launch node, then allow a
                        // small lateral deviation before the fuse expires.
                        for(int frame=1;frame<=190 && m.mode!=Air;frame++){
                            b.f_think_time=t+frame*.02f+.006f;
                            if(frame>=133){b.current_wp=m.from;v.origin=m.start;}
                            if(frame>=164){
                                if(frame==164)v.origin=v.origin+Vector(5,3,0);
                                Vector ahead=wp(m.land)-v.origin;ahead.z=0;
                                v.velocity=ahead.Normalize()*runningSpeed(&b);
                            }
                            v.button=0;drive(&b);
                        }
                        if(m.mode!=Air)std::cerr<<"failed "<<cls<<" station "<<via<<" stage "<<stage<<" mode "<<int(m.mode)<<" fuse "<<b.f_think_time-t<<" dist "<<(wp(capID)-v.origin).Length2D()<<"\n";
                        check(m.mode==Air && (v.button&IN_JUMP) && m.held,"timed takeoff with lateral deviation");
                        b.f_think_time=t+4.11f;v.flags=0;v.button=0;
                        drive(&b);
                        check(!m.held && command==(frag?"-gren1":"-gren2"),"handheld release after launch");
                    }
                    ++passed;
                }
            }
            std::cout<<"Stage "<<stage+1<<" carrier approach command sequences "<<passed<<".\n";
        }

        {
            // An empty reservation must not lock out a loaded Demo beside
            // the flag. A functioning ring must never be stolen.
            int node=std::array<int,3>{90,244,478}[stage];
            setup(TFC_CLASS_DEMOMAN,node,1);
            reset(1,TFC_CLASS_DEMOMAN,post);
            auto& mate=bots[1];
            weapon_defs[TF_WEAPON_PL].iAmmo1=2;
            b.current_weapon.iId=TF_WEAPON_PL;b.current_weapon.iClip=4;
            flag=edict_t{};flag.v.impulse=300+stage;flag.v.origin=wp(node)-Vector(0,0,24);
            observe(&mate,&flag);
            check(valid(&mate,mate.job[0]),"second guard starts with assignment");
            edict_t keeper{};keeper.v.owner=mate.pEdict;keeper.v.origin=flag.v.origin;
            pipeEnt=&keeper;
            check(!canRelieve(&b,&mate,flag.v.origin),"keep a functioning guard assignment");
            pipeEnt=nullptr;
            observe(&b,&flag);
            check(valid(&b,b.job[0]) && !valid(&mate,mate.job[0]),"nearby loaded Demo takes bare flag");
            mate.is_used=false;
            b.current_weapon.iClip=0;b.m_rgAmmo[2]=0;
            job_struct resupply{};resupply.waypoint=bagID;
            check(assess_JobGetAmmo(&b,resupply)>assess_JobDefendFlag(&b,b.job[0]),"empty guard can obtain ammo");
            b.m_rgAmmo[2]=6;
            places[0]=Placement{};traps[0]=Trap{};
            auto& j=b.job[0];guard(&b,j);
            v.origin=places[0].pose-Vector(0,0,18);
            v.view_ofs.z=12;v.flags|=FL_DUCKING;
            guard(&b,j);
            check((v.button&IN_RELOAD) && !(v.button&IN_ATTACK),"reload before firing");
            v.button=0;
            b.current_weapon.iClip=3;forwardDir=Vector(0,0,1);
            guard(&b,j);
            Vector stale=places[0].pose;
            b.f_think_time+=3.6f;guard(&b,j);
            b.f_think_time+=.1f;guard(&b,j);
            check(places[0].tries && (stale-places[0].pose).Length2D()>=25,
                 "stalled aim cannot cause indefinite crouching");
        }
        {
            // The cap duty is active, and a high-origin goal lands right
            // beside a crouched defender before any pipe has been fired.
            int cap=stage+3;
            setup(TFC_CLASS_DEMOMAN,approachPad(cap),1);
            b.current_weapon.iId=TF_WEAPON_PL;b.current_weapon.iClip=5;
            b.currentJob=1;b.jobType[1]=JOB_PIPETRAP;
            auto& padJob=b.job[1];padJob.waypoint=post;
            v.flags|=FL_DUCKING;v.view_ofs.z=12;
            v.origin=capPose(cap,0)-Vector(0,0,18);
            places[0]=Placement{};traps[0]=Trap{};
            flag=edict_t{};flag.v.origin=wp(cap);flag.v.impulse=stage+300;
            shootFlag=&flag;
            b.f_think_time=51+stage*5;
            followFlag(&b);
            check(b.jobType[0]==JOB_DEFEND_FLAG && valid(&b,b.job[0]) &&
                   assess_JobDefendFlag(&b,b.job[0])>assess_JobPipetrap(&b,padJob),
                 "live flag beats current cap job");
            b.currentJob=0;forwardDir=Vector(0,0,1);
            guard(&b,b.job[0]);
            check(places[0].picked && !(v.button&IN_ATTACK) && (places[0].pose-flag.v.origin).Length2D()>=flagMinimum,
                 "move back from the shorter cap stance on a fresh flag drop");
            v.origin=places[0].pose-Vector(0,0,18);b.f_think_time+=.5f;
            guard(&b,b.job[0]);
            forwardDir=(look-v.origin-v.view_ofs).Normalize();
            guard(&b,b.job[0]);
            check((v.button&IN_ATTACK) && traps[0].flag==&flag && forwardDir.z<-.935f && forwardDir.z>-.99999f && (v.origin-flag.v.origin).Length2D()>=flagMinimum,
                "a high flag pivot cannot stall a crouched cap guard");
            shootFlag=nullptr;
        }
