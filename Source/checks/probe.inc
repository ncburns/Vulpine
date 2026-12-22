// SPDX-License-Identifier: GPL-2.0-or-later
static void pathProbe(int team,int goal){
    using namespace vulpine::ai;
    int baseline=0,ba=0,adv=0,bad=0,critical=0,tight=0,unsafe=0,show=0;
    const auto prior=bots[0];auto view=people[0];auto sw=walks[0];auto turn=turns[0];
    for(int i=0;i<num_waypoints;i++){
        if(!normal(i) || !transit(i,team) || !route(i,goal,team) || i==goal)continue;
        int after=WaypointRouteFromTo(i,goal,team); if(!transit(after,team) || after==i)continue;
        reset(0,team?TFC_CLASS_ENGINEER:TFC_CLASS_SPY,i);
        auto& b=bots[0];auto& v=b.pEdict->v; b.current_team=team;v.team=team+1;v.flags=FL_ONGROUND;
        b.lastgoto_wp=b.goto_wp=goal;b.branch_waypoint=-1;b.f_think_time=40;v.velocity=(wp(after)-wp(i)).Normalize()*246;
        if(team){b.jobType[0]=JOB_BUILD_SENTRY;b.currentJob=0;b.job[0].waypoint=goal;}
        walks[0]={};turns[0]={};
        auto risk=[&](Vector dest){
           auto d=dest-v.origin;
           if(d.Length2D()<10 || d.Length2D()>490 || std::fabs(d.z)>6)return false;
           auto side=Vector(-d.y,d.x,0).Normalize()*14;
           for(float k=0;k<d.Length2D();k+=10){
              auto p=v.origin+d*(k/d.Length2D());
              for(float sign:{-1.f,1.f}){
                 auto test=p+side*sign;TraceResult tr{};
                 UTIL_TraceLine(test-Vector(0,0,16),test-Vector(0,0,54),ignore_monsters,b.pEdict,&tr);
                 if(tr.flFraction>=1)return true;
              }
           }
           return false;
        };
        bool base=risk(wp(after));baseline++;ba+=base;
        flowRoute(&b);
        int node=b.current_wp;
        if(node==i||node==after)continue;
        adv++;bool hazard=risk(walkingAim(&b));bad+=hazard;critical+=hazard&&!base;
        if(team && (wp(node)-wp(goal)).Length2D()<200)tight++;
        auto next=WaypointRouteFromTo(node,goal,team);
        if(node!=goal && transit(next,team) && (wp(next)-wp(node)).Length2D()>10){
           auto early=walkingAim(&b)+(v.origin-walkingAim(&b)).Normalize()*47.f;
           if(dryCorridor(&b,wp(node),wp(next)) && !dryCorridor(&b,early,wp(next)))unsafe++;
        }
        if(hazard && !base && show++<2)std::cerr<<"Edge "<<i<<" via "<<after<<" to "<<node<<" "<<wp(i).x<<","<<wp(i).y<<" -> "<<wp(node).x<<","<<wp(node).y<<"\n";
    }
    std::cout<<"Probe "<<team<<" target "<<goal<<" total "<<baseline<<" edges "<<ba<<" skipped "<<adv<<" edges "<<bad<<" newrisk "<<critical<<" close "<<tight<<" corner "<<unsafe<<"\n";
    check(!critical && !unsafe && !tight,"no added edge hazards, cut corners, or shortcuts into a build");
    bots[0]=prior;people[0]=view;walks[0]=sw;turns[0]=turn;
}
