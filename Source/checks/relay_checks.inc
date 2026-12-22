// SPDX-License-Identifier: GPL-2.0-or-later
// Optional four-point split-trigger fixture (junob7.bsp plus its v5 FWP).
// Keep the script stuck at the opening phase throughout. Use the real
// navigation driver, static hulls and item scan, with simulated game events.
static void relayChecks(const char* markers,const char* level){
    using namespace vulpine::ai;
    in.close();in.clear();in.open(level,std::ios::binary);
    int len=get<int>();check(len>124 && len<128*1024*1024,"split trigger BSP");
    std::vector<unsigned char> raw(len);in.read((char*)raw.data(),len);
    lump(planes);lump(nodes);lump(leaves);lump(roots);lump(clips);lump(hulls);in.close();
    world.pStringBase="unlisted";world.mapname=0;world.maxClients=2;
    gateTime::beginMap("unlisted");
    flat=hole=shut=shutHull=testWall=overhead=false;hit=nullptr;spyScene=0;
    for(auto& bot:bots)bot.is_used=false;
    auto wasQuiet=botdontshoot;botdontshoot=true;
    driveRoute=true;
    const Vector centers[]={{-1492,1948,-2500},{2860,2496,-2220},{624,1048,-2156},{2072,-2568,-1932}};
    for(bool custom:{true,false}){
        num_waypoints=0;VulpineClear();++vulpineGraphRevision;
        std::fill_n(blue_av,8,false);std::fill_n(red_av,8,false);
        blue_av[0]=red_av[0]=blue_av[6]=blue_av[7]=true;
        if(custom){
            in.clear();in.open(markers,std::ios::binary);
            num_waypoints=get<int>();check(num_waypoints>10 && num_waypoints<=MAX_WAYPOINTS,"waypoint file");
            for(int i=0;i<num_waypoints;++i)waypoints[i]=get<WAYPOINT>();
            loadEdges();in.close();WaypointRouteInit();
            sequence=vulpine::readRelay(raw.data(),raw.size());VulpineMatchPosts();
            check(postMask==15,"paired objective markers determine defensive phases");
        }else{
            vulpine::Graph g;
            check(vulpine::build(raw.data(),raw.size(),g) && VulpineInstall(std::move(g)),"auto routes");
        }
        check(sequence.size()==4 && VulpineRelayStage()==0,"merge eight brushes into four points");
        for(int pass=0;pass<2;++pass){
            const int team=pass,red=1-team;
            pickupInfo::used=0;edict_t items[4]{};
            secondEnemy=&people[0];int old=-1;
            VulpineFollowFlag(0,team);
            for(int i=0;i<4;++i){
                const auto& leg=sequence[i];
                check(leg.item==i+1 && (Vector(leg.pad.x,leg.pad.y,leg.pad.z)-centers[i]).Length()<2,"scoring center");
                if(i && !pass){
                    VulpineScored(sequence[i-1].signal.c_str());
                    VulpineScored(sequence[i-1].signal.c_str());
                    UpdateFlagCarrierList();
                    check(VulpineRelayStage()==i && vulpine::profiles::available() && !vulpine::profiles::waiting.valid() &&
                          vulpine::profiles::map.defend(red)!=old,"immediate retreat during flag delay");
                }
                auto& item=items[i];
                item.v.origin=Vector(leg.stand.x,leg.stand.y,leg.stand.z);item.v.solid=SOLID_TRIGGER;
                pickupInfo::read(&item,"item_tfgoal","goal_no",std::to_string(i+1).c_str());
                // Second run skips both the scoring callback and the free flag frame.
                if(pass)item.v.owner=&people[0];
                shootFlag=&item;
                if(i==0)reset(0,TFC_CLASS_MEDIC,0);
                auto& b=bots[0];auto& v=b.pEdict->v;
                b.bot_skill=4;b.current_team=team;v.team=team+1;b.mission=ROLE_ATTACKER;
                b.bot_has_flag=false;b.f_think_time+=20;v.flags=FL_ONGROUND;
                b.f_max_speed=v.maxspeed=320;b.last_spawn_time=1;
                UpdateFlagCarrierList();
                const int cap=vulpine::profiles::map.destination(team),home=vulpine::profiles::map.home[team];
                check(VulpineRelayStage()==i && cap!=old && indexOK(home) && indexOK(cap) &&
                      vulpine::profiles::map.defend(red)==cap && (wp(cap)-centers[i]).Length()<112 &&
                      (wp(home)-item.v.origin).Length()<112 && route(home,cap,team),"current, reachable endpoints");
                std::cout<<(custom?"Authored":"Generated")<<" team "<<team<<" point "<<i+1<<" "<<home<<"->"<<cap<<std::endl;
                if(i){
                    const int from=custom?old:generated.nodes[old].links.front();
                    if(custom){
                        // The file omits the downward link from one post.
                        // Replay the map's actual ladder brush and both landings.
                        edict_t brush{};
                        brush.v.absmin=Vector(-1280,3146,-2616);
                        brush.v.absmax=Vector(-1248,3148,-2160);
                        int tried=0,climbed=0;
                        for(int id=0;id<num_waypoints;id++){
                            const auto& w=waypoints[id];
                            if(!(w.flags&W_FL_SNIPER) || w.script_flags!=(1<<(i-1)))continue;
                            if((w.flags&W_FL_TEAM_SPECIFIC) && (w.flags&W_FL_TEAM)!=team)continue;
                            reset(1,TFC_CLASS_SNIPER,id);
                            auto& s=bots[1];auto& sv=s.pEdict->v;
                            s.current_team=team;sv.team=1+team;sv.flags=FL_ONGROUND;
                            s.f_max_speed=sv.maxspeed=300;s.current_weapon.iId=TF_WEAPON_SNIPERRIFLE;
                            s.jobType[0]=JOB_SNIPE;s.job[0].phase=3;s.job[0].waypoint=id;
                            s.currentJob=0;s.f_snipe_time=s.f_pause_time=32;s.goto_wp=s.branch_waypoint=id;
                            orders[1]={s.pEdict,s.pEdict->serialnumber,team,team,old,old};
                            autoClimbs[1]={};syncLevel(&s);refreshOrders(&s);
                            check(!WaypointAvailable(id,team) && !route(cap,id,team),
                                  "retired role is not a new destination");
                            ++tried;
                            bool isolated=WaypointDistanceFromTo(id,cap,team)<0;
                            if(isolated){
                                check(!leaveIsolatedPost(&s,orders[1]),"no blind drop without a real ladder");
                                orders[1].exitSurvey=0;
                            }
                            testLadder=&brush;
                            check(universal(&s) && indexOK(s.goto_wp) && s.goto_wp!=id,
                                  "leave the former perch via a valid route");
                            if(isolated){
                                ++climbed;
                                check(s.goto_wp==118 && orders[1].exitBase==117,"walk to real ladder top");
                                sv.origin=wp(s.goto_wp);s.current_wp=s.goto_wp;s.f_think_time+=.2f;
                                Vector aim{};
                                check(universal(&s) && aimRungs(&s,aim) && aim.y<0,
                                      "align with the descending face");
                                sv.flags=0;sv.movetype=MOVETYPE_FLY;sv.origin.z-=80;s.f_think_time+=.4f;
                                check(universal(&s) && aimRungs(&s,aim) && aim.z<0,
                                      "continue down after attachment");
                                sv.flags=FL_ONGROUND;sv.movetype=MOVETYPE_WALK;
                                sv.origin=wp(117);s.f_think_time+=.5f;
                                check(!aimRungs(&s,aim) && s.current_wp==117 &&
                                    universal(&s) && s.goto_wp!=117 && route(117,s.goto_wp,team),
                                      "resume the active route from the foot");
                            }
                            s.is_used=false;testLadder=nullptr;
                        }
                        check(tried==(i==1?4:i==2?7:1) && climbed==(i==1?1:0),
                              "cover every former authored Sniper post");
                        std::cout<<"  previous Sniper posts vacated "<<tried<<std::endl;
                    }
                    // Simulate a Sniper who survived the capture at a stale job.
                    for(int side:{team,red}){
                        reset(1,TFC_CLASS_SNIPER,from);
                        auto& s=bots[1];auto& sv=s.pEdict->v;
                        s.current_team=side;sv.team=1+side;sv.flags=FL_ONGROUND;
                        s.f_max_speed=sv.maxspeed=300;s.current_weapon.iId=TF_WEAPON_SNIPERRIFLE;
                        s.jobType[0]=JOB_SNIPE;s.job[0].phase=3;s.job[0].waypoint=old;
                        s.jobBlacklist[0].type=JOB_SNIPE;s.currentJob=0;
                        s.f_snipe_time=s.f_pause_time=32;s.goto_wp=s.branch_waypoint=old;
                        orders[1]={s.pEdict,s.pEdict->serialnumber,side,team,old,old};
                        syncLevel(&s);refreshOrders(&s);
                        check(s.jobType[0]==JOB_NONE && s.jobBlacklist[0].type==JOB_NONE &&
                            !s.f_pause_time && !s.f_snipe_time && s.goto_wp<0 && s.branch_waypoint<0,
                            "both Snipers abandon old posts and pending orders");
                        const int post=relayPerch(&s);
                        std::cout<<"  scope "<<side<<" from "<<from<<" post "<<post<<" view "<<orders[1].view<<std::endl;
                        check(indexOK(post) && post!=old && route(from,post,side),"reachable new sightline");
                        auto& lane=activeLane();
                        int shot=orders[1].view;
                        check(indexOK(shot) && (side==team?1:-1)*(lane.closest(wp(shot))-lane.closest(wp(post)))>0,
                            "attacker scans ahead and defender scans back along the entry route");
                        if(side==team){
                            check(universal(&s) && s.goto_wp==post,"support Sniper leaves the previous cap");
                            s.f_think_time+=5;refreshOrders(&s);
                            check(relayPerch(&s)==post,"en route Sniper holds the current post beyond survey time");
                        }
                        sv.origin=wp(post);s.current_wp=post;s.jobType[0]=JOB_SNIPE;
                        s.job[0].waypoint=post;s.job[0].phase=3;s.f_think_time+=.1f;
                        refreshOrders(&s);
                        check(s.jobType[0]==JOB_SNIPE && assess_JobSnipe(&s,s.job[0])>0,
                            "current post survives the next frame");
                        look=Vector(0,0,0);
                        check(sweepLane(&s) && DotProduct((look-sv.origin-sv.view_ofs).Normalize(),
                            (laneAim(shot)-sv.origin-sv.view_ofs).Normalize())>.97f,
                            "actual facing command follows the visible approach");
                        s.is_used=false;
                    }
                    reset(1,TFC_CLASS_ENGINEER,cap);
                    auto& e=bots[1]; auto& ev=e.pEdict->v;
                    e.current_team=red;ev.team=1+red;ev.flags=FL_ONGROUND;
                    e.f_max_speed=ev.maxspeed=260; e.last_spawn_time=1;
                    e.m_rgAmmo[3]=200;weapon_defs[TF_WEAPON_SPANNER].iAmmo1=3;
                    e.jobType[0]=JOB_MAINTAIN_OBJECT;e.job[0].waypoint=old;
                    e.currentJob=0;e.has_sentry=true;e.sentryWaypoint=-1;command.clear();
                    orders[1]={e.pEdict,e.pEdict->serialnumber,red,team,old,old};
                    syncLevel(&e);refreshOrders(&e);
                    check(e.jobType[0]==JOB_NONE && command=="detsentry","release obsolete gun and repair order");
                    e.has_sentry=false;command.clear();universal(&e);
                    check(engineer(&e) && stagedGateSite(&e)<0,"continuous cap has no phantom gate");
                    int gun=authored(&e,W_FL_TFC_SENTRY);
                    std::cout<<"  gun "<<gun<<" distance "<<(indexOK(gun)?(wp(gun)-wp(cap)).Length():0)<<std::endl;
                    check(indexOK(gun) && VulpinePost(gun,red) && approachSite(&e,gun)>=0 &&
                        (wp(gun)-wp(cap)).Length()<900,"reachable sentry by the current cap");
                    e.jobType[0]=JOB_BUILD_SENTRY;auto& build=e.job[0];build.waypoint=gun;
                    check(assess_JobBuildSentry(&e,build)>0,"engineer can select new job");
                    e.current_wp=from;ev.origin=wp(from);
                    check(!regroup(&e,lives[1]),"no interruption during build travel");
                    e.jobType[0]=JOB_GET_AMMO;
                    check(!regroup(&e,lives[1]),"new metal run is not pulled back toward the cap");
                    e.jobType[0]=JOB_BUILD_SENTRY;
                    e.current_wp=gun;
                    Vector dir=wp(WaypointFindNearestAiming(wp(gun)))-wp(gun);
                    dir.z=0;dir=dir.Normalize();forwardDir=dir;
                    for(int frame=0;frame<22 && command!="build";frame++){
                        Vector floor,normal,spot=station(gun,windows[1].attempt,dir);
                        ev.origin=terrain(&e,spot,floor,normal)?floor:spot;
                        e.f_think_time+=.12f;buildWindow(&e,build);
                    }
                    check(command=="build" && cmdArg=="2","issue sentry command on the cap floor");
                    edict_t finished{};finished.v.origin=windows[1].expected-Vector(0,0,31);
                    finished.v.team=red+1;finished.v.health=100;finished.v.owner=e.pEdict;
                    gunEnt=&finished;e.f_think_time+=5.f;command.clear();
                    check(buildWindow(&e,build)==JOB_TERMINATED && liveGun(&e) && e.sentryWaypoint==gun,
                          "bind a simulated construction reply to the new gun");
                    command.clear();refreshOrders(&e);
                    check(command.empty() && !regroup(&e,lives[1]),"current gun survives repeated observations");
                    gunEnt=nullptr;e.sentry_edict=nullptr;e.has_sentry=false;
                    e.is_used=false;
                }
                if(custom){
                    int count=0;
                    for(int j=0;j<num_waypoints;++j){
                        int post=VulpinePhasePost(j,red);if(post<0)continue;
                        const bool activePost=waypoints[j].script_flags & (1<<i);
                        for(int side:{team,red}){
                            bool allowed=!(waypoints[j].flags&W_FL_TEAM_SPECIFIC) || (waypoints[j].flags&W_FL_TEAM)==side;
                            check(WaypointAvailable(j,side)==(allowed && activePost),
                                  "both teams respect role phase and access restrictions");
                        }
                        count+=post;
                    }
                    check(count>0,"active tactic available");
                }
                if(i){
                    const int from=custom?old:generated.nodes[old].links.front();
                    reset(1,TFC_CLASS_SOLDIER,from);
                    auto& guard=bots[1];guard.current_team=red;guard.pEdict->v.team=1+red;
                    guard.pEdict->v.flags=FL_ONGROUND;guard.f_max_speed=240;
                    guard.bot_skill=4;guard.f_pause_time=15;guard.routeFailureTally=3;guard.goto_wp=old;
                    syncLevel(&guard);
                    check(universal(&guard) && !guard.f_pause_time && guard.goto_wp!=old &&
                          route(from,guard.goto_wp,red) && (wp(guard.goto_wp)-wp(cap)).Length()<561,
                          "defender leaves old cap for new defensive post");
                    guard.is_used=false;
                    for(int cls:{TFC_CLASS_MEDIC,TFC_CLASS_HWGUY,TFC_CLASS_SPY,TFC_CLASS_ENGINEER}){
                        reset(1,cls,from);
                        auto& helper=bots[1];helper.current_team=team;
                        helper.pEdict->v.team=1+team;helper.pEdict->v.flags=FL_ONGROUND;
                        helper.f_max_speed=280;helper.bot_skill=4;
                        helper.jobType[0]=JOB_PATROL_HOME;helper.job[0].waypoint=old;
                        syncLevel(&helper);refreshOrders(&helper);
                        Life life{};life.cls=cls;
                        check(helper.jobType[0]==JOB_NONE && regroup(&helper,life) &&
                              helper.goto_wp!=old && route(from,helper.goto_wp,team),
                              "support receives a reachable rally on the new scoring route");
                        helper.is_used=false;
                    }
                }
                syncLevel(&b);
                if(!pass){
                    check(vulpine::profiles::waiting.dropped(),"flag becomes available");
                    if(i){
                        b.current_wp=old;v.origin=wp(old);
                        check(universal(&b) && b.goto_wp==home,"collect next flag from the last objective");
                    }
                }
                v.origin=wp(home);b.current_wp=home;
                item.v.owner=b.pEdict;b.f_think_time+=.1f;UpdateFlagCarrierList();
                b.bot_has_flag=PlayerHasFlag(b.pEdict);
                b.routeFailureTally=3;b.f_pause_time=b.f_think_time+5;
                check(b.bot_has_flag && !vulpine::profiles::waiting.valid(),"pickup");
                for(int turn=0;turn<2;++turn){
                    if(turn){
                        auto delta=wp(b.current_wp)-wp(home);delta.z=0;
                        v.origin=wp(home)-delta.Normalize()*54;
                        b.f_think_time+=.1f;UpdateFlagCarrierList();
                    }
                    b.f_move_speed=b.f_side_speed=0;b.goto_wp=old;b.branch_waypoint=old;
                    v.v_angle.y=turn?138:-97;v.absmin=v.origin-Vector(16,16,36);
                    v.absmax=v.origin+Vector(16,16,36);
                    check(universal(&b) && b.goto_wp==cap && !b.f_pause_time && !b.routeFailureTally,
                          "retain next cap order on pickup and knockback");
                    int next=b.current_wp;
                    check(indexOK(next) && next!=home && route(next,cap,team) &&
                          WaypointDistanceFromTo(next,cap,team)<WaypointDistanceFromTo(home,cap,team),
                          "advance to a waypoint along the scoring route");
                    float yaw=v.v_angle.y*.01745329252f;
                    Vector command(b.f_move_speed*std::cos(yaw)+b.f_side_speed*std::sin(yaw),
                                   b.f_move_speed*std::sin(yaw)-b.f_side_speed*std::cos(yaw),0);
                    check(DotProduct(command,(wp(next)-v.origin).Normalize())>5,
                          "movement has a positive component along the new route");
                }
                old=cap;b.bot_has_flag=false;b.current_wp=cap;v.origin=wp(cap);
                item.v.owner=nullptr;item.v.effects=EF_NODRAW;UpdateFlagCarrierList();
            }
            VulpineScored(sequence.back().signal.c_str());VulpineFollowFlag(0,-1);
            check(currentPhase==0,"restart from first flag");
            shootFlag=nullptr;vulpine::profiles::waiting={};vulpine::profiles::carried[0]=vulpine::profiles::carried[1]={};
        }
        releasePaths();num_waypoints=0;VulpineClear();
    }
    secondEnemy=nullptr;world.maxClients=0;pickupInfo::used=0;driveRoute=false;botdontshoot=wasQuiet;
    std::cout<<"Split capture volumes, remote stands, stale scripts, movement, and retreat passed.\n";
}
