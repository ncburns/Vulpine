// Modified for FoXBot FG5.7 Universal on 2026-12-19. See the accompanying change notes.
// Modified for FoXBot FG5.6 Universal on 2026-12-19. See the accompanying change notes.
// Modified for FoXBot FG5.4 Universal on 2026-12-19. See the accompanying change notes.
            if(tm) {
                pads[0]={};waves[0]={};condition[0]={};
                b.current_wp=spot;b.jobType[0]=JOB_NONE;b.m_rgAmmo[3]=200;
                v.origin=wp(spot);v.v_angle.y=0;v.flags=FL_ONGROUND;
                command.clear();b.f_think_time+=3;observeWave(&b);b.f_think_time+=3;
                {
                    rememberBuild(&b,spot);
                    check(guardGun(&b) && !queuePad(&b),"Dustbowl hold the live gun");
                    noteLoss(&b);b.has_sentry=false;b.sentry_edict=nullptr;
                    check(afterLoss(&b),"Dustbowl pad released by gun loss");
                }
                check(queuePad(&b),"Red Dustbowl pad before local depot");
                auto& task=b.job[0];
                auto& a=pads[0];
                check(assess_JobBuildDispenser(&b,task)>765 && task.waypointTwo==fg5::map.goal[0] &&
                      route(spot,task.waypoint,1) && route(task.waypoint,spot,1),"Dustbowl round trip");
                const Vector entryDir[]={Vector(0,1,0),Vector(1,0,0),Vector(0,-1,0)};
                const auto front=entryDir[stage];
                if(stage==2)check(onApproach(task.waypointTwo,task.origin-padCenter(stage)) &&
                    a.stand.y<688 && std::fabs((task.origin-a.stand).Length2D()-64)<1,
                    "both stance and projected building are on the approach to cap three");
                else check(DotProduct(a.stand-padCenter(stage),front)<-36 &&
                      DotProduct(task.origin-a.stand,front)>61,"rear of the pad facing the attack");
                int legs54=0;
                // Simulate graph progress, then integrate the local movement.
                while(b.current_wp!=task.waypoint && (v.origin-a.stand).Length()>382){
                    b.f_think_time+=.16f;
                    check(placePad(&b,task)==JOB_UNDERWAY && b.goto_wp==task.waypoint &&
                          command.empty(),"active route to build position");
                    int next54=WaypointRouteFromTo(b.current_wp,task.waypoint,1);
                    check(indexOK(next54) && next54!=b.current_wp && ++legs54<num_waypoints,"progress from SG");
                    b.current_wp=next54;v.origin=wp(next54);
                }
                v.origin=wp(task.waypoint);b.current_wp=task.waypoint;
                flowRoute(&b);
                check(buildTrip(&b) && closeBuild(&b) && b.current_wp==task.waypoint,
                      "keep the dispenser entry and actual footprint separate");
                if(stage==2){
                    const auto saved=b;const auto view=v;const auto pad=a;
                    const auto oldReceipt=receipts[0];
                    for(const Vector& pos:{Vector(520,602,36),Vector(568,602,36),
                                           Vector(480,664,36),Vector(608,664,36),Vector(544,728,36)}){
                        v.origin=pos;v.velocity=Vector(120,0,0);v.flags=FL_ONGROUND;
                        command.clear();forwardDir=Vector(0,0,-1);
                        check(placePad(&b,task)==JOB_UNDERWAY && !task.phase && command.empty() &&
                              !b.f_move_speed && !b.f_side_speed,"brake on entering the lane");
                        v.velocity=Vector(0,0,0);b.f_think_time+=.08f;
                        check(placePad(&b,task)==JOB_UNDERWAY && a.choice==0 && command.empty() &&
                              !b.f_move_speed && !b.f_side_speed,"turn in place without chasing the old mark");
                        forwardDir=(look-v.origin-v.view_ofs).Normalize();b.f_think_time+=.2f;
                        check(placePad(&b,task)==JOB_UNDERWAY && task.phase==1 && command=="build" && cmdArg=="1" &&
                              onApproach(a.cap,v.origin+forwardDir*64-deviceCenter(a.cap)),
                              "project dispenser into the incoming lane from either side");
                        constructionReply("#Build_noroom");const auto rejected=task.origin;
                        check(placePad(&b,task)==JOB_UNDERWAY && !task.phase &&
                              (task.origin-rejected).Length2D()>=24,"rejected local site changes footprint");
                        b=saved;v=view;a=pad;receipts[0]=oldReceipt;command.clear();
                    }
                }
                forwardDir=Vector(1,0,0);
                const auto center=padCenter(stage);
                int n=0;
                while(n++<152 && task.phase==0){
                    v.button=0;b.f_think_time+=.04f;
                    check(placePad(&b,task)==JOB_UNDERWAY,"finish pad approach");
                    if(task.phase>0)break;
                    Vector next=v.origin+Vector(b.f_move_speed,-b.f_side_speed,0)*.04f;
                    Vector floor,norm;
                    check(terrain(&b,next,floor,norm) && std::fabs(floor.z-next.z)<18.1f,"walk to pad on supported ground");
                    v.origin=floor;
                    forwardDir=(look-v.origin-v.view_ofs).Normalize();
                }
                std::cout<<"Dustbowl pad "<<stage+1<<" via "<<task.waypoint<<" ticks "<<n
                         <<" offset "<<(task.origin-center).Length2D()<<std::endl;
                check(n<=std::array<int,3>{42,35,6}[stage] && task.phase==1 && command=="build" && cmdArg=="1" &&
                      (stage==2?onApproach(task.waypointTwo,task.origin-center):(task.origin-center).Length2D()<=34),"build at measured objective");
                Vector face=forwardDir;face.z=0;
                if(stage==2)check(onApproach(task.waypointTwo,v.origin+face.Normalize()*64-center),
                    "actual projected dispenser clears the Dustbowl goal");
                else check(DotProduct(v.origin-center,front)<-36 && DotProduct(face.Normalize(),front)>.98f &&
                      (v.origin+face.Normalize()*64-center).Length2D()<=34,
                      "Engineer's actual stance and projected build both clear");
                std::cout<<"Dustbowl stand-off "<<(v.origin-center).Length2D()<<std::endl;
                auto first=a.stand;
                const Vector originalBase=task.origin;
                b.f_think_time+=.04f;
                constructionReply("#Build_noroom");
                check(placePad(&b,task)==JOB_UNDERWAY && task.phase==0 &&
                    (a.stand-first).Length2D()>15 && (stage==2?a.stand.y<688:DotProduct(a.stand-center,front)<-36),
                    "rejected command selects a different safe stance");
                if(stage==2)check((originalBase-task.origin).Length2D()>=32 &&
                    DotProduct(task.origin-a.stand,face.Normalize())>63 &&
                    (first-a.stand).Length2D()<36 && onApproach(task.waypointTwo,task.origin-center),
                    "move the footprint sideways without crossing the goal or reversing aim");
                v.origin=a.stand;forwardDir=task.origin-v.origin;forwardDir.z=0;
                forwardDir=forwardDir.Normalize();b.f_think_time+=.04f;
                check(placePad(&b,task)==JOB_UNDERWAY && task.phase==1,"issue from safe alternate");
                command.clear();
                constructionReply("#Engineer_building");
                b.f_think_time+=.6f;
                check(placePad(&b,task)==JOB_UNDERWAY && task.phase==2 && !b.has_dispenser &&
                        command.empty(),"a start reply protects construction until the server creates the device");
                edict_t device{},item{},carrier{};
                device.v.classname=sizeof("dustbowl\0models/sentry3.mdl");device.v.team=2;
                device.v.health=100;device.v.origin=task.origin-Vector(0,0,23);
                device.v.owner=b.pEdict;dispEnt=&device;b.m_rgAmmo[3]=100;
                b.f_think_time+=2.2f;
                check(placePad(&b,task)==JOB_TERMINATED && watchingPad(&b),"confirm Dustbowl dispenser");
                item.v.owner=&carrier;item.v.impulse=300+stage;shootFlag=&item;
                carrier.v.health=95;carrier.v.team=1;carrier.v.solid=SOLID_SLIDEBOX;
                const auto approach=front;
                carrier.v.origin=center+approach*99+Vector(0,0,25);
                carrier.v.velocity=approach*295;watchPad(&b);
                check(command.empty(),"hold when leaving pad");
                b.f_think_time+=.05f;carrier.v.velocity=-carrier.v.velocity;watchPad(&b);
                check(command=="detdispenser","Dustbowl incoming carrier detonation");
            {
                auto oldClients=gpGlobals->maxClients;auto saved=other;
                auto center54=padCenter(padIndex(a.cap));
                Vector along=front;
                auto runWatch=[&](){command.clear();b.f_think_time+=.4f;watchPad(&b);};
                auto& runner=carrier.v;
                runner.origin=center54+along*(enabled()?145:129)+Vector(0,0,20);
                runner.velocity=-along*285;
                runWatch();check(command=="detdispenser","intercept runner 49 units before capture");
                gpGlobals->maxClients=1;
                other.v=runner;item.v.owner=nullptr;item.v.solid=SOLID_TRIGGER;
                item.v.origin=center54+Vector(0,0,8);
                other.v.origin=center54+along*91+Vector(0,0,22);
                other.v.velocity=along*285;
                runWatch();check(command.empty(),"Blue moving away from dropped flag");
                other.v.velocity=-along*285;other.v.team=2;
                runWatch();check(command.empty(),"Red moving to dropped flag");
                other.v.team=1;item.v.effects=EF_NODRAW;
                runWatch();check(command.empty(),"inactive flag");
                item.v.effects=0;item.v.origin=item.v.origin+along*112;
                runWatch();check(command.empty(),"drop off pad");
                item.v.origin=center54+Vector(0,0,8);
                runWatch();check(command=="detdispenser","Blue reaching flag before pickup on live cap");
                gpGlobals->maxClients=oldClients;other=saved;command.clear();
            }
            {
                const auto save=b;const auto savedView=v;const auto before=state[0];
                auto oldLife=lives[0];auto oldWave=waves[0];
                auto& job=b.job[0];job.phase=0;b.jobType[0]=JOB_MAINTAIN_OBJECT;
                b.current_wp=spot;v.origin=wp(spot);v.flags=FL_ONGROUND;v.view_ofs=Vector(0,0,28);
                b.current_weapon.iId=TF_WEAPON_SHOTGUN;
                b.f_think_time+=.45f;b.f_dispenserDetTime=b.f_think_time+.3f;
                b.m_rgAmmo[3]=100;v.button=0;device.v.health=80;device.v.max_health=150;
                serviceTrips[0]={};item.v.owner=nullptr;item.v.solid=SOLID_TRIGGER;item.v.effects=0;
                item.v.origin=center+Vector(0,0,10);command.clear();
                watchPad(&b);universal(&b);
                check(serviceTrips[0].slot<0 && command.empty(),"leave active Dustbowl trap in place with flag nearby");
                item.v.origin=wp(fg5::map.home[0]);b.f_think_time+=.08f;
                watchPad(&b);
                bool visiting=universal(&b);
                auto& trip=serviceTrips[0];
                check(visiting && trip.slot==0 && trip.viaStand && b.goto_wp==trip.via &&
                      command.empty() && watchingPad(&b),"immediate Dustbowl repair route after the return");
                int path=WaypointDistanceFromTo(spot,trip.via,1);
                check(path>3150 && trip.until>b.f_think_time+path/245.f,"budget the full route back");
                const int access=trip.via;
                int hits=0;selections.clear();v.v_angle.y=0;v.velocity=Vector(0,0,0);
                // Replay graph legs, then integrate movement until the wrench can reach.
                for(int step=0;step<250 && device.v.health<150;step++){
                    const int prior=navCalls;
                    v.button=0;b.f_think_time+=.06f;watchPad(&b);
                    check(universal(&b) && trip.slot==0 && command.empty(),"stay on dispenser repair");
                    if(navCalls!=prior){
                        const int next=WaypointRouteFromTo(b.current_wp,access,1);
                        check(indexOK(next) && next!=b.current_wp,"progress along the actual Red access route");
                        const float dt=(wp(next)-wp(b.current_wp)).Length()/280.f;
                        b.f_think_time+=dt;b.current_wp=next;v.origin=wp(next);continue;
                    }
                    Vector at=standing(v)+Vector(b.f_move_speed,-b.f_side_speed,0)*.06f;
                    Vector floor,normal;
                    if(terrain(&b,at,floor,normal))at=floor;
                    const bool crouched=v.button&IN_DUCK;
                    v.flags=FL_ONGROUND|(crouched?FL_DUCKING:0);v.view_ofs.z=crouched?12:28;
                    v.origin=at-Vector(0,0,crouched?18:0);
                    forwardDir=(look-v.origin-v.view_ofs).Normalize();
                    if(!selections.empty() && selections.back()=="tf_weapon_spanner")b.current_weapon.iId=TF_WEAPON_SPANNER;
                    if(v.button&IN_ATTACK){
                        check(crouched && b.current_weapon.iId==TF_WEAPON_SPANNER &&
                              (device.v.origin-v.origin).Length()<64,"in wrench range at pad");
                        ++hits;device.v.health+=35;
                    }
                }
                check(hits==2 && device.v.health==150,"continue until repaired across a health update");
                v.button=0;b.f_think_time+=.05f;watchPad(&b);
                check(!fieldRepair(&b) && trip.slot<0 && watchingPad(&b),"stop at full health with the trap still armed");
                std::cout<<"Dustbowl "<<stage+1<<" repair route "<<path<<", access "<<access<<", wrench swings "<<hits<<std::endl;
                b=save;v=savedView;state[0]=before;lives[0]=oldLife;waves[0]=oldWave;
                serviceTrips[0]={};command.clear();
            }
                shootFlag=dispEnt=nullptr;b.has_dispenser=false;b.dispenser_edict=nullptr;
                b.jobType[0]=JOB_NONE;device.free=true;watchPad(&b);
                b.m_rgAmmo[3]=200;b.f_think_time+=.5f;
                check(replacePad(&b) && queuePad(&b) && padPriority(&b,task)==797,"Dustbowl pad replacement after removal");
                check(!queuePad(&b),"unique Dustbowl rebuild");
                pads[0]={};command.clear();b.jobType[0]=JOB_NONE;
            }
