// SPDX-License-Identifier: GPL-2.0-or-later
// Supplied Dustbowl BSP and stock graph. Exercise the other booth as a
// second Engineer while the first has a live assignment in the right one.
if(tm && stage==2){
    reset(1,TFC_CLASS_ENGINEER,start);
    auto& mate=bots[1];auto& v2=mate.pEdict->v;
    v2.team=2;v2.flags=FL_ONGROUND;mate.m_rgAmmo[3]=130;
    mate.f_max_speed=400;mate.currentJob=0;mate.branch_waypoint=-1;
    reviews[1]={};recentBuilds[1]={};windows[1]={};builds[1]={};
    check(spot==197 && authored(&mate,W_FL_TFC_SENTRY)==199,
        "a reserved right booth sends Engineer two to the left");
    b.jobType[0]=JOB_NONE;
    check(authored(&mate,W_FL_TFC_SENTRY)==spot,"aborted reservation is not a lost gun");
    edict_t occupied{};occupied.v.team=2;occupied.v.health=130;
    occupied.v.origin=stagePost(&b,spot)->base-Vector(0,0,31);
    auto savedPlayer=other;world.maxClients=1;
    other=edict_t{};other.v.team=2;other.v.origin=wp(197);other.v.health=100;
    check(stagedGateSite(&mate)==199,"stationary teammate using sill blocks the first booth");
    other.v.velocity=Vector(110,0,0);
    check(stagedGateSite(&mate)==197,"passing teammate need not displace the post");
    world.maxClients=0;other=savedPlayer;
    sgBase=&occupied;
    check(stagedGateSite(&mate)==199,"construction in the right booth blocks that site");
    sgBase=nullptr;gunEnt=&occupied;
    check(stagedGateSite(&mate)==199,"recognize a human-built gun without a bot reservation");
    auto& plan=mate.job[0];mate.jobType[0]=JOB_BUILD_SENTRY;plan.waypoint=spot;
    check(buildWindow(&mate,plan)==JOB_UNDERWAY && plan.waypoint==199 && plan.phase==0,
        "occupancy during approach switches routes before building");
    check(route(start,199,1) && route(197,199,1) && !firingWalk(&mate,wp(197),wp(199)),
        "route around the partition is available, straight cut through wall rejected");
    mate.current_wp=199;v2.origin=wp(199);forwardDir=Vector(1,0,0);command.clear();
    for(int k=0;k<100 && !plan.phase;k++){
        mate.f_think_time+=.04f;v2.button=0;
        check(buildWindow(&mate,plan)==JOB_UNDERWAY,"left booth build stays active");
        if(plan.phase)break;
        Vector next=v2.origin+Vector(mate.f_move_speed,-mate.f_side_speed,0)*.04f;
        check(hullFree(mate.pEdict,v2.origin+Vector(0,0,2),next+Vector(0,0,2)),"left booth walk");
        v2.origin=next;forwardDir=(look-v2.origin-v2.view_ofs).Normalize();
    }
    auto& left=opening.slots[1];
    Vector pos=windows[1].expected;
    check(command=="build" && cmdArg=="2" && (left.base-pos).Length()<11 &&
          DotProduct(left.line(),forwardDir)>.996f && clear(pos+Vector(0,0,7),left.target),
          "left window has a direct shot toward the gate");
    edict_t second{};second.v.owner=mate.pEdict;second.v.team=2;
    second.v.health=120;second.v.origin=pos-Vector(0,0,31);
    gunEnt=&second;mate.f_think_time+=5;command.clear();
    check(buildWindow(&mate,plan)==JOB_TERMINATED && command.empty() && !mate.SGRotated &&
          left.spent && !opening.slots[0].spent,"left rotation consumes just that booth");
    mate.f_think_time=81;rotateGateGun(&mate);
    check(mate.SGRotated && command=="rotatesentry180","second booth shares gate deadline");
    gunEnt=nullptr;mate.is_used=false;mate.sentry_edict=nullptr;
    b.jobType[0]=JOB_BUILD_SENTRY;command.clear();
}
