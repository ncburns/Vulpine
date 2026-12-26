// SPDX-License-Identifier: GPL-2.0-or-later
// Both teams on an unmodified waypoint job. The area past x=207 can
// supply low cover. Switching to the flat test scene removes the wall.
for(int team=0;team<2;team++){
    setup(TFC_CLASS_DEMOMAN,0,team);
    auto& q=packs[0];
    b.currentJob=0;b.jobType[0]=JOB_DETPACK_WAYPOINT;
    b.job[0].waypoint=0;b.job[0].phase=1;packEnt=nullptr;
    spawnAreaWP[team]=11;
    JobDetpackWaypoint(&b);
    check(command=="+det5" && breachRequests[0].mine(&b) && b.job[0].phase==2,
          "waypoint breaches use five seconds on either team");
    b.f_think_time+=2.6f;
    edict_t e{};e.v.owner=&people[1];e.v.origin=wp(0)-Vector(0,0,33);
    packEnt=&e;
    check(!escapeDue(&b) && !q.guard.player,"do not adopt another player's pack");
    e.v.owner=b.pEdict;b.f_think_time+=.5f;
    auto src=e.v.origin+Vector(0,0,8);
    check(refuge(0,src,team)==-1,"open routes are not cover at any distance");
    shut=true;
    check(packScreen(src,wp(8),&e)==Screen::Open,"zero length collision cannot establish cover");
    shut=false;
    v.origin=wp(8);b.current_wp=8;
    check(escapeDue(&b) && q.guard.player && q.cover<0 && (b.f_move_speed || b.f_side_speed) &&
          q.fuse==5 && std::fabs(q.until-q.placed-8.f)<.01f,
          "keep moving when still exposed over 900 units out");
    v.origin=wp(0);b.current_wp=0;b.f_think_time+=.5f;
    flat=false;spyScene=2;
    check(escapeDue(&b) && indexOK(q.cover) && b.goto_wp==q.cover,"route to cover for a breach");
    int first=q.cover;
    b.f_think_time+=1.1f;
    check(escapeDue(&b) && indexOK(q.cover) && q.cover!=first,"replan after making no progress");
    check(!retreatRoute(0,8,team,wp(4),480),"reject a retreat crossing the pack");
    // A crouching player behind this lip is protected, a standing one isn't.
    v.origin=wp(2);b.current_wp=2;b.f_think_time+=.3f;
    generated.rooms.marked.push_back({{200,-48,0},{300,48,96}});
    check(VulpineSpawnRoom(wp(2)),"detpack retreat control inside a spawn");
    check(packScreen(src,wp(2),&e)==Screen::Low && escapeDue(&b) && !b.f_move_speed &&
          (v.button&IN_DUCK),"use low cover from a crouch");
    v.flags|=FL_DUCKING;v.origin.z-=18;b.f_think_time+=.1f;
    check(escapeDue(&b) && (v.button&IN_DUCK),"stable crouch at physical crouch height");
    generated.rooms={};
    v.flags&=~FL_DUCKING;v.origin.z+=18;
    flat=true;spyScene=0;b.f_think_time+=.1f;
    check(escapeDue(&b) && q.cover<0 && (b.f_move_speed || b.f_side_speed),
          "react when a protecting door opens");
    check(sheltering(&b),"blind idle cannot cancel the retreat");
    e.v.flags=FL_KILLME;b.f_think_time+=.05f;
    check(!escapeDue(&b) && m.mode==Free && !q.guard.player,"defused pack ends retreat");
    spawnAreaWP[team]=-1;packEnt=nullptr;
    markBreach(&b);b.f_think_time+=6.1f;
    check(!escapeDue(&b) && !breachRequests[0].player,"no phantom breach on failed placement");
}
