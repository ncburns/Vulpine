// SPDX-License-Identifier: GPL-2.0-or-later
// A derivative map reuses the stock graph but moves its bags.
if(stage==2){
    auto saved=world.pStringBase;
    world.pStringBase="dustbowl\0models/backpack.mdl";
    reset(0,TFC_CLASS_ENGINEER,237);b.current_team=1;
    auto& self=b.pEdict->v;self.flags=FL_ONGROUND;self.team=2;
    self.origin=wp(237);self.v_angle.y=0;self.view_ofs.z=28;
    const auto start=self.origin;
    edict_t items[3]{},danger{};
    testBags=items;testBagCount=3;pickupInfo::used=0;
    for(int i=0;i<3;++i){
        items[i].v.model=9;items[i].v.solid=SOLID_TRIGGER;
        items[i].v.origin=start+Vector(40+i*41,0,-20);
        pickupInfo::read(&items[i],"info_tfgoal","ammo_cells","100");
    }
    pickupInfo::read(&items[0],"info_tfgoal","team_no","1");
    pickupInfo::read(&items[2],"info_tfgoal","ammo_shells","50");
    pickupInfo::read(&items[2],"info_tfgoal","health","20");
    pickupInfo::read(&items[2],"info_tfgoal","armorvalue","20");
    auto slot=weapon_defs[TF_WEAPON_SUPERSHOTGUN];
    weapon_defs[TF_WEAPON_SUPERSHOTGUN].iId=TF_WEAPON_SUPERSHOTGUN;
    weapon_defs[TF_WEAPON_SUPERSHOTGUN].iAmmo1=6;
    b.m_rgAmmo[3]=200;b.m_rgAmmo[6]=0;
    job_struct job{};job.waypoint=237;job.phase=1;
    auto& s=nearbyBags[0];s={};
    auto findBag=[&](int what){self.button=0;b.f_think_time+=.27f;return collectNearby(&b,job,what);};
    check(findBag(pickupInfo::Ammo) && s.goal==&items[2] && job.phase==0 &&
          b.f_move_speed>0,"empty shells with full metal finds nearby ammo, ignoring metal-only bags");
    items[2].v.effects=EF_NODRAW;
    check(!findBag(pickupInfo::Ammo),"skip disappeared bag");
    b.m_rgAmmo[6]=50;b.m_rgAmmo[3]=5;s={};
    check(findBag(pickupInfo::Ammo) && s.goal==&items[1],"closest available team-legal bag");
    hurtEnt=&danger;danger.v.solid=SOLID_TRIGGER;danger.v.dmg=15;
    danger.v.absmin=start+Vector(21,-20,-38);danger.v.absmax=start+Vector(35,20,-12);
    check(!findBag(pickupInfo::Ammo),"active hurt volume blocks bag detour");
    hurtEnt=nullptr;s={};items[2].v.effects=0;
    for(int what:{pickupInfo::Health,pickupInfo::Armor}){
        check(findBag(what) && s.goal==&items[2],"match changed health or armor bag by contents");
    }
    s={};items[2].v.origin.x=start.x+380;
    check(!findBag(pickupInfo::Health),"stay local to the supply marker");
    s={};items[2].v.origin.x=start.x+90;shut=true;
    check(!findBag(pickupInfo::Health),"no through-wall local pickup");
    shut=false;
    world.pStringBase=saved;weapon_defs[TF_WEAPON_SUPERSHOTGUN]=slot;
    pickupInfo::used=0;testBags=nullptr;testBagCount=0;s={};supply[0]={};
}
