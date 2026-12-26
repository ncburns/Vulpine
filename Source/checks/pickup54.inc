// Modified for Vulpine on 2026-12-19.
// SPDX-License-Identifier: GPL-2.0-or-later
// Simulate sensing the touch and fuse clock.
{
    edict_t parcel{};
    parcel.serialnumber=39;parcel.v.impulse=stage+300;parcel.v.solid=SOLID_TRIGGER;
    reset(0,TFC_CLASS_SPY,home);
    auto& spy=state[0];auto& sv=b.pEdict->v;
    b.current_team=0;sv.team=1;sv.flags=FL_ONGROUND;
    b.f_max_speed=sv.maxspeed=300;sv.health=90;sv.armorvalue=100;
    b.disguise_state=DISGUISE_COMPLETE;b.grenades[PrimaryGrenade]=1;
    b.jobType[0]=JOB_PICKUP_FLAG;auto& j=b.job[0];
    j.object=&parcel;j.f_bufferedTime=b.f_think_time;
    spy={};spy.team=0;spy.stage=stage;spy.player=b.pEdict;spy.goal=usesDamLayout()?-1:cap;
    canWalk=true;command.clear();
    int take=-1;
    for(int i=0;i<num_waypoints && take<0;++i){
        if(!vulpine::profiles::usable(i,0) || !route(home,i,0) || !route(i,cap,0))continue;
        auto dist=(wp(i)-wp(cap)).Length2D();
        if(dist<245 || dist>717 || !floorAt(&b,wp(i)))continue;
        j.origin=parcel.v.origin=wp(i)-Vector(0,0,24);j.waypoint=i;
        if(!usesDamLayout())vulpine::profiles::remember(&parcel,0);
        for(int k=0;k<num_waypoints;++k){
            if(!vulpine::profiles::usable(k,0) || (wp(i)-wp(k)).Length2D()<150 || (wp(i)-wp(k)).Length()>530 ||
               !floorAt(&b,wp(k)) || !route(home,k,0))continue;
            sv.origin=wp(k);b.current_wp=k;
            if(spyRunway(&b,spy)){take=i;break;}
        }
    }
    std::cout<<"Spy handoff "<<(usesDamLayout()?"B3 ":"Dust ")<<stage+1<<" via "<<b.current_wp<<" pickup "<<take<<std::endl;
    check(take>=0 && command=="+gren1" && spy.mode==SpyPickupJump && spy.held==1,"prime on a valid disguised pickup run");
    float primed=spy.prime;
    command.clear();b.f_think_time+=.4f;parcel.v.owner=&other;
    spyRunway(&b,spy);check(command=="-gren1" && spy.held==0 && spy.mode==Free,"abort on stolen item");
    parcel.v.owner=nullptr;spy.cooldown=0;sv.health=20;command.clear();
    check(!spyRunway(&b,spy) && command.empty(),"low health ordinary pickup");
    sv.health=90;check(spyRunway(&b,spy) && command=="+gren1","resume valid pickup");primed=spy.prime;
    sv.origin=spy.start;b.current_wp=take;parcel.v.owner=b.pEdict;
    b.f_think_time=primed+3.42f;b.disguise_state=DISGUISE_NONE;command.clear();
    check(spyRunway(&b,spy) && command.empty() && !(sv.button&IN_JUMP),"wait for carried update");
    sv.velocity=(launchAim(spy,wp(spy.land))-sv.origin).Normalize()*runningSpeed(&b);
    b.bot_has_flag=true;b.f_think_time=primed+concTime(wp(spy.land)-sv.origin)+.01f;
    check(spyRunway(&b,spy) && spy.mode==Air && spy.prime==primed && (sv.button&IN_JUMP) && command.empty(),
          "same fuse after touch, jump while holding");
    sv.flags=0;b.f_think_time=primed+4.13f;sv.velocity=Vector(230,0,175);
    jumpRun(&b,spy);check(command=="-gren1" && !spy.held,"release original grenade key after jump");
    spy={};vulpine::profiles::carried[0]={};command.clear();
}
{
    reset(0,TFC_CLASS_HWGUY,home);
    auto& hv=b.pEdict->v;hv.team=2;
    edict_t close{};close.v.team=1;close.v.health=100;close.v.playerclass=TFC_CLASS_SCOUT;
    close.v.origin=hv.origin+hv.view_ofs+Vector(80,0,0);
    b.enemy.ptr=&close;b.enemy.f_lastSeen=b.f_think_time;b.current_weapon.iId=TF_WEAPON_AC;
    auto oldAc=weapon_defs[TF_WEAPON_AC];
    weapon_defs[TF_WEAPON_AC].iId=TF_WEAPON_AC;weapon_defs[TF_WEAPON_AC].iAmmo1=2;
    b.m_rgAmmo[2]=130;b.current_weapon.iClip=-1;forwardDir=Vector(1,0,0);flat=true;
    check(closeHeavyFire(&b) && (hv.button&IN_ATTACK),"Heavy holds fire at clear close threat");
    hv.button=0;shut=true;check(!closeHeavyFire(&b) && !(hv.button&IN_ATTACK),"wall protects");
    shut=false;close.v.team=2;check(!closeHeavyFire(&b),"teammate protected");flat=false;
    close.v.team=1;b.nadePrimed=true;check(!closeHeavyFire(&b),"respect live grenade");
    weapon_defs[TF_WEAPON_AC]=oldAc;
    reset(0,TFC_CLASS_SNIPER,home);
    auto& rv=b.pEdict->v;rv.team=2;rv.flags=FL_ONGROUND;
    b.current_weapon.iId=TF_WEAPON_SNIPERRIFLE;b.currentJob=0;b.jobType[0]=JOB_SNIPE;b.job[0].phase=3;
    bool changed=false;
    for(int i=0;i<num_waypoints && !changed;++i){
        if(!(waypoints[i].flags&W_FL_SNIPER) || !vulpine::profiles::usable(i,1))continue;
        rv.origin=wp(i);b.current_wp=b.job[0].waypoint=i;
        approaches[0]={};Vector first;
        if(!redLane(&b,first))continue;
        for(int j=0;j<4;j++){
            b.f_think_time+=1.22f;Vector second;
            if(redLane(&b,second) && (first-second).Length()>170 &&
               clear(rv.origin+rv.view_ofs,second) && sweepLane(&b) && (look-second).Length()<1){changed=true;break;}
        }
    }
    if(!changed){
        int aim=WaypointFindNearestAiming(wp(b.current_wp));
        check(indexOK(aim) && sweepLane(&b),"keep the marked Sniper sightline with limited alternatives");
        Vector axis=wp(aim)-wp(b.current_wp),gaze=look-rv.origin;
        axis.z=gaze.z=0;
        check(DotProduct(axis.Normalize(),gaze.Normalize())>.96f,"watch the intended approach");
    }
    b.enemy.ptr=&close;check(!sweepLane(&b),"live enemy takes priority");
    b.enemy.ptr=nullptr;
}
