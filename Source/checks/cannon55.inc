// SPDX-License-Identifier: GPL-2.0-or-later
// FG5.5 2026-12-19. Feed weapon data through FoXBot's real message parsers.
// Movement, sightings, time and the server's CurWeapon reply are fixtures.
void UTIL_MakeVectors(const Vector&){gpGlobals->v_forward=forwardDir;}
float random_float(float a,float h){return (a+h)*.5f;}
Vector VecBModelOrigin(const edict_t* e){return e->v.absmin+e->v.size*.5f;}
void BotNavigateWaypointless(bot_t*){}
bool BotCanSeeOrigin(const bot_t*,const Vector&){return !shut;}

static void cannonChecks(){
    using namespace fg;
    constexpr int ac=TF_WEAPON_AC,ssg=TF_WEAPON_SUPERSHOTGUN,sg=TF_WEAPON_SHOTGUN;
    const auto savedAC=weapon_defs[ac],savedSSG=weapon_defs[ssg],savedSG=weapon_defs[sg];
    const auto savedOther=other;
    auto* savedHit=hit;
    auto& b=bots[0];
    bool wasFlat=flat,wasShut=shut,wasFired=fired;
    int clients=world.maxClients;
    auto oldDir=forwardDir;
    auto oldFire=botdontshoot;
    botdontshoot=false;flat=true;shut=false;hit=nullptr;forwardDir=Vector(1,0,0);
    auto declareGun=[](int id,const char* name){
        BotClient_TFC_WeaponList(const_cast<char*>(name),0);
        for(int field:{4,200,-1,-1,0,0,id,0})BotClient_TFC_WeaponList(&field,0);
    };
    auto report=[](int active,int id,int count){
        g_state=0;
        for(int field:{active,id,count})BotClient_TFC_CurrentWeapon(&field,0);
        g_state=0;
    };
    auto shells=[](int count){
        g_state=0;
        for(int field:{4,count})BotClient_TFC_AmmoX(&field,0);
        g_state=0;
    };
    declareGun(ac,"tf_weapon_ac");
    declareGun(ssg,"tf_weapon_supershotgun");
    declareGun(sg,"tf_weapon_shotgun");
    for(int tm:{0,1}){
        reset(0,TFC_CLASS_HWGUY,0);b.current_team=tm;
        auto& v=b.pEdict->v;v.flags=FL_ONGROUND;v.team=tm+1;
        v.origin=Vector(0,0,36);v.view_ofs=Vector(0,0,28);
        world.maxClients=1;other=edict_t{};other.v.health=100;other.v.team=2-tm;
        other.v.solid=SOLID_SLIDEBOX;other.v.playerclass=TFC_CLASS_SCOUT;
        auto pt=v.origin+v.view_ofs+Vector(80,0,0);
        other.v.origin=pt;
        b.enemy.ptr=&other;b.enemy.f_lastSeen=b.f_think_time;
        b.currentJob=0;auto& job=b.job[0];job.object=&other;
        job.origin=pt;job.phase_timer=b.f_think_time+25;
        auto teleport=[&]{job.phase=2;return JobAttackTeleport(&b)==JOB_UNDERWAY;};
        auto obstacle=[&]{job.phase=1;return JobAttackBreakable(&b)==JOB_UNDERWAY;};
        selections.clear();
        report(0,ac,-1);report(0,sg,5);report(1,ssg,16);
        shells(120);
        check(heavyGun(&b)==ac,"Heavy requests cannon over loaded shotgun");
        readyCannon(&b);
        check(selections.size()==1 && selections.back()=="tf_weapon_ac","return to primary proactively");
        v.button=IN_ATTACK|IN_RELOAD;
        check(BotFireWeapon(Vector(160,0,0),&b,ssg) && !(v.button&(IN_ATTACK|IN_RELOAD)),"await switch, no stray shot");
        check(teleport() && obstacle() && shootStructure(&b,pt,false) &&
              !(v.button&IN_ATTACK) && selections.size()==1,"no job switch loop or pending shotgun fire");
        check(closeHeavyFire(&b) && !(v.button&IN_ATTACK) && selections.size()==1,"close job waits for primary too");
        b.bot_has_flag=true;b.f_move_speed=226;b.f_side_speed=36;
        check(closeShot(&b,Vector(1,0,0)) && !(v.button&IN_ATTACK) && selections.size()==1,"carrier waits for cannon");
        b.f_think_time+=.45f;readyCannon(&b);
        check(selections.size()==2 && selections.back()=="tf_weapon_ac","retry unacknowledged switch");
        report(1,ac,-1);selections.clear();
        for(int reserve:{120,1}){
            shells(reserve);v.button=0;readyCannon(&b);
            b.bot_has_flag=true;b.f_move_speed=226;b.f_side_speed=36;
            check(closeShot(&b,Vector(1,0,0)) && (v.button&IN_ATTACK) && b.f_move_speed==226 &&
                  b.f_side_speed==36,"carrier keeps cannon and course");
            b.bot_has_flag=false;
            v.button=0;b.enemy.f_lastSeen=b.f_think_time;
            check(closeHeavyFire(&b) && (v.button&IN_ATTACK),"hold cannon at close range");
            v.button=0;
            check(BotFireWeapon(Vector(512,0,0),&b,0) && (v.button&IN_ATTACK) && b.f_shoot_time==b.f_think_time,"hold cannon during ordinary combat");
            v.button=0;check(teleport() && (v.button&IN_ATTACK),"attack teleporter with cannon");
            v.button=0;check(obstacle() && (v.button&IN_ATTACK),"attack breakable with cannon");
            v.button=0;check(shootStructure(&b,pt,false) && (v.button&IN_ATTACK),"attack structure with cannon");
            v.button=0;check(!BotFireWeapon(Vector(2500,0,0),&b,0) && !v.button,"preserve range");
            check(selections.empty(),"no shotgun switch through last shell");
        }
        report(1,ac,255);shells(0);v.button=0;
        check(BotFireWeapon(Vector(120,0,0),&b,0) && selections.size()==1 &&
              selections.back()=="tf_weapon_supershotgun" && !v.button,"use loaded backup only when dry");
        report(1,ssg,16);
        check(BotFireWeapon(Vector(120,0,0),&b,0) && (v.button&IN_ATTACK),"fire loaded backup on empty reserve");
        v.button=0;report(1,ssg,0);
        check(teleport() && selections.size()==2 && selections.back()=="tf_weapon_shotgun","second loaded backup when double empty");
        report(1,sg,1);check(teleport() && (v.button&IN_ATTACK),"last chambered shot");
        report(1,sg,0);v.button=0;selections.clear();
        check(!heavyGun(&b) && !BotFireWeapon(Vector(120,0,0),&b,0) && teleport() && obstacle() &&
              !(v.button&(IN_ATTACK|IN_RELOAD)) && selections.empty(),"no oscillation between empty magazines");
        shells(45);readyCannon(&b);
        check(selections.size()==1 && selections.back()=="tf_weapon_ac" && !v.button,"resupply without enemy");
        report(1,ac,0);readyCannon(&b);check(teleport() && (v.button&IN_ATTACK) && selections.size()==1,"fire after resupply");
        int slot=weapon_defs[ac].iAmmo1;
        weapon_defs[ac].iAmmo1=MAX_AMMO_SLOTS;
        check(heavyGun(&b)==ac && heavyShells(&b)==45,"use known shell slot when cannon slot invalid");
        weapon_defs[ac].iAmmo1=slot;
        reset(0,TFC_CLASS_HWGUY,0);report(1,sg,6);shells(90);selections.clear();
        readyCannon(&b);check(heavyGun(&b)==sg && selections.empty(),"never request an unowned weapon");
        v.weapons=(1<<ac);readyCannon(&b);
        check(selections.size()==1 && selections.back()=="tf_weapon_ac","honor inventory before current-weapon update");
        reset(0,TFC_CLASS_HWGUY,0);v.weapons=(1<<ac)|(1<<sg)|(1<<ssg);
        selections.clear();report(1,ac,255);shells(0);
        check(heavyAttack(&b,true) && selections.back()=="tf_weapon_supershotgun","check unreported backup once");
        b.f_think_time+=.15f;
        check(heavyAttack(&b,true) && selections.size()==1 && !(v.button&IN_ATTACK),"allow time for unknown magazine reply");
        report(1,ssg,0);check(heavyAttack(&b,true) && selections.back()=="tf_weapon_shotgun","second unreported backup");
        report(1,sg,0);check(!heavyAttack(&b,true) && selections.size()==2,"dry after both backups checked");
        shells(30);b.nadePrimed=true;readyCannon(&b);check(selections.size()==2,"do not interrupt a primed grenade");
        b.nadePrimed=false;readyCannon(&b);check(selections.size()==3 && selections.back()=="tf_weapon_ac","ready after throw");
        reset(0,TFC_CLASS_HWGUY,0);v.weapons=(1<<ac)|(1<<sg)|(1<<ssg);
        report(1,ac,-1);shells(0);selections.clear();
        check(heavyAttack(&b,true) && selections.size()==1,"dry start with no backup reports");
        b.f_think_time+=.45f;
        check(heavyAttack(&b,true) && selections.size()==2 && selections.back()=="tf_weapon_shotgun","unavailable backup times out");
        b.f_think_time+=.45f;
        check(!heavyAttack(&b,true) && selections.size()==2 && !v.button,"no repeated requests for unavailable weapons");
        report(0,ssg,6);check(heavyAttack(&b,true) && selections.back()=="tf_weapon_supershotgun","late loaded message supersedes estimate");
        v.playerclass=TFC_CLASS_SOLDIER;b.hw.pending=0;selections.clear();readyCannon(&b);
        check(selections.empty(),"leave other classes alone");
    }
    std::cout<<"Heavy checks on "<<STRING(world.mapname)<<" passed for both teams.\n";
    world.maxClients=clients;other=savedOther;hit=savedHit;flat=wasFlat;shut=wasShut;
    fired=wasFired;botdontshoot=oldFire;forwardDir=oldDir;
    weapon_defs[ac]=savedAC;weapon_defs[sg]=savedSG;weapon_defs[ssg]=savedSSG;
    b.is_used=false;
}
