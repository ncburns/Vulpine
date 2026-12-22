// SPDX-License-Identifier: GPL-2.0-or-later
// Parse real author tags. Controlled script states, no map files required.
static void mask(int state){
    for(int i=0;i<8;i++)blue_av[i]=red_av[i]=bool(state&(1<<i));
}
#include "fort_guard.inc"
static void stockChecks(const char* file){
    using namespace vulpine::ai;
    in.close();in.clear();in.open(file,std::ios::binary);
    int files=get<int>(),v4=0,ran=0,recognized=0,stock=0;
    for(auto& b:bots)b.is_used=false;
    max_teams=2;world.mapname=0;
    for(int n=0;n<files;n++){
        auto name=get<std::array<char,32>>();world.pStringBase=name.data();
        std::string map=name.data();
        int version=get<int>();v4+=version==4;num_waypoints=get<int>();
        bool routed=get<int>();
        check(num_waypoints>=0 && num_waypoints<=1024,"original waypoint count valid");
        for(int i=0;i<num_waypoints;i++)waypoints[i]=get<WAYPOINT>();
        RoleStatus[0]=RoleStatus[1]=50;mask(255);
        vulpine::profiles::Profile p;vulpine::profiles::inspect(p);
        if(p.kind==vulpine::profiles::Stock)stock++;
        else if(p.kind!=vulpine::profiles::General)recognized++;
        for(int t=0;t<=1;t++){
            int i=p.destination(t);
            check(i==-1 || (vulpine::profiles::usable(i,t) && (waypoints[i].flags&W_FL_TFC_FLAG_GOAL)),
                  "inferred destination tagged and available");
        }
        if(!routed)continue;
        loadEdges();WaypointRouteInit();++ran;
        int jump=0;
        for(int i=0;i<num_waypoints && jump<MAXRJWAYPOINTS;i++){
            int flags=waypoints[i].flags;
            if((flags&W_FL_DELETED) || !(flags&W_FL_TFC_JUMP))continue;
            int team=(flags&W_FL_TEAM_SPECIFIC)?(flags&W_FL_TEAM):-1;
            check(RJPoints[jump][RJ_WP_INDEX]==i && RJPoints[jump][RJ_WP_TEAM]==team,
                  "rocket and conc jumps preserve authored team");
            ++jump;
        }
        check(jump==MAXRJWAYPOINTS || RJPoints[jump][RJ_WP_INDEX]==-1,"jump list stops at last entry");
        int phases=map=="dustbowl"?3:map=="avanti"?4:1;
        if(map=="dustbowl"){RoleStatus[0]=90;RoleStatus[1]=15;}
        for(int j=0;j<phases;j++){
            mask(phases>1?(1<<j):255);
            unsigned old=vulpine::profiles::map.serial;
            bool ok=vulpine::profiles::available();
            auto& q=vulpine::profiles::map;
            std::cout<<map<<" phase "<<j+1<<" mode "<<int(q.kind)<<" home "<<q.home[0]<<","<<q.home[1]<<" goal "<<q.goal[0]<<","<<q.goal[1]<<std::endl;
            check(ok && !usesDamLayout() && q.serial!=old,"graph and phase invalidate old profile");
            if(map=="dustbowl"){
                check(q.kind==vulpine::profiles::Assault && q.destination(0)==std::array<int,3>{77,192,238}[j] &&
                    q.defend(1)==q.destination(0) && q.destination(1)==-1,"Dustbowl active cap by script");
            }else if(map=="avanti"){
                check(q.kind==vulpine::profiles::Shared && q.destination(0)==std::array<int,4>{48,68,94,112}[j],"Avanti shared objective");
                // Simulate the same script with attacker-only markers.
                if(j==1){
                    const auto flag=waypoints[q.home[0]],goal=waypoints[q.goal[0]];
                    waypoints[q.home[0]].flags|=W_FL_TEAM_SPECIFIC;
                    waypoints[q.goal[0]].flags|=W_FL_TEAM_SPECIFIC;
                    const auto old=waypoints[48].origin;
                    waypoints[48].origin=flag.origin;
                    vulpine::profiles::Profile single;vulpine::profiles::inspect(single);
                    check(single.kind==vulpine::profiles::Assault && single.attacker==0 && single.linked,
                          "an attacker-only scripted chain links adjacent stands");
                    waypoints[48].origin=old;
                    waypoints[q.home[0]]=flag;waypoints[q.goal[0]]=goal;
                }
                for(int t:{0,1}){
                    // The stock script uses switches 5 and 7 for the
                    // attacking side, and 8 for the open church shortcut.
                    mask(1<<j);
                    auto* av=t?red_av:blue_av;
                    av[4]=av[6]=true;av[7]=j==3;
                    check(vulpine::profiles::available() && q.kind==vulpine::profiles::Shared && q.attacker==t &&
                          q.home[t]==std::array<int,4>{8,49,69,95}[j] &&
                          q.destination(t)==std::array<int,4>{48,68,94,112}[j],
                          "scripted pickup and cap through the alternate entry");
                    edict_t next{};next.v.solid=SOLID_TRIGGER;next.v.origin=wp(q.home[t]);
                    vulpine::profiles::HandoffScan pass;pass.observe(&next,-1);pass.finish();
                    check(vulpine::profiles::waiting.dropped(),"scripted handoff available");
                    reset(0,TFC_CLASS_MEDIC,q.home[t]);auto& runner=bots[0];
                    runner.current_team=t;runner.bot_has_flag=true;runner.f_max_speed=320;
                    runner.goto_wp=q.home[t];runner.branch_waypoint=q.home[t];
                    syncLevel(&runner);
                    check(universal(&runner) && runner.goto_wp==q.goal[t],"advance from the previous flag stand");
                    vulpine::profiles::waiting={};runner.bot_has_flag=false;
                }
                mask(1<<j);check(vulpine::profiles::available(),"restore original Avanti script state");
                vulpine::profiles::remember(&flag,1);check(q.defend(0)==q.goal[1],"shared defender follows carrier");
                vulpine::profiles::remember(&flag,0);check(q.defend(1)==q.goal[0],"shared attacker change");
            }else{
                check(q.kind==vulpine::profiles::Capture && q.destination(0)!=q.destination(1) && q.defend(1)==q.home[0],"two-sided CTF");
                if(map=="2fort")check(q.goal[0]==51 && q.goal[1]==204,"2fort goals");
                if(map=="2fort")fortDefenseChecks();
                if(map=="well")check(q.goal[0]==40 && q.goal[1]==420,"Well goals");
            }
            for(int tm=0;tm<2;tm++){
                int goal=q.destination(tm);
                if(goal<0)continue;
                int from=-1;
                for(int k=0;k<num_waypoints;k++){
                    if(k==goal || !vulpine::profiles::usable(k,tm) || !route(k,goal,tm))continue;
                    if(WaypointDistanceFromTo(k,goal,tm)>260){from=k;break;}
                }
                check(from>=0,"reachable authored route into active goal");
                reset(0,TFC_CLASS_MEDIC,from);auto& b=bots[0];b.current_team=tm;
                b.bot_has_flag=true;b.f_max_speed=300;b.branch_waypoint=-1;syncLevel(&b);
                check(universal(&b) && b.goto_wp==goal,"carrier follows original graph");
            }
        }
        if(map=="avanti"){
            // Use a real four-stage authored graph with synthetic score
            // outputs. Deliberately leave the script on phase one.
            const int pickups[]={8,49,69,95},goals[]={48,68,94,112};
            auto pos=[](int i){auto p=wp(i);return vulpine::Vec{p.x,p.y,p.z};};
            mask(1);
            for(int i=0;i<4;++i)
                sequence.push_back({81-11*i,0,pos(pickups[i]),pos(goals[i]),"new"+std::to_string(i)});
            ++vulpineGraphRevision;
            for(int i=0;i<4;++i){
                if(i)VulpineScored(sequence[i-1].signal.c_str());
                check(vulpine::profiles::available() && !VulpineAutomatic() && vulpine::profiles::map.destination(0)==goals[i] &&
                      vulpine::profiles::map.defend(1)==goals[i],"live cap wins over a stale waypoint script");
                reset(0,TFC_CLASS_MEDIC,pickups[i]);auto& runner=bots[0];
                runner.current_team=0;runner.bot_has_flag=true;runner.f_max_speed=320;
                runner.goto_wp=pickups[i];runner.branch_waypoint=pickups[i];syncLevel(&runner);
                check(universal(&runner) && runner.goto_wp==goals[i],"authored live carrier advances");
                if(i){
                    // Pick an actual Red-legal node near the old point.
                    int from=-1;float closest=512;
                    for(int k=0;k<num_waypoints;++k){
                        if(!vulpine::profiles::usable(k,1) || !normal(k))continue;
                        float d=(wp(k)-wp(pickups[i])).Length();
                        if(d<closest){closest=d;from=k;}
                    }
                    check(from>=0,"authored defender can stand near the old point");
                    reset(1,TFC_CLASS_SOLDIER,from);auto& red=bots[1];
                    red.goto_wp=from;red.branch_waypoint=from;syncLevel(&red);
                    check(universal(&red) && red.branch_waypoint<0 && route(from,red.goto_wp,1) &&
                          (wp(red.goto_wp)-wp(goals[i])).Length()<=560,"authored defenders retreat");
                    red.is_used=false;
                }
            }
            VulpineClear();++vulpineGraphRevision;
            check(!WaypointAvailable(112,0),"script restriction restored");
            std::cout<<"Authored graph with four live objectives and delayed script passed.\n";
        }
        max_teams=3;check(!vulpine::profiles::available(),"leave extra teams to stock");max_teams=2;
        team_allies[1]=1;check(!vulpine::profiles::available(),"team alliance fallback");team_allies[1]=0;
        releasePaths();check(!vulpine::profiles::available(),"unloaded route matrix disabled");
    }
    std::cout<<"Waypoint snapshots "<<files<<" (v4 "<<v4<<", v5 "<<files-v4<<"). All script bits on: unique objectives "<<recognized<<", general "<<files-stock-recognized<<", stock "<<stock<<". Graphs routed "<<ran<<std::endl;
    check(ran==6 && v4>0 && files>v4,"upstream fixture set");
    in.close();
}
#include "field.inc"
