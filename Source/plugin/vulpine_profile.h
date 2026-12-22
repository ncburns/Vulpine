// Modified for Vulpine 1.0.1, 2026-12-20. Automatic navigation for maps without waypoint files.
// SPDX-License-Identifier: GPL-2.0-or-later
// In-memory view of an unmodified FoXBot graph.
#pragma once
#include "vulpine_maps.h"
extern int max_teams, team_allies[4], RoleStatus[];
extern bool blue_av[8],red_av[8];
extern unsigned vulpineGraphRevision;
bool VulpineGraphReady();

namespace vulpine::profiles {
enum Kind { Stock, General, Capture, Assault, Shared };
struct Profile {
    Kind kind=Stock;
    unsigned graph=0,serial=0,script=0;
    int size=0,attacker=-1;
    int home[2]={-1,-1},goal[2]={-1,-1};
    bool guns[2]{},ammo[2]{};
    bool dual=false,staged=false,linked=false,advanced=false;
    int destination(int tm) const {
        if(tm<0 || tm>1)return -1;
        if(kind==Capture || (kind==Assault && attacker==tm) || kind==Shared)return goal[tm];
        return -1;
    }
    int defend(int tm) const {
        if(tm<0 || tm>1)return -1;
        if(kind==Capture)return home[1-tm];
        return (kind==Assault || kind==Shared) && attacker==1-tm ? goal[attacker] : -1;
    }
};
inline Profile map{};
inline bool usable(int i,int t){
    return i>=0 && i<num_waypoints && !(waypoints[i].flags&(W_FL_DELETED|W_FL_AIMING))
        && WaypointAvailable(i,t);
}
inline bool plain(int i){return i>=0 && i<num_waypoints && !(waypoints[i].flags&(W_FL_DELETED|W_FL_AIMING));}
inline unsigned scriptKey(){
    unsigned mask=0;
    for(int j=0;j<8;++j)mask|=(unsigned(blue_av[j])<<j)|(unsigned(red_av[j])<<(8+j));
    return mask | (unsigned(RoleStatus[0]&127)<<16) | (unsigned(RoleStatus[1]&127)<<23);
}
inline void inspect(Profile& p){
    int flags[2]{},caps[2]{},both[2]{},combo[2]={-1,-1};
    bool scripted=false;
    int goals=0;
    for(int i=0;i<num_waypoints;i++){
        if(!plain(i))continue;
        const int f=waypoints[i].flags;
        if((f&W_FL_TEAM_SPECIFIC) && (f&W_FL_TEAM)>1)return;
        const auto pair=W_FL_TFC_FLAG|W_FL_TFC_FLAG_GOAL;
        if((f&pair)&&waypoints[i].script_flags)scripted=true;
        if(f&W_FL_TFC_FLAG_GOAL)++goals;
        for(int t=0;t<2;t++){
            if(!WaypointAvailable(i,t))continue;
            if(f&W_FL_TFC_SENTRY)p.guns[t]=true;
            if(f&W_FL_AMMO)p.ammo[t]=true;
            if((f&pair)==pair){++both[t];combo[t]=i;continue;}
            if(f&W_FL_TFC_FLAG){++flags[t];p.home[t]=i;}
            if(f&W_FL_TFC_FLAG_GOAL){++caps[t];p.goal[t]=i;}
        }
    }
    p.staged=goals>1 || VulpineStaged();
    bool valid[2]{};
    for(int t=0;t<2;t++){
        // An open shortcut can add a second combined marker at the
        // church. Prefer the destination tagged for the pickup's phase.
        if(!caps[t] && flags[t]==1 && both[t]>1 && waypoints[p.home[t]].script_flags){
            int match=-1;
            for(int i=0;i<num_waypoints;++i){
                const int pair=W_FL_TFC_FLAG|W_FL_TFC_FLAG_GOAL;
                if(!usable(i,t) || (waypoints[i].flags&pair)!=pair ||
                   waypoints[i].script_flags!=waypoints[p.home[t]].script_flags)continue;
                if(match>=0){match=-1;break;}
                match=i;
            }
            if(match>=0){both[t]=1;combo[t]=match;}
        }
        // Some scripts mark holding positions as both flag and goal. A
        // unique pickup plus one combined destination is a different case.
        if(caps[t]==0 && flags[t]==1 && both[t]==1){p.goal[t]=combo[t];caps[t]=1;}
        if(caps[t]!=1)p.goal[t]=-1;
        if(flags[t]!=1)p.home[t]=-1;
        valid[t]=p.home[t]>=0 && p.goal[t]>=0 &&
            (waypoints[p.home[t]].origin-waypoints[p.goal[t]].origin).Length()>100;
    }
    if(!valid[0]&&!valid[1]){
        if((flags[0]+flags[1]) && (caps[0]+caps[1]))p.kind=General;
        return;
    }
    p.kind=General;
    if(valid[0]&&valid[1]){
        if(p.goal[0]!=p.goal[1] && p.home[0]!=p.home[1]){
            p.kind=Capture;p.dual=true;
        }else if(p.goal[0]==p.goal[1] && p.home[0]==p.home[1] && scripted){
            p.kind=Shared;
            if(RoleStatus[0]>=75 && RoleStatus[1]<=25)p.attacker=0;
            if(RoleStatus[1]>=75 && RoleStatus[0]<=25)p.attacker=1;
            // In Avanti-style scripts the paired role switches (5 and
            // 7) identify the attackers even before the first pickup.
            if(blue_av[6]!=red_av[6] && blue_av[4]==blue_av[6] && red_av[4]==red_av[6])
                p.attacker=blue_av[6]?0:1;
        }
    }else if(scripted || (RoleStatus[0]>=75 && RoleStatus[1]<=25) ||
                         (RoleStatus[1]>=75 && RoleStatus[0]<=25)){
        const int t=valid[0]?0:1;
        if(!flags[1-t] || p.home[1-t]==p.home[t]){p.kind=Assault;p.attacker=t;}
        // Some hand-authored scripts only expose objectives to the
        // attacking team. Detect adjacent flag stands and cap markers
        // across script phases without activating another team's nodes.
        if(p.kind==Assault && scripted && p.staged && !VulpineAutomatic()){
            for(int i=0;i<num_waypoints;i++){
                if(!plain(i) || i==p.home[t] || i==p.goal[t] || !waypoints[i].script_flags)continue;
                const auto& w=waypoints[i];
                if((w.flags&W_FL_TEAM_SPECIFIC) && (w.flags&W_FL_TEAM)!=t)continue;
                if(((w.flags&W_FL_TFC_FLAG_GOAL) && (w.origin-waypoints[p.home[t]].origin).Length()<152) ||
                   ((w.flags&W_FL_TFC_FLAG) && (w.origin-waypoints[p.goal[t]].origin).Length()<152)){
                    p.linked=true;break;
                }
            }
        }
    }
}
// Resolve the two ends of a live leg together. A file may still have
// the previous phase enabled or put an untagged path beside the real cap.
inline bool relayMarkers(Profile& p,int team){
    Vector stand,pad;
    if(team<0 || team>1 || VulpineAutomatic() || !VulpineRelayEndpoints(stand,pad))return false;
    struct Near {int id=-1; float cost=1e9f;};
    Near home[8],goal[8];
    auto insert=[&](Near* list,int i,Vector point,int flag){
        const auto& w=waypoints[i];
        const auto delta=w.origin-point;
        if(std::fabs(delta.z)>110 || delta.Length2D()>192)return;
        Near candidate{i,delta.Length()+.7f*std::fabs(delta.z)+((w.flags&flag)?0.f:64.f)};
        for(int j=0;j<8;++j)if(candidate.cost<list[j].cost){
            const Near old=list[j];list[j]=candidate;candidate=old;
        }
    };
    for(int i=0;i<num_waypoints;++i){
        if(!usable(i,team) || (waypoints[i].flags&(W_FL_LADDER|W_FL_LIFT|W_FL_TFC_JUMP)))continue;
        insert(home,i,stand,W_FL_TFC_FLAG);insert(goal,i,pad,W_FL_TFC_FLAG_GOAL);
    }
    float best=1e9f;
    for(const Near& a:home)for(const Near& b:goal){
        if(a.id<0 || b.id<0 || a.id==b.id || a.cost+b.cost>=best ||
           WaypointDistanceFromTo(a.id,b.id,team)<0)continue;
        int at=a.id;
        for(int k=0;k<num_waypoints && at!=b.id;++k){
            int next=WaypointRouteFromTo(at,b.id,team);
            if(next==at || (!usable(next,team) &&
                !(next!=b.id && VulpinePastPost(next,team))))break;
            at=next;
        }
        if(at!=b.id)continue;
        best=a.cost+b.cost;p.home[team]=a.id;p.goal[team]=b.id;
    }
    if(best==1e9f)return false;
    p.staged=p.linked=true;p.dual=false;
    return true;
}
inline bool available(){
    if(!gpGlobals || !gpGlobals->pStringBase || num_waypoints<8 || num_waypoints>MAX_WAYPOINTS ||
       max_teams>2 || (team_allies[0]&2) || (team_allies[1]&1) || !VulpineGraphReady())return false;
    const char* name=STRING(gpGlobals->mapname);
    if(!*name || (!std::strcmp(name,VULPINE_DAM_MAP) && !VulpineAutomatic()))return false;
    unsigned key=scriptKey();
    if(map.graph!=vulpineGraphRevision || map.size!=num_waypoints || map.script!=key){
        Profile next;next.graph=vulpineGraphRevision;next.size=num_waypoints;next.script=key;next.serial=map.serial+1;
        inspect(next);
        if(next.kind==Shared && next.attacker<0 && map.kind==Shared &&
           map.graph==vulpineGraphRevision && map.size==num_waypoints)next.attacker=map.attacker;
        int t=VulpineAttacker();
        if(t>=0 && t<=1){
            const bool confirmed=VulpineRelayStage()>=0 && !VulpineAutomatic();
            if(confirmed && !relayMarkers(next,t)){
                // Never order a run back to a stale endpoint.
                next.home[t]=next.goal[t]=-1;next.kind=General;
            }else if(next.home[t]>=0 && next.goal[t]>=0){
                next.kind=Assault;next.attacker=t;
            }
        }
        if(VulpineRelayStage()>=0){
            next.advanced=VulpineRelayStage()>0;
        }else if(next.staged && (next.kind==Shared || next.linked || VulpineFlagStages())){
            // A script-only map may lack a unique BSP chain. Respect its
            // gate setup on the opening leg. Regroup once a new pickup
            // replaces a previous capture point.
            const int side=next.attacker==1?1:0;
            const int home=next.home[side],goal=next.goal[side];
            if(plain(home) && plain(goal)){
                const Vector spot=waypoints[home].origin;
                if(map.graph==vulpineGraphRevision && map.size==num_waypoints && plain(map.goal[side]) &&
                   ((map.goal[side]==goal && map.advanced) ||
                    (map.goal[side]!=goal && (spot-waypoints[map.goal[side]].origin).Length()<=384)))
                    next.advanced=true;
                for(int i=0;i<num_waypoints && !next.advanced;++i){
                    if(i==goal || !plain(i) || !(waypoints[i].flags&W_FL_TFC_FLAG_GOAL) ||
                       !waypoints[i].script_flags || waypoints[i].script_flags==waypoints[goal].script_flags)continue;
                    if((spot-waypoints[i].origin).Length()<=384)next.advanced=true;
                }
            }
        }
        map=next;
    }
    return map.kind!=Stock;
}
inline bool active(const bot_t* b){
    return b && b->pEdict && b->current_team>=0 && b->current_team<=1 &&
        b->pEdict->v.playerclass!=TFC_CLASS_CIVILIAN && available();
}
inline bool runner(const bot_t* b){
    return b->bot_has_flag && active(b) && map.destination(b->current_team)>=0;
}
// Bind an entity to a side by its observed carrier, never by its impulse
// or by assuming that Red always defends. Reset on map/script transitions.
struct Flag {
    edict_t* e=nullptr;
    int serial=0;
    unsigned profile=0;
    float spotted=-1;
    Vector pos{0,0,0};
    bool valid() const {return profile==map.serial && e && !e->free &&
        serial==e->serialnumber && !(e->v.flags&FL_KILLME);}
    bool dropped() const {return valid() && !e->v.owner && !(e->v.effects&EF_NODRAW);}
};
inline Flag carried[2]{};
inline bool handoffs(){
    return VulpineFlagStages() || map.linked || (map.kind==Shared && map.staged);
}
inline bool relay(){
    const int a=map.attacker;
    return (map.kind==Assault || map.kind==Shared) && a>=0 && a<2 && handoffs() &&
        usable(map.home[a],a) && usable(map.goal[a],a) && map.home[a]!=map.goal[a];
}
inline bool onward(){return map.advanced && relay();}
inline bool fallback(int team){
    return map.advanced && team>=0 && team<=1 && map.attacker==1-team && map.defend(team)>=0;
}
inline int itemStage(const edict_t* e){
    const auto* info=pickupInfo::find(e);
    if(info && info->goal>0)return VulpineFlagStage(info->goal);
    if(VulpineRelayStage()>=0 && e->v.targetname){
        int named=VulpineNamedStage(STRING(e->v.targetname));
        if(named>=0)return named;
    }
    const int phase=VulpineFlagStage(e->v.impulse);
    if(phase>=0 || VulpineRelayStage()<0)return phase;
    // Some servers do not expose goal_no at runtime. A stand is evidence
    // only for a free item. A carrier passing over a cap is not a score.
    for(const auto& f:carried)if(f.valid() && f.e==e)return VulpineRelayStage();
    if(e->v.owner)return VulpineRelayStage();
    return VulpineStandStage(e->v.origin);
}
inline void remember(edict_t* item,int team){
    if(!item || team<0 || team>1 || !available() || map.destination(team)<0)return;
    if(map.kind==Shared && map.attacker!=team){
        map.attacker=team;++map.serial;
    }
    carried[team]={item,item->serialnumber,map.serial};
}
// Collected in the server's existing flag pass. A carried item has
// precedence over a briefly visible old stand. Don't advance on an
// unconfirmed capture, a hidden item, or two conflicting pickups.
inline Flag waiting{};
struct HandoffScan{
    edict_t *ready=nullptr,*held=nullptr;
    bool conflict=false;
    int team=-1,readyPhase=-1,heldPhase=-1;
    void observe(edict_t* e,int ownerTeam){
        if(!e || e->free || (e->v.flags&FL_KILLME))return;
        int phase=-1;
        if(VulpineFlagStages()){
            phase=itemStage(e);
            if(phase<0)return;
        }else if(!available() || !handoffs())return;
        if(ownerTeam==0 || ownerTeam==1){
            if(!held || phase>=heldPhase){held=e;team=ownerTeam;heldPhase=phase;}
            return;
        }
        if(e->v.owner || (e->v.effects&EF_NODRAW) || e->v.solid!=SOLID_TRIGGER)return;
        if(!VulpineFlagStages()){
            const int t=map.attacker==1?1:0;
            if(!usable(map.home[t],t) || (e->v.origin-waypoints[map.home[t]].origin).Length()>152)return;
        }
        // The previous stand can remain solid for a frame after scoring.
        // A known live leg takes precedence in this overlap.
        const int current=VulpineRelayStage();
        if(ready && ready!=e){
            if(current>=0 && readyPhase==current && phase!=current)return;
            conflict=!(current>=0 && phase==current && readyPhase!=current);
        }
        ready=e;readyPhase=phase;
    }
    void finish(){
        waiting={};
        auto* e=held?held:conflict?nullptr:ready;
        if(!e){
            if(!conflict && VulpineRelayStage()>=0)VulpineFlagAbsent();
            return;
        }
        if(VulpineFlagStages()){
            const int phase=held?heldPhase:VulpineReissued(readyPhase,e->v.origin);
            VulpineFollowFlag(phase,team);
            if(VulpineRelayStage()>=0 && phase!=VulpineRelayStage())return;
        }
        if(!available() || !handoffs())return;
        if(held){remember(e,team);return;}
        const int t=map.attacker;
        if(t<0 || t>1 || !usable(map.home[t],t))return;
        if((e->v.origin-waypoints[map.home[t]].origin).Length()<=152)
            waiting={e,e->serialnumber,map.serial};
    }
};
// Initial home sightings and already-dropped objectives can precede
// the first observed carrier, especially after joining a running game.
inline bool objectiveItem(const edict_t* e,int attack) {
    if(!e || e->free || attack<0 || attack>1 || map.home[attack]<0 || (e->v.flags&FL_KILLME))return false;
    if(VulpineRelayStage()>=0 && itemStage(e)!=VulpineRelayStage())return false;
    if(carried[attack].valid() && carried[attack].e==e)return true;
    if(carried[1-attack].valid() && carried[1-attack].e==e)return false;
    if(!e->v.model || !gpGlobals || !gpGlobals->pStringBase)return false;
    const char* mdl=STRING(e->v.model);
    if(!std::strstr(mdl,"flag") && !std::strstr(mdl,"key") && !std::strstr(mdl,"card"))return false;
    if(map.kind==Assault && map.attacker==attack)return true;
    return map.kind==Capture && (e->v.origin-waypoints[map.home[attack]].origin).Length()<112;
}
inline bool defenseItem(bot_t* b,edict_t* e){
    if(!active(b) || b->bot_has_flag || !e || e->free || e->v.owner ||
        (e->v.effects&EF_NODRAW) || map.defend(b->current_team)<0)return false;
    int attack=1-b->current_team;
    auto& item=carried[attack];
    if(item.e!=e || !item.dropped()){
        if(!objectiveItem(e,attack))return false;
        item={e,e->serialnumber,map.serial};
    }
    item.pos=e->v.origin;item.spotted=b->f_think_time;
    return true;
}
}
