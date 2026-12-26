// SPDX-License-Identifier: GPL-2.0-or-later
{
    auto recompute=[](){
        // WaypointRouteInit reuses any existing matrix.
        std::free(shortest_path[0]);shortest_path[0]=nullptr;
        std::free(from_to[0]);from_to[0]=nullptr;
        WaypointRouteInit();
    };
    // Direct traffic at 22 through the side exit. With a reversible
    // spur the shortest path to the goal can double back through 6.
    paths[22]->index[0]=23;paths[22]->index[1]=-1;
    recompute();check(vulpine::profiles::available(),"directed practice fork");
    int cap=vulpine::profiles::map.destination(0);
    // A death is evidence about a path, never a shot or a contact.
    setup(TFC_CLASS_SOLDIER,6,0);b.f_think_time=b.last_spawn_time+10;
    edict_t enemy{};enemy.v.flags=FL_CLIENT;enemy.v.team=2;
    v.origin=wp(6)+Vector(60,0,0);
    b.bot_has_flag=false;
    rememberLane(&b,b.pEdict,"rocket");
    enemy.v.team=1;rememberLane(&b,&enemy,"rocket");
    check(ApproachHistory(&b,cap).n==0,"team kills and suicides are not enemy lane pressure");
    enemy.v.team=2;rememberLane(&b,&enemy,"sentrygun");rememberLane(&b,&enemy,"sentrygun");
    ApproachHistory first(&b,cap);
    check(first.n==1 && first.weight[0]>900,"one personal sentry loss, duplicate message suppressed");
    b.current_team=1;check(!ApproachHistory(&b,cap).n,"opponents have separate memory");b.current_team=0;
    const int oldKey=laneLosses[0][0].objective;
    laneLosses[0][0].objective=oldKey+1;
    check(!ApproachHistory(&b,cap).n,"a new objective releases old losses");
    laneLosses[0][0].objective=oldKey;
    b.f_think_time+=10;b.last_spawn_time+=9;
    check(ApproachHistory(&b,cap).n==1 && ApproachHistory(&b,cap).weight[0]<first.weight[0],"memory survives a respawn and fades");
    v.origin=wp(1);b.current_wp=1;
    check(WaypointRouteFromTo(22,cap,0)==23,"test exit leads through the alternate route");
    check(first.cost(1,cap,cap,0)>first.cost(1,22,cap,0),"the clear side lane now has a lower risk score");
    check(LaneRisk(&b,cap).n==1,"the carrier also avoids recent team casualties");
    b.f_think_time+=80;check(!ApproachHistory(&b,cap).n,"a quiet lane becomes usable again");
    for(auto& e:laneLosses[0])e={};
    paths[22]->index[0]=6;paths[22]->index[1]=23;
    recompute();check(vulpine::profiles::available(),"restore reversible practice lane");
    losses[0][0]={};samples[0]={};previousRun[0]={};
    for(int k=0;k<2;k++){
        setup(TFC_CLASS_MEDIC,6,0);b.bot_has_flag=true;
        v.origin=wp(6)+Vector(60,0,0);b.f_think_time+=k;
        traceCarry(&b);v.health=0;v.deadflag=DEAD_DEAD;
        b.f_think_time+=.04f;traceCarry(&b);traceCarry(&b);
    }
    setup(TFC_CLASS_SCOUT,1,0);b.f_think_time+=3;b.bot_has_flag=true;
    check(LaneRisk(&b,cap).n==2 && !LaneRisk(&b,cap+1).n,"two independent losses belong to the current cap");
    bool found=false;
    RunLog history;
    int exit=-1;
    int via=graphLane(&b,cap,history,found,exit);
    check(found && (via==22 || via==23),"use the longer side corridor after two failed runs");
    Move retry{};retry.team=0;retry.goal=cap;retry.routePicked=true;
    reconsiderLane(&b,retry,cap);
    check(indexOK(retry.laneVia) && b.branch_waypoint==retry.laneVia,"switch before reaching the dangerous fork");
    for(int node:{6,22,23,7}){
        b.current_wp=node;v.origin=wp(node);chooseBranch(&b,retry,cap);
        check(b.branch_waypoint==(node==6?22:node==22?23:-1),"follow the entire side passage without returning to the fork");
    }
    b.f_think_time+=106;
    check(!LaneRisk(&b,cap).n,"loss locations expire");
    for(auto& l:losses[0])l={};
    samples[0]={};previousRun[0]={};walks[0]={};turns[0]={};
}
