// SPDX-License-Identifier: GPL-2.0-or-later
// Read the existing server replies.
// Messages can arrive during FakeClientCommand. Scope them to the issuing
// bot and request. A positive reply alone cannot establish ownership.
#pragma once
#include <cstring>
namespace vulpine::ai {
// The engine sends #Dispenser_used to the owner on hostile use. Queue
// one command outside the message callback, bound to the actual device.
struct DeviceUse{
    edict_t* owner=nullptr;
    edict_t* unit=nullptr;
    int serial=0,client=0;
    float time=-1;
};
inline DeviceUse deviceUses[32]{};
inline void hostileUse(bot_t* b,float t){
    auto* e=b->dispenser_edict;
    if(b->current_team!=0 || !b->pEdict || b->pEdict->v.playerclass!=TFC_CLASS_ENGINEER ||
       !b->has_dispenser || !e || e->free)return;
    deviceUses[b-bots]={b->pEdict,e,e->serialnumber,b->pEdict->serialnumber,t};
    b->f_dispenserDetTime=0;
}
inline bool consumeUse(bot_t* b){
    auto& r=deviceUses[b-bots];
    if(!r.unit)return false;
    const auto old=r;r={};
    auto* e=b->dispenser_edict;
    return b->current_team==0 && b->pEdict==old.owner && b->pEdict->serialnumber==old.client &&
        b->pEdict->v.playerclass==TFC_CLASS_ENGINEER && b->pEdict->v.health>0 &&
        b->f_think_time>=old.time-.04f && b->f_think_time-old.time<.75f &&
        b->has_dispenser && e==old.unit && !e->free && e->serialnumber==old.serial && e->v.health>0 &&
        (!e->v.team || e->v.team==1) &&
        !(e->v.flags&FL_KILLME) && e->v.classname && !std::strcmp(STRING(e->v.classname),"building_dispenser");
}
// The exit loss message belongs to the builder. A team build broadcast,
// silent teardown or duplicate notice must never count as a second loss.
struct ExitNotice {
    edict_t* player=nullptr;
    int serial=0,team=-1,site=-1,stage=-1,objective=-1;
    unsigned graph=0;
    float built=0,lost=-1;
};
struct ExitLog { ExitNotice active{},last{},previous{}; };
inline ExitLog exitLogs[32]{};
inline void loseExit(int who){
    auto& b=bots[who];
    auto& log=exitLogs[who];
    auto& x=log.active;
    if(!x.player || x.player!=b.pEdict || x.serial!=b.pEdict->serialnumber ||
       b.current_team!=x.team || b.f_think_time<x.built)return;
    x.lost=b.f_think_time;
    log.previous=log.last;log.last=x;x={};
}
enum class Reply { Waiting, Rejected, Started };
struct BuildReceipt {
    const edict_t* bot=nullptr;
    int serial=0,type=0;
    float sent=0,spawn=0;
    Reply result=Reply::Waiting;
    int stock=0;
    bool footing=false;
};
inline BuildReceipt receipts[32]{};
// The server sends #Sentry_built to the whole team. Only the builder
// gets #Sentry_finish. Keep this receipt independent of job arbitration.
struct PendingSentry {
    edict_t* player=nullptr;
    int serial=0,team=-1,id=-1,stock=0;
    unsigned graph=0;
    float spawn=0,sent=0;
    Vector base{0,0,0};
    bool finished=false;
};
inline PendingSentry pendingSentries[32]{};
inline void expectBuild(const bot_t* b,int type,int stock=0){
    receipts[b-bots]={b->pEdict,b->pEdict->serialnumber,type,b->f_think_time,b->last_spawn_time,Reply::Waiting,stock};
}
inline bool currentReceipt(const bot_t* b,const BuildReceipt& r){
    return r.bot && r.bot==b->pEdict && r.serial==b->pEdict->serialnumber &&
        r.spawn==b->last_spawn_time && b->f_think_time>=r.sent && b->f_think_time-r.sent<2.5f;
}
inline void buildStatus(int who,const char* msg){
    if(who<0 || who>=32 || !msg || *msg!='#')return;
    if(!std::strcmp(msg,"#Teleporter_Exit_Destroyed")){loseExit(who);return;}
    if(!std::strcmp(msg,"#Sentry_finish")){
        auto& token=pendingSentries[who];
        if(token.player && token.player==bots[who].pEdict &&
           token.serial==token.player->serialnumber && token.spawn==bots[who].last_spawn_time &&
           bots[who].f_think_time>=token.sent && bots[who].f_think_time-token.sent<10.f)
            token.finished=true;
        return;
    }
    auto& r=receipts[who];
    if(!currentReceipt(&bots[who],r))return;
    const bool footing=!std::strcmp(msg,"#Build_air") || !std::strcmp(msg,"#Build_stop");
    if(footing || !std::strcmp(msg,"#Build_noroom") || !std::strcmp(msg,"#Build_nobuild")){
        r.footing=footing;
        r.result=Reply::Rejected;
    }
    else if(!std::strcmp(msg,"#Engineer_building") ||
            (r.type==1 && !std::strcmp(msg,"#Dispenser_built")) ||
            (r.type==2 && !std::strcmp(msg,"#Sentry_built")))r.result=Reply::Started;
}
inline Reply buildReply(const bot_t* b,int type,float sent){
    const auto& r=receipts[b-bots];
    return r.type==type && r.sent==sent && currentReceipt(b,r)?r.result:Reply::Waiting;
}
}
