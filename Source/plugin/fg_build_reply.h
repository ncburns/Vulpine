// SPDX-License-Identifier: GPL-2.0-or-later
// FoXBot FG5.6 Universal, 2026-12-19. Read the existing server replies.
// Messages can arrive during FakeClientCommand. Scope them to the issuing
// bot and request. A positive reply alone cannot establish ownership.
#pragma once
#include <cstring>
namespace fg {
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
inline void expectBuild(const bot_t* b,int type,int stock=0){
    receipts[b-bots]={b->pEdict,b->pEdict->serialnumber,type,b->f_think_time,b->last_spawn_time,Reply::Waiting,stock};
}
inline bool currentReceipt(const bot_t* b,const BuildReceipt& r){
    return r.bot && r.bot==b->pEdict && r.serial==b->pEdict->serialnumber &&
        r.spawn==b->last_spawn_time && b->f_think_time>=r.sent && b->f_think_time-r.sent<2.5f;
}
inline void buildStatus(int who,const char* msg){
    if(who<0 || who>=32 || !msg || *msg!='#')return;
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
