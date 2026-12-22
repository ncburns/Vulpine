// Modified for FoXBot FG5.8 Universal on 2026-12-19. See the accompanying change notes.
// SPDX-License-Identifier: GPL-2.0-or-later
// FG5.7. Test movement commands with injected velocities and map traces.
{
    const int approach=std::array<int,3>{114,245,514}[stage];
    setup(TFC_CLASS_SOLDIER,stage,0);
    b.current_weapon.iId=TF_WEAPON_RPG;b.current_weapon.iClip=3;
    v.health=100;v.armorvalue=200;b.bot_has_flag=true;
    check(!take(&b,m,stage,stage+3,Rocket,300,true),"no distant attack rocket");
    int refused=0;
    for(auto leg:attacks)if(leg.stage==stage && (wp(leg.from)-wp(stage+3)).Length2D()>finalRocketRange){
        b.bot_has_flag=false;v.origin=wp(leg.from);b.current_wp=leg.from;
        check(!take(&b,m,leg.from,leg.to,Rocket,leg.peak,true),"no far Blue shortcut");++refused;
    }
    check(refused>0,"far RPG tests covered");
    for(int cls:{TFC_CLASS_MEDIC,TFC_CLASS_SCOUT}){
        setup(cls,approach,0);b.bot_has_flag=true;b.grenades[1]=1;
        b.f_max_speed=v.maxspeed=cls==TFC_CLASS_SCOUT?400:320;
        check(directCap(&b,m) && m.direct && m.boost==HandConc,"plan a direct handheld conc");
        Vector d=wp(m.land)-v.origin;float when=concTime(d);
        d.z=0;d=d.Normalize();Vector across(-d.y,d.x,0);
        b.f_think_time=m.prime+when+.004f;
        v.velocity=Vector(0,0,0);v.button=IN_JUMP;
        check(jumpRun(&b,m) && m.mode==RunUp && !(v.button&IN_JUMP),"no stationary conc jump");
        v.velocity=across*300;b.f_think_time+=.02f;
        check(jumpRun(&b,m) && m.mode==RunUp && !(v.button&IN_JUMP),"reject a sideways run-up");
        v.velocity=d*runningSpeed(&b);b.f_think_time+=.02f;
        check(jumpRun(&b,m) && m.mode==Air && (v.button&IN_JUMP),"take off with forward momentum");
        check(when<3.80f && m.held==2,"conc timed for target elevation");
        release(&b,m);
    }
    // A failed pair of adjacent firing stations must not oscillate
    // straight back and forth. A new drop resets old rejections.
    int n=std::array<int,3>{90,244,478}[stage];
    setup(TFC_CLASS_DEMOMAN,n,1);
    places[0]={};flag=edict_t{};flag.v.impulse=stage+300;flag.v.origin=wp(n)-Vector(0,0,24);
    auto& p=placement(&b,stage,flag.v.origin,&flag);
    auto& tr=traps[0];
    check(pickPosition(&b,p),"initial dry post");
    Vector first=p.pose;
    for(int k=0;k<3;k++){
        p.picked=true;Vector last=p.pose;resetAim(p,tr,&b);
        check(missedPost(p,last,b.f_think_time) && missedPost(p,first,b.f_think_time),"remember misses");
        if(!pickPosition(&b,p))break;
        check(!missedPost(p,p.pose,b.f_think_time),"never return to an active rejection");
    }
    flag.v.origin.x+=14;placement(&b,stage,flag.v.origin,&flag);
    check(!missedPost(p,first,b.f_think_time) && !p.picked,"station history follows only this drop");
    places[0]={};traps[0]={};
    if(stage==2){
        const auto base=world.pStringBase;
        world.pStringBase="floodgate_b3\0building_sentrygun";
        setup(TFC_CLASS_SNIPER,477,0);v.view_ofs.z=28;
        weapon_defs[TF_WEAPON_SNIPERRIFLE].iAmmo1=0;b.m_rgAmmo[0]=24;
        b.current_weapon.iId=TF_WEAPON_SNIPERRIFLE;
        edict_t turret{};turret.v.team=2;turret.v.classname=13;turret.v.health=180;
        hit=nullptr;gunEnt=&turret;
        bool found=false;
        for(int at:{477,475,514,510,513,515,828,841,856,859}){
            v.origin=wp(at);Vector eye=v.origin+v.view_ofs;
            for(int x=-390;!found && x<=390;x+=6)for(int y=1520;!found && y<1950;y+=12){
                Vector stand,normal;
                if(!terrain(&b,Vector(float(x),float(y),5),stand,normal) || normal.z<.98f)continue;
                Vector point=stand-Vector(0,0,8);
                if(clear(eye,point) || clear(eye,point+Vector(0,0,14)) || clear(eye,point-Vector(0,0,9)))continue;
                turret.v.origin=point;turret.v.absmin=point-Vector(16,16,16);
                turret.v.absmax=point+Vector(16,16,16);forwardDir=(point-eye).Normalize();
                Vector shot;
                if(!gunSpot(&b,&turret,shot) || (shot-point).Length2D()<5)continue;
                check(clear(eye,shot),"side ray through a gap in the real dam geometry");
                b.enemy.ptr=&other;check(sightGun(&b) && b.enemy.ptr==&turret,"a player does not steal the shot");
                trackGun(&b);check((look-shot).Length()<.1f,"aim at the exposed turret edge");
                std::cout<<"Spillway partial gun from "<<at<<" to "<<x<<","<<y<<" visible offset "<<(shot-point).Length2D()<<std::endl;
                found=true;
            }
            if(found)break;
        }
        check(found,"partial cover on real B3 geometry");
#include "rifle58.inc"
        gunEnt=nullptr;b.enemy.ptr=nullptr;world.pStringBase=base;
    }
}
