// SPDX-License-Identifier: GPL-2.0-or-later
// The countdown belongs to the stage, even if the Engineer joins midway,
// changes jobs, or loses a life. All times use the server simulation clock.
#pragma once
#include "vulpine_maps.h"
#include <cstring>
#include <cstdlib>
namespace gateTime {
enum Map { Other, Dust, Dam, Copper };
struct Countdown {
    Map map=Other;
    int stage=-1;
    float opening=-1;
    bool warned=false;
    bool zone=false;
    // Some maps change the delays without changing the manager names.
    struct Schedule { const void* key=nullptr; float delay=0; bool used=false; int zone=-1, cue=0; };
    Schedule schedules[32]{};
    int count=0;
    // Custom maps may call their doors anything. Associate other outputs
    // with the same manager and release time, regardless of field order.
    struct Output { const void* key; float delay; char name[64]; float release; };
    Output outputs[128]{};
    int outputCount=0,active=-1;
    float pendingUntil=-1,nextSearch=-1;
};
inline Countdown clock{};
inline unsigned level=0;
inline void beginMap(const char* map){
    ++level;
    clock={};
    if(!std::strcmp(map,"dustbowl"))clock.map=Dust;
    if(!std::strcmp(map,VULPINE_DAM_MAP))clock.map=Dam;
    if(!std::strcmp(map,"copper"))clock.map=Copper;
}
// Match a numbered start manager to its barrier relay, independently
// of the map filename. Never treat a short close/reset as a countdown.
inline int zoneIndex(const char* key,const char* suffix){
    if(!key || std::strncmp(key,"zone",4) || key[4]<'1' || key[4]>'9')return -1;
    char* tail=nullptr;
    const auto n=std::strtol(key+4,&tail,10);
    return n>=1 && n<=64 && !std::strcmp(tail,suffix)?int(n)-1:-1;
}
inline void timing(const void* key,const char* field,const char* value){
    if(!key || !field || !value || clock.count>=32)return;
    int zone=zoneIndex(field,"barriermm");
    if(zone<0)zone=zoneIndex(field,"barrier");
    char* end=nullptr;
    const float seconds=std::strtof(value,&end);
    if(end==value || !(seconds>=0 && seconds<=600))return;
    int cue=0;
    if(zone>=0){
        if(seconds<8.f)return;
    }else if(!std::strcmp(field,"10_second_warning") || !std::strcmp(field,"countdown10"))cue=10;
    else if(clock.map==Other && (!std::strcmp(field,"30_second_warning") || !std::strcmp(field,"countdown30")))cue=30;
    else if(clock.map==Other && !std::strcmp(field,"60_second_warning"))cue=60;
    else if(clock.map==Other && !std::strcmp(field,"countdown0") && seconds>=8.f)cue=0;
    else{
        if(clock.map==Other && seconds>=8 && clock.outputCount<128 && *field &&
           std::strlen(field)<sizeof(clock.outputs[0].name)){
            auto& out=clock.outputs[clock.outputCount++];
            out.key=key;out.delay=seconds;out.release=-1;
            std::strcpy(out.name,field);
            if(auto* hash=std::strchr(out.name,'#'))*hash=0;
        }
        return;
    }
    // Prefer an exact release, then the closest warning. Announcements
    // from one manager describe one countdown, even in reverse order.
    for(int i=0;i<clock.count;i++){
        auto& s=clock.schedules[i];
        if(s.key!=key || s.zone!=zone)continue;
        if(cue<s.cue){s.delay=seconds+cue;s.cue=cue;}
        return;
    }
    clock.schedules[clock.count++]={key,seconds+cue,false,zone,cue};
}
inline bool scheduledDoor(const char* name){
    if(!name || clock.active<0 || clock.active>=clock.count)return false;
    const auto& s=clock.schedules[clock.active];
    for(int i=0;i<clock.outputCount;i++){
        const auto& o=clock.outputs[i];
        if(o.key==s.key && o.delay>=s.delay-.05f && o.delay<=s.delay+.05f &&
           !std::strcmp(o.name,name))return true;
    }
    return false;
}
inline void start(int stage,float open,bool zone=false){
    clock.opening=open;clock.stage=stage;clock.warned=false;clock.zone=zone;
    clock.active=-1;
}
inline void think(const char* name,float now,const void* key=nullptr){
    // Each multi_manager can think repeatedly as it fires later outputs.
    // Only the first call starts a timer. A shared countdown can run again.
    if(!name)return;
    int stage=-1;
    if(clock.map==Dust || clock.map==Dam){
        if(!std::strcmp(name,"gate_1_mm"))stage=0;
        if(!std::strcmp(name,"cap1"))stage=1;
        if(!std::strcmp(name,"cap2"))stage=2;
        if(stage>=0 && stage==clock.stage)return;
    }else{
        const int zone=zoneIndex(name,"startmm");
        if(zone>=0){
            if(clock.zone && clock.stage==zone)return;
            for(int i=0;i<clock.count;i++){
                const auto& s=clock.schedules[i];
                if(s.zone==zone && s.key==key){start(zone,now+s.delay,true);return;}
            }
            if(clock.map==Copper && zone<3){
                start(zone,now+(zone==0?30.f:35.f),true);return;
            }
        }
        // The shared announcer often starts five seconds after the zone.
        if(clock.zone && !std::strcmp(name,"countdownmm"))return;
    }
    for(int i=0;i<clock.count;i++){
        auto& s=clock.schedules[i];
        if(s.key!=key || s.zone!=-1)continue;
        if(!s.used || (clock.map==Other && now>clock.opening+2)){
            s.used=true;
            start(stage,now+s.delay);
            clock.active=i;
        }
        return;
    }
    if(stage>=0)start(stage,now+(clock.map==Dust?90.f:60.f));
    else if(clock.map==Other && key){
        // Silent managers need a matching gate on the attacking path
        // before any of these delayed events can become a countdown.
        for(int i=0;i<clock.outputCount;i++){
            auto& out=clock.outputs[i];
            if(out.key!=key || out.release>=0)continue;
            out.release=now+out.delay;
            if(out.release>clock.pendingUntil)clock.pendingUntil=out.release;
        }
    }
}
inline void message(const char* s,float now){
    // Exact game tokens only. Ignore chat, bypass notifications, round
    // time remaining, and the delayed 90-second welcome announcement.
    if(!s || *s!='#')return;
    if(!std::strncmp(s,"#dustbowl_",10))s+=10;
    else if(!std::strncmp(s,"#warpath_",9))s+=9;
    else return;
    int left=!std::strcmp(s,"60_secs")?60:!std::strcmp(s,"30_secs")?30:
        !std::strcmp(s,"10_secs")?10:!std::strcmp(s,"gates_open")?0:-1;
    if(left<0)return;
    if(left>10 && clock.warned && now<=clock.opening+1)return;
    clock.opening=now+left;
    clock.warned=left<=10;
}
inline bool ready(int stage,float now){
    if(clock.stage>=0 && stage>=0 && stage!=clock.stage)return false;
    return clock.opening>=0 ? now>=clock.opening-10 : clock.map==Other;
}
}
