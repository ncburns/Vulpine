// Confirm the dispatch through the approach planner, takeoff,
// initial flying frame and release. No simulated impulse or landing claim.
{
    int run=std::array<int,3>{112,280,510}[stage];
    auto soldierAt=[&](int at){
        setup(TFC_CLASS_SOLDIER,at,0);v.health=100;v.armorvalue=200;
        b.current_weapon.iId=TF_WEAPON_RPG;b.current_weapon.iClip=3;
        b.f_max_speed=240;v.maxspeed=240;b.grenades[0]=2;
    };
    soldierAt(stage);planJump(&b,m);
    check(!m.held && command.empty(),"no grenade prime at Blue spawn");
    soldierAt(run);planJump(&b,m);
    check(!m.held && command.empty(),"no non-carrier run-up frag");
    soldierAt(run);b.bot_has_flag=true;v.armorvalue=158;
    check(!directCap(&b,m) && !m.held,"no combo without high reserves");
    v.armorvalue=200;
    if(stage!=1){
        check(!directCap(&b,m) && !m.held && command.empty(),"no combo through obstructed approach");
    }else{
    check(directCap(&b,m) && m.carrying && !m.direct && m.land==stage+3 &&
          m.boost==Combo && command=="+gren1","reserve timed frag with a loaded RPG for final pad");
    v.origin=m.start;b.current_wp=m.from;v.button=0;
    v.velocity=(wp(m.land)-v.origin).Normalize()*runningSpeed(&b);
    b.f_think_time=m.prime+concTime(wp(m.land)-v.origin)+.01f;
    check(jumpRun(&b,m) && m.mode==Air && (v.button&IN_JUMP),"jump with frag still held");
    v.flags=0;v.velocity.z=245;v.button=0;b.f_think_time+=.02f;
    check(jumpRun(&b,m) && (v.button&IN_ATTACK) && m.held==1 && m.shot,"rocket on rising frame of combo");
    v.button=0;b.f_think_time=m.prime+4.12f;
    check(jumpRun(&b,m) && !m.held && command=="-gren1","release frag input after combo");
    }
    std::cout<<"B3 "<<stage+1<<" Blue Soldier combo "<<run<<" via "<<m.from<<" to "<<m.land<<"."<<std::endl;
}
