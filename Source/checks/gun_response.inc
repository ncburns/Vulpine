// SPDX-License-Identifier: GPL-2.0-or-later
// Use separate player, wall, and turret intersections in an unmarked lane.
{
    auto base=world.pStringBase;
    world.pStringBase="lane5\0building_sentrygun";
    edict_t sg{},wall{},friendEnt{};
    gunEnt=boxGun=&sg;sg.v.classname=6;sg.v.health=160;
    wall.v.solid=SOLID_BSP;
    auto ac=weapon_defs[TF_WEAPON_AC];
    weapon_defs[TF_WEAPON_AC].iId=TF_WEAPON_AC;weapon_defs[TF_WEAPON_AC].iAmmo1=1;
    auto placeGun=[&](Vector q){
        sg.v.origin=q;sg.v.absmin=q-Vector(16,16,20);sg.v.absmax=q+Vector(16,16,20);
    };
    auto emptyBoard=[](){for(auto& board:contacts)for(auto& g:board)g={};};
    for(int tm:{0,1}){
        sg.v.team=2-tm;
        placeGun(Vector(520,0,46));
        wall.v.absmin=Vector(250,-120,0);wall.v.absmax=Vector(265,8.23f,185);
        closedBrush=&wall;
        auto arrive=[&](int cls,int node=0){
            setup(cls,node,tm);v.origin=wp(node);v.view_ofs=Vector(0,0,28);v.health=100;
            v.velocity=Vector(0,0,0);v.button=0;reactions[0]={};sweeps[0]={};
            m={};m.player=b.pEdict;m.team=tm;peeks[0]={};b.jobType[0]=JOB_NONE;
            b.enemy.ptr=nullptr;b.enemy.seenWithFlag=false;v.weapons=0;
        };
        const int arms[][2]={{TFC_CLASS_SCOUT,TF_WEAPON_NAILGUN},{TFC_CLASS_MEDIC,TF_WEAPON_SUPERNAILGUN},
            {TFC_CLASS_SOLDIER,TF_WEAPON_RPG},{TFC_CLASS_PYRO,TF_WEAPON_IC},
            {TFC_CLASS_ENGINEER,TF_WEAPON_RAILGUN},{TFC_CLASS_DEMOMAN,TF_WEAPON_SHOTGUN},
            {TFC_CLASS_HWGUY,TF_WEAPON_AC}};
        for(auto& role:arms){
            emptyBoard();arrive(role[0]);b.current_wp=-1;
            b.current_weapon.iId=role[1];b.current_weapon.iAmmo1=30;b.current_weapon.iClip=4;
            b.m_rgAmmo[1]=30;observeGuns(&b);
            auto* intel=gunReport(&b,&sg);
            check(intel && intel->point.y>14.6f,"see a real exposed edge missed by the mid-plane grid");
            GunAim focus{};
            check(aimAtGun(&b,focus) && focus.visible && b.enemy.ptr==&sg && focus.spot.y>14.6f,
                  "commit to the exposed side rather than the obstructed center");
            v.button=IN_ATTACK;
            check(fireAtGun(&b,focus) && !(v.button&IN_ATTACK),"wait for the turn before firing");
            forwardDir=(focus.spot-v.origin-v.view_ofs).Normalize();
            check(fireAtGun(&b,focus) && (v.button&IN_ATTACK),"shoot as soon as the visible side is lined up");
            hit=&friendEnt;
            check(fireAtGun(&b,focus) && !(v.button&IN_ATTACK),"crossing player cancels a lined-up shot");
            hit=nullptr;v.button=0;b.f_move_speed=275;
            check(keepGunRange(&b,focus) && b.f_move_speed<80,"avoid charging straight into a gun");
            b.bot_has_flag=true;
            check(!aimAtGun(&b,focus) && !flankGun(&b),"leave the carrier's priority and steering intact");
            b.bot_has_flag=false;v.button=0;m.mode=Plant;
            check(!aimAtGun(&b,focus),"never interrupt the gate plant to fight a gun");
            m.mode=Free;b.jobType[0]=JOB_BUILD_DISPENSER;b.currentJob=0;b.job[0].phase=2;
            check(!aimAtGun(&b,focus),"the final build position wins over the gun and peek");
        }
        closedBrush=nullptr;emptyBoard();arrive(TFC_CLASS_SOLDIER);
        reset(1,TFC_CLASS_SNIPER,1);auto& scout=bots[1];scout.current_team=tm;
        scout.pEdict->v.team=tm+1;scout.f_think_time=59.8f;
        Vector point;
        check(visibleSentry(&scout,point)==&sg,"share a gun from a different class");
        scout.is_used=false;
        forwardDir=Vector(-1,0,0);
        GunAim focus{};
        check(aimAtGun(&b,focus) && !focus.visible && !b.enemy.ptr && !fireAtGun(&b,focus),
              "a call starts a turn without allowing a blind shot");
        b.f_think_time+=.04f;
        check(aimAtGun(&b,focus) && !focus.visible,"keep turning between the ordinary enemy scans");
        forwardDir=(look-v.origin-v.view_ofs).Normalize();
        check(aimAtGun(&b,focus) && focus.visible,"acquire after turning into view");
        ++sg.serialnumber;
        check(!fireAtGun(&b,focus) && !gunReport(&b,&sg),"discard a destroyed sentry even on same-frame slot reuse");
        // A teammate reports a crossfire lane. Compare two real paths to
        // the same goal, with the upper passage shielded by a wall.
        emptyBoard();arrive(TFC_CLASS_MEDIC,1);b.goto_wp=b.lastgoto_wp=12;
        placeGun(Vector(770,-640,48));
        wall.v.absmin=Vector(180,18,0);wall.v.absmax=Vector(1250,46,150);closedBrush=&wall;
        check(!flankGun(&b),"no detour without intel");
        b.f_think_time+=.6f;scout.f_think_time=b.f_think_time;reportGun(&scout,&sg,sg.v.origin);
        check(flankGun(&b) && (b.branch_waypoint==22 || b.branch_waypoint==23) && b.goto_wp==12,
              "choose the sheltered branch on a teammate report and preserve the original goal");
        for(int id:{6,22,23,7}){
            b.current_wp=id;v.origin=wp(id);b.f_think_time+=.12f;
            b.branch_waypoint=-1;
            flankGun(&b);
            check(b.branch_waypoint==(id==6?22:id==22?23:-1),"follow the detour across both links without an about-face");
            if(id==6){
                v.v_angle.y=0;
                check(followGunFlank(&b) && std::fabs(b.f_side_speed)>150 && std::fabs(b.f_move_speed)<1,
                      "keep moving into the side passage while aiming across it");
            }
        }
        b.f_think_time+=19;
        check(!gunReport(&b,&sg),"team sighting expires");
        if(!tm){
            arrive(TFC_CLASS_SOLDIER,6);v.origin=wp(6);b.goto_wp=12;
            reportGun(&b,&sg,sg.v.origin);
            sentryLoss(&b,nullptr,"shotgun");
            check(!lethalLane(&b),"do not blame a gun for a different death");
            v.dmg_inflictor=&sg;
            sentryLoss(&b,&sg,"sentrygun");v.dmg_inflictor=nullptr;
            b.last_spawn_time+=20;b.f_think_time+=30;b.current_wp=1;v.origin=wp(1);
            check(lethalLane(&b) && gunReport(&b,&sg),"retain confirmed gun across respawn");
            check(flankGun(&b) && (b.branch_waypoint==22 || b.branch_waypoint==23),
                  "Blue changes approach after a lethal lane");
            ++sg.serialnumber;
            check(!lethalLane(&b) && !flankGun(&b) && b.branch_waypoint<0,"clear loss on gun replacement");
            std::cout<<"Death attribution, second life, covered route and gun replacement passed.\n";
        }
        closedBrush=nullptr;
    }
    weapon_defs[TF_WEAPON_AC]=ac;world.pStringBase=base;
    reactions[0]={};emptyBoard();gunEnt=boxGun=closedBrush=nullptr;
    std::cout<<"Both teams: partial sight, sustained turns, weapon input, protected jobs, and covered detours passed.\n";
}
