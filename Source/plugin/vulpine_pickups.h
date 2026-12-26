// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstring>
#include <cstdlib>
// TFC hides most bag contents and team restrictions after DispatchKeyValue.
// Keep just these fields for live, matching entities. Never edit a waypoint.
namespace pickupInfo {
enum { Cells=1, Shells=2, Rockets=4, Nails=8, Health=16, Armor=32, Ammo=15, Primary=64, Secondary=128 };
struct Bag {const edict_t* ent=nullptr;int serial=0,team=0,items=0,goal=0,cells=0,hp=0,armor=0;
    // Workshop bags can also grant shells and health. A large cell
    // count alone does not make a shared spawn refill private.
    bool metal()const{
        return (items==Cells) || (cells>=150 && hp<=30 && armor<=30 &&
            !(items&(Primary|Secondary)));
    }
};
inline Bag records[512]{};
inline int used=0;
inline const Bag* find(const edict_t* e){
    for(int i=used-1;i>=0;i--)if(records[i].ent==e && records[i].serial==e->serialnumber)return records+i;
    return nullptr;
}
inline void read(const edict_t* e,const char* type,const char* key,const char* value){
    if(!e || !type || !key || !value || (std::strcmp(type,"info_tfgoal") &&
       std::strcmp(type,"item_tfgoal") && std::strcmp(type,"item_tfgoal_timer") && std::strcmp(type,"i_t_g")))return;
    auto is=[&](const char* name){return !std::strcmp(key,name);};
    int flag=(is("ammo_cells")||is("a_c"))?Cells:(is("ammo_shells")||is("a_s"))?Shells:
        (is("ammo_rockets")||is("a_r"))?Rockets:(is("ammo_nails")||is("a_n"))?Nails:
        is("no_grenades_1")?Primary:is("no_grenades_2")?Secondary:
        !std::strcmp(key,"health")?Health:!std::strcmp(key,"armorvalue")?Armor:0;
    const bool objective=(!std::strcmp(type,"item_tfgoal") || !std::strcmp(type,"item_tfgoal_timer")) &&
        !std::strcmp(key,"goal_no");
    if(!flag && !objective && std::strcmp(key,"team_no"))return;
    int amount=std::atoi(value);
    if(amount<=0)return;
    if(!used || records[used-1].ent!=e || records[used-1].serial!=e->serialnumber){
        if(used>=512)return;
        records[used++]={e,e->serialnumber};
    }
    if(objective)records[used-1].goal=amount;
    else if(flag){
        auto& bag=records[used-1];
        bag.items|=flag;
        if(flag==Cells)bag.cells=amount;
        if(flag==Health)bag.hp=amount;
        if(flag==Armor)bag.armor=amount;
    }
    else records[used-1].team=amount;
}
}
