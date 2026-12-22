// FG5.3. Original Dustbowl scripts, real next hops, no invented edges.
{
    previousRun[0]={};
    int count=0,changes=0;
    CarryPath prev;
    for(int i=0;i<12;++i){
        reset(0,TFC_CLASS_SCOUT,home);b.current_team=0;b.bot_has_flag=true;
        b.f_think_time+=i*20;b.branch_waypoint=-1;
        Move m{};m.team=0;m.goal=cap;
        chooseBranch(&b,m,cap);
        int via=m.laneVia<0?cap:m.laneVia;
        CarryPath path;
        check(path.make(home,via,cap,0),"Dustbowl route active and loop free");
        if(via!=cap)++count;
        if(i && prev.fork(path)>=0)++changes;
        prev=path;
        for(int k=0;k+1<path.n;k++){
            b.current_wp=path.id[k];b.pEdict->v.origin=wp(path.id[k]);
            b.branch_waypoint=-1;b.f_think_time+=.1f;
            chooseBranch(&b,m,cap);
            int dest=indexOK(b.branch_waypoint)?b.branch_waypoint:cap;
            if(WaypointRouteFromTo(b.current_wp,dest,0)!=path.id[k+1])std::cerr<<"bad split "<<stage<<" pass "<<i<<" via "<<via<<" now "<<dest<<" at "<<b.current_wp<<" ahead "<<path.id[k+1]<<" dist "<<(wp(b.current_wp)-wp(via)).Length()<<" direct "<<WaypointDistanceFromTo(b.current_wp,cap,0)<<" left "<<WaypointDistanceFromTo(via,cap,0)<<"\n";
            check(WaypointRouteFromTo(b.current_wp,dest,0)==path.id[k+1],"stock flag run preserves real branch");
        }
    }
    std::cout<<"Dustbowl "<<stage+1<<", 12 runs, alternatives "<<count<<", changes "<<changes<<std::endl;
    check(count>=1 && changes>0,"Dustbowl can vary its route");
}
