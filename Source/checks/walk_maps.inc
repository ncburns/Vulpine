// SPDX-License-Identifier: GPL-2.0-or-later
// Use the caller's hulls and actual team routes. No recorded player input.
static void mapLanes(int team,int start,int goal){
    using namespace vulpine::ai;
    int accepted=0,kept=0,skipped=0;
    for(int i=0;i<num_waypoints;++i){
        if(i==goal || !normal(i) || !transit(i,team) || !route(start,i,team) || !route(i,goal,team))continue;
        int after=WaypointRouteFromTo(i,goal,team);
        if(!transit(after,team) || after==i)continue;
        reset(0,TFC_CLASS_SOLDIER,i);
        auto& bot=bots[0];auto& v=bot.pEdict->v;
        bot.current_team=team;v.team=team+1;v.flags=FL_ONGROUND;
        bot.lastgoto_wp=bot.goto_wp=goal;bot.branch_waypoint=-1;
        bot.f_think_time=40.f;v.velocity=(wp(after)-wp(i)).Normalize()*240;
        walks[0]={};turns[0]={};
        flowRoute(&bot);
        const int target=bot.current_wp;
        if(target==i){++kept;continue;}
        ++accepted;
        int node=i;
        for(int k=0;k<8 && node!=target;k++){
            int next=WaypointRouteFromTo(node,goal,team);
            check(transit(next,team) && !(VulpineAutomatic() && VulpineCross(node,next)),
                  "no shortcuts through a mandatory crossing");
            if(k)++skipped;
            node=next;
        }
        check(target==node && WaypointDistanceFromTo(target,goal,team)<=WaypointDistanceFromTo(i,goal,team),
              "progress on current directed route");
        const Vector end=walkingAim(&bot);
        const Vector up(0,0,3);
        for(int h:hulls)check(sweep(h,v.origin+up,end+up),"clear player collision hull");
        check(!VulpineHazard(end-Vector(0,0,36)) && floorAt(&bot,end),"supported dry endpoint");
    }
    walks[0]={};turns[0]={};
    std::cout<<"BSP corridors "<<(VulpineAutomatic()?"generated":"authored")<<" team "<<team
             <<" clear "<<accepted<<" retained "<<kept<<" intermediate "<<skipped<<".\n";
    check(accepted>0,"at least one walkable segment");
}
