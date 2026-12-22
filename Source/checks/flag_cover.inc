// SPDX-License-Identifier: GPL-2.0-or-later
// A live CTF watch on the practice lane. Add a spawn room at a previously
// attractive spot and exercise selection, an invalidated hold, and arrival.
if(tm==1){
    auto& u=watch[0];
    auto& p=u.place;
    auto& rooms=generated.rooms;
    auto mark=[&](Vector at,float half){
        rooms.marked.push_back({{at.x-half,at.y-half,at.z-36},{at.x+half,at.y+half,at.z+36}});
    };
    check(!rooms.marked.size() && rooms.unmarked.empty(),"map change clears old spawn rooms");
    auto prior=defendFromCover(&b,p,u.post,u.entry);
    check(indexOK(prior),"initial flag cover in practice lane");
    const Vector old=p.hide;
    mark(old,36);
    mark(wp(u.post),26);
    p.cover=prior;p.retreat=true;p.scanCover=b.f_think_time+20;
    check(exposedPost(&b,p),"cached post in spawn invalidates before the next exposure scan");
    auto trial=p;
    const int backup=shelter(&b,trial,u.post,u.entry);
    check(indexOK(backup) && !VulpineSpawnRoom(trial.hide) && !VulpineSpawnRoom(wp(backup)),
          "wide search and default post avoid spawn");
    edict_t shots[5]{};
    series=shots;seriesN=pipes=5;
    for(int k=0;k<5;++k){
        shots[k].v.owner=b.pEdict;shots[k].v.flags=FL_ONGROUND;
        shots[k].v.origin=traps[0].base+Vector(k*3.f,0,0);
    }
    v.flags=FL_ONGROUND;v.origin=old;v.button=0;v.view_ofs.z=28;
    b.current_wp=prior;b.f_think_time+=.25f;u.check=0;
    check(guardOther(&b) && p.retreat && traps[0].full && p.count==5 && indexOK(p.cover) &&
          !VulpineSpawnRoom(wp(p.cover)) && !VulpineSpawnRoom(p.hide) && !(v.button&IN_ATTACK2),
          "move the five-pipe watch outside without clearing the trap");
    b.current_wp=p.cover;v.origin=p.hide;v.button=0;b.f_think_time+=.1f;
    check(guardOther(&b) && (v.button&IN_DUCK) && !b.f_move_speed && !b.f_side_speed,
          "settle at an outside flag post");
    rooms={};
    // Both arrival tolerances must keep moving if the hull still clips a
    // spawn, even with an outside waypoint and outside final destination.
    p.cover=3;p.hide=wp(3);p.scanCover=b.f_think_time+10;
    mark(p.hide-Vector(38,0,0),20);
    b.current_wp=3;v.origin=p.hide-Vector(4,0,0);v.button=0;b.f_think_time+=.1f;
    check(VulpineSpawnRoom(v.origin) && !VulpineSpawnRoom(p.hide) && guardOther(&b) &&
          std::hypot(b.f_move_speed,b.f_side_speed)>0,"universal hold clears the doorway");
    v.button=0;b.f_move_speed=b.f_side_speed=0;
    check(inCover(&b,p,traps[0],3,u.entry)==JOB_UNDERWAY &&
          std::hypot(b.f_move_speed,b.f_side_speed)>0,"waypoint hold clears the doorway");
    rooms={};mark(wp(3)+Vector(0,70,0),18);
    trial=p;trial.hide=wp(3)+Vector(0,65,0);
    check(!VulpineSpawnRoom(wp(3)) && exposedPost(&b,trial),"outside anchor cannot hide inside");
    b.current_team=0;
    check(!spawnPost(&b,trial,trial.hide),"Blue cover policy unchanged");
    b.current_team=1;
    trial.item=nullptr;
    check(spawnPost(&b,trial,trial.hide),"CTF home flag also excludes spawn");
    auto priorKind=vulpine::profiles::map.kind;vulpine::profiles::map.kind=vulpine::profiles::Assault;
    check(!spawnPost(&b,trial,trial.hide),"cap-only post unchanged");
    vulpine::profiles::map.kind=priorKind;
    rooms={};
    rooms.unmarked.push_back({120,0,36});
    check(VulpineSpawnRoom(wp(2)) && !VulpineSpawnRoom(wp(2)+Vector(0,0,105)),
          "unmarked spawn points protect their floor");
    flat=false;spyScene=2;
    check(!VulpineSpawnRoom(wp(2)),"wall shields a valid adjacent post from an unmarked start");
    flat=true;spyScene=0;
    rooms={};mark(wp(6),2800);
    check(defendFromCover(&b,trial,u.post,u.entry)<0,"no legal post cannot force a spawn fallback");
    rooms={};series=nullptr;pipes=seriesN=0;
    std::cout<<"Red flag post exclusions, both searches, cached hold, and doorways passed.\n";
}
