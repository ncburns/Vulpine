// A directed fork is also a choice for non-carriers. Verify that
// Engineer construction travel can use the same authored branches.
{
    int forks=0;offsetSeed=0;
    for(int team=0;team<2;team++){
        int z=team?home:cap;
        for(int i=0;i<num_waypoints;i++){
            if(!normal(i) || !vulpine::profiles::usable(i,team))continue;
            reset(0,TFC_CLASS_ENGINEER,i);b.current_team=team;
            b.pEdict->v.team=team+1;b.branch_waypoint=-1;b.goto_wp=z;
            b.jobType[0]=JOB_BUILD_SENTRY;b.job[0].phase=0;
            branches[0]={};
            if(!freeBranch(&b))continue;
            int via=b.branch_waypoint;
            check(vulpine::profiles::usable(via,team) && route(i,via,team) && route(via,z,team) &&
                WaypointRouteFromTo(i,via,team)!=WaypointRouteFromTo(i,z,team),
                "Engineer takes a live alternative");
            for(int cls:{TFC_CLASS_SCOUT,TFC_CLASS_SPY,TFC_CLASS_DEMOMAN,TFC_CLASS_SNIPER}){
                branches[0]={};b.pEdict->v.playerclass=cls;b.branch_waypoint=-1;b.jobType[0]=JOB_ROAM;
                check(freeBranch(&b) && b.branch_waypoint==via,"same authored fork open to other classes");
            }
            ++forks;break;
        }
    }
    std::cout<<"Dustbowl "<<stage+1<<" teams with side trip available "<<forks<<std::endl;
    check(forks>0,"stock side trip");
    scopes[0]={};branches[0]={};
    for(int k=0;k<2;k++){
        int initial=k?cap:home,gun=-1;
        reset(0,TFC_CLASS_ENGINEER,initial);b.current_team=k;
        reviews[0]={};recentBuilds[0]={};
        for(int i=0;i<num_waypoints;i++)if((waypoints[i].flags&W_FL_TFC_SENTRY) && vulpine::profiles::usable(i,k)
            && approachSite(&b,i)>=0 && scoreSite(&b,i,false)>-180){gun=i;break;}
        if(gun<0)continue;
        if(k==1){
            int a=authored(&b,W_FL_TFC_SENTRY);
            check(a>=0,"choose Dustbowl sentry");
            rememberBuild(&b,a);int other=authored(&b,W_FL_TFC_SENTRY);
            check(other>=0 && completedSites(&b) && completedSites(&b)->latest==a,"preserve legal fallback");
            std::cout<<"Dustbowl Red rebuild "<<a<<" to "<<other<<std::endl;
        }
    }
    reviews[0]={};recentBuilds[0]={};
    bool scanned=false;
    for(int i=0;i<num_waypoints && !scanned;i++){
        if(!normal(i) || !vulpine::profiles::usable(i,0))continue;
        reset(0,TFC_CLASS_SNIPER,i);b.current_team=0;b.pEdict->v.team=1;
        b.f_think_time=11.73f;
        Vector aim;
        scanned=gunLane(&b,aim);
        if(scanned)check(clear(b.pEdict->v.origin+b.pEdict->v.view_ofs,aim) &&
                 (aim-wp(i)).Length2D()>300,"scan a visible distant gun position");
    }
    check(scanned,"active search through original Red SG markers");
}
