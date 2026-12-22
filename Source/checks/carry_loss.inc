// SPDX-License-Identifier: GPL-2.0-or-later
{
    int cap=vulpine::profiles::map.destination(0);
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
