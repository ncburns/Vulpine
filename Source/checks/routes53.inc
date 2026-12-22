// SPDX-License-Identifier: GPL-2.0-or-later
// FG5.3. Replay consecutive flag pickups and step through the real next
// hops. Check the gate actually used, not just the requested split.
{
    const int fork=std::array<int,3>{46,165,462}[stage];
    int previous=-1,changes=0;int used[3]{};
    lastLane[stage]={};
    for(int pass=0;pass<12;pass++){
        setup(pass%2?TFC_CLASS_MEDIC:TFC_CLASS_SOLDIER,stage,0);
        b.bot_has_flag=true;m.chosen=true;
        b.f_think_time+=pass*23;
        b.goto_wp=-1;b.lastgoto_wp=-1;b.branch_waypoint=-1;
        int gate=-1,initial=-1;
        for(int j=0;j<96 && b.current_wp!=stage+3;j++){
            int cur=b.current_wp;v.origin=wp(cur);
            if(j==1)b.branch_waypoint=-1;
            runFlag(&b,m);
            int via=b.branch_waypoint;
            if(j==0)initial=via;
            int to=indexOK(via)?via:stage+3;
            int next=WaypointRouteFromTo(cur,to,0);
            check(indexOK(next) && next!=cur && WaypointAvailable(next,0),"traverse open carrier route");
            if(cur==fork)gate=next;
            b.current_wp=next;b.f_think_time+=.12f;
        }
        check(b.current_wp==stage+3 && gate>=0 && initial>=0,"actual Blue route reaches goal");
        if(gate!=previous && previous>=0)++changes;
        previous=gate;
        if(stage==1)++used[initial==300?0:initial==259?1:2];
    }
    check(changes==11,"alternate actual opening corridors while both clear");
    if(stage==1)check(used[0]==6 && used[1]==3 && used[2]==3,"balance gates and split at Turbines");
    std::cout<<"B3 stage "<<stage+1<<", 12 runs to cap, first fork changes "<<changes<<std::endl;
    lastLane[stage]={};
}
