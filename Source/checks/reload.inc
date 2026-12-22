// SPDX-License-Identifier: GPL-2.0-or-later
{
    int cases=0;
    for(int tm:{0,1})for(int gun:{TF_WEAPON_RPG,TF_WEAPON_SHOTGUN,TF_WEAPON_SUPERSHOTGUN,TF_WEAPON_GL,TF_WEAPON_PL}){
        setup(gun==TF_WEAPON_RPG?TFC_CLASS_SOLDIER:TFC_CLASS_DEMOMAN,3,tm);
        reloads[0]={};m=Move{};m.player=b.pEdict;m.spawn=b.last_spawn_time;m.last=b.f_think_time;
        auto& w=b.current_weapon;
        int full=gun==TF_WEAPON_RPG?4:gun==TF_WEAPON_SUPERSHOTGUN?16:gun==TF_WEAPON_SHOTGUN?8:6;
        w.iId=gun;w.iClip=full;w.iAmmo1=20;b.f_move_speed=245;
        topOff(&b);check(!(v.button&IN_RELOAD),"already full");
        v.button=IN_ATTACK;w.iClip--;topOff(&b);check(v.button==IN_ATTACK,"shot not cancelled for top-up");
        b.f_think_time+=.5f;v.button=0;b.bot_has_flag=true;
        topOff(&b);check((v.button&IN_RELOAD) && b.f_move_speed==245,"reload after brief lull without stopping");
        b.f_think_time+=.07f;v.button=0;topOff(&b);check(!v.button,"do not hammer reload");
        b.f_think_time+=.6f;v.button=0;b.enemy.ptr=&people[2];b.enemy.f_lastSeen=b.f_think_time;
        topOff(&b);check(!v.button,"partial magazine during engagement");
        w.iClip=0;topOff(&b);check(v.button&IN_RELOAD,"dry reload during engagement");
        b.enemy.ptr=nullptr;b.bot_has_flag=false;
        for(auto phase:{Air,RunUp,Plant,SpyPickupJump}){
            m.mode=phase;m.last=b.f_think_time+=.5f;
            v.button=IN_RELOAD;topOff(&b);check(!v.button,"uninterrupted boost or plant");
        }
        m=Move{};
        for(int job:{JOB_BUILD_SENTRY,JOB_BUILD_DISPENSER,JOB_BUILD_TELEPORT}){
            v.button=0;b.currentJob=0;b.jobType[0]=job;b.job[0].waypoint=4;
            b.current_wp=3;b.goto_wp=5;b.f_think_time+=.55f;
            walks[0]={};flowRoute(&b);topOff(&b);
            check(!v.button && b.current_wp==3 && (walkingAim(&b)-wp(3)).Length()<.01f,
                "local build keeps exact waypoint despite an eligible straight shortcut");
        }
        b.currentJob=-1;b.nadePrimed=true;topOff(&b);check(!v.button,"hold the primed grenade");
        b.nadePrimed=false;w.iAmmo1=0;topOff(&b);check(!v.button,"no dry reload without ammunition");++cases;
    }
    for(int id:{TF_WEAPON_AC,TF_WEAPON_SNIPERRIFLE,TF_WEAPON_SPANNER,TF_WEAPON_NAILGUN}){
        setup(TFC_CLASS_HWGUY,3,0);b.current_weapon={id,0,50,0};
        v.button=IN_ATTACK;topOff(&b);check(v.button==IN_ATTACK,"continuous or charged weapon untouched");
    }
    std::cout<<"Magazine checks "<<cases<<" team/weapon cases."<<std::endl;
    reloads[0]={};
}
