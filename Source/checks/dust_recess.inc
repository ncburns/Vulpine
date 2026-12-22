// SPDX-License-Identifier: GPL-2.0-or-later
// Stock world hulls and route graph. Pipe updates are synthetic. This
// checks the actual sightlines, issued inputs, and response to landings.
if(stage==1){
    reset(0,TFC_CLASS_DEMOMAN,293);b.current_team=1;b.mission=ROLE_DEFENDER;
    b.current_weapon.iId=TF_WEAPON_PL;b.current_weapon.iClip=6;
    auto& self=b.pEdict->v;self.flags=FL_ONGROUND;self.team=2;
    auto& u=watch[0];auto& r=traps[0];u={};r={};
    vulpine::profiles::carried[0]={};pipes=seriesN=0;command.clear();
    check(guardOther(&b) && u.live && !r.sideBank && !u.flag,"ordinary pad trap first");
    ++r.failed;b.f_think_time+=.1f;
    check(guardOther(&b) && r.sideBank && u.place.picked && route(293,u.place.via,1) &&
        firingWalk(&b,wp(u.place.via),u.place.pose),"Dustbowl 2 switches to reachable inside stance");
    const auto stance=u.place.pose;
    check((stance-Vector(-1632,-1864,-82)).Length2D()<48 && floorAt(&b,stance),"on angled cap");
    self.origin=stance;self.view_ofs.z=28;self.button=0;b.current_wp=u.place.via;
    b.f_think_time+=.1f;
    check(guardOther(&b) && self.button&IN_DUCK && !(self.button&IN_ATTACK),"crouch before close shot");
    self.flags|=FL_DUCKING;self.origin.z-=18;self.view_ofs.z=12;
    edict_t rounds[pipeLimit]{};series=rounds;
    float side=0;
    for(int k=0;k<pipeLimit;++k){
        b.f_think_time+=.54f;self.button=0;forwardDir=Vector(0,0,1);
        check(guardOther(&b) && !(self.button&IN_ATTACK),"do not fire before facing wall");
        const auto point=look;
        if(!k)side=point.y+1864;
        check(std::fabs(std::fabs(side)-64)<1 && std::fabs((point.y+1864)-(k%2?-side:side))<1 &&
              point.z<self.origin.z+self.view_ofs.z,"aim at alternating low inside faces");
        forwardDir=(point-self.origin-self.view_ofs).Normalize();b.f_think_time+=.04f;
        check(guardOther(&b) && self.button&IN_ATTACK && self.button&IN_DUCK &&
            r.shotAt>=0 && !u.place.retreat,"bank from a steady crouch");
        auto& mine=rounds[k].v;mine.owner=b.pEdict;
        mine.origin=r.base+Vector(-10+k*3,k%2?-23:23,-5);
        mine.flags=FL_ONGROUND;++seriesN;++pipes;b.f_think_time+=.26f;
        if(k==pipeLimit-1){
            b.current_weapon.iClip=0;
            for(auto& ammo:b.m_rgAmmo)ammo=0;
            check(pipeEmpty(&b),"last shot used all ammunition");
        }
        guardOther(&b);
    }
    check(u.place.retreat && r.full && u.place.count==8 && route(b.current_wp,u.place.cover,1) &&
          (u.place.hide-r.base).Length2D()>135,"eight settled shots release guard into cover");
    self.origin=u.place.hide-Vector(0,0,18);b.current_wp=u.place.cover;
    const auto safe=u.place.hide;
    for(int k=0;k<32;k++){
        self.button=0;command.clear();b.f_think_time+=.34f;
        check(guardOther(&b) && u.place.retreat && !(self.button&IN_ATTACK) &&
              (u.place.hide-safe).Length()<.01f && command.empty(),"wait under cover with trap intact");
    }
    b.current_weapon.iClip=1;seriesN=pipes=pipeLimit-1;
    b.f_think_time+=.34f;
    check(guardOther(&b) && !u.place.retreat && !r.full,"missing pipe ends cover duty");
    std::cout<<"Dustbowl 2 side-wall trap, via "<<u.place.via<<" corner "<<u.place.corner<<" screened "<<u.place.screen<<std::endl;
    pipes=seriesN=0;series=nullptr;u={};r={};
}
