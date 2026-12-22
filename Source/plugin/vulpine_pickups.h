// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstring>
#include <cstdlib>
// TFC hides most bag contents and team restrictions after DispatchKeyValue.
// Keep just these fields for live, matching entities. Never edit a waypoint.
namespace pickupInfo {
enum { Cells=1, Shells=2, Rockets=4, Nails=8, Health=16, Armor=32, Ammo=15 };
struct Bag {const edict_t* ent=nullptr;int serial=0,team=0,items=0,goal=0;};
inline Bag records[512]{};
inline int used=0;
inline const Bag* find(const edict_t* e){
    for(int i=used-1;i>=0;i--)if(records[i].ent==e && records[i].serial==e->serialnumber)return records+i;
    return nullptr;
}
inline void read(const edict_t* e,const char* type,const char* key,const char* value){
    if(!e || !type || !key || !value || (std::strcmp(type,"info_tfgoal") &&
       std::strcmp(type,"item_tfgoal") && std::strcmp(type,"item_tfgoal_timer") && std::strcmp(type,"i_t_g")))return;
    int flag=!std::strcmp(key,"ammo_cells")?Cells:!std::strcmp(key,"ammo_shells")?Shells:
        !std::strcmp(key,"ammo_rockets")?Rockets:!std::strcmp(key,"ammo_nails")?Nails:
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
    else if(flag)records[used-1].items|=flag;
    else records[used-1].team=amount;
}
}
