// SPDX-License-Identifier: GPL-2.0-or-later
// Included in namespace vulpine::ai.
// Compare complete routes, not waypoint numbers. A candidate has to leave
// the ordinary lane, make forward progress and rejoin without a loop.
struct CarryPath {
    int n=0,id[97]{};
    bool make(int start,int via,int cap,int team,int follow=-1){
        n=0;bool seen[MAX_WAYPOINTS]{};
        int here=start,to=via;
        for(int s=0;s<=96;s++){
            if((!vulpine::profiles::usable(here,team) &&
                !(here!=cap && here!=via && here!=follow && intakeTurn(here,team))) || seen[here])return false;
            seen[here]=true;id[n++]=here;
            if(here==via)to=indexOK(follow)?follow:cap;
            if(here==follow)to=cap;
            if(here==cap)return seen[via] && (!indexOK(follow) || seen[follow]);
            int next=WaypointRouteFromTo(here,to,team);
            if(!indexOK(next) || seen[next])return false; // availability checked at the top of the loop
            if(((waypoints[here].flags|waypoints[next].flags)&
               (W_FL_PATHCHECK|W_FL_TFC_DETPACK_CLEAR|W_FL_TFC_DETPACK_SEAL)) &&
               !clear(wp(here),wp(next)))return false;
            here=next;
        }
        return false;
    }
    // Two markers on the same corridor yield exactly the same sequence.
    // Compare the actual junctions even for a pickup partway down a route.
    int fork(const CarryPath& other)const{
        for(int i=0;i+1<n;i++)for(int j=0;j+1<other.n;j++)if(id[i]==other.id[j]){
            if(id[i+1]!=other.id[j+1])return i;
            break;
        }
        return -1;
    }
    bool distinct(const CarryPath& trunk,int& split)const{
        split=fork(trunk);
        if(split<0)return false;
        int unique=0;float length=0,spread=0;
        for(int j=split+1;j<n;j++){
            Vector p=wp(id[j]);
            float d=1e7f;
            for(int k=1;k<trunk.n;k++){
                auto seg=wp(trunk.id[k])-wp(trunk.id[k-1]);
                auto x=p-wp(trunk.id[k-1]);
                float t=std::clamp(DotProduct(x,seg)/std::max(1.f,DotProduct(seg,seg)),0.f,1.f);
                d=std::min(d,(x-seg*t).Length());
            }
            length+=(p-wp(id[j-1])).Length();
            if(d<1)break;
            spread=std::max(spread,d);++unique;
        }
        return unique>=2 && length>=205 && spread>=98;
    }
};
struct RunLog {
    unsigned key=0;
    int cap=-1,team=-1,count=0;
    float last=-1;
    CarryPath prior[4]{};
    void start(unsigned serial,int goal,int tm,float t){
        if(serial!=key || goal!=cap || team!=tm || last>t+.5f){
            count=0;key=serial;cap=goal;team=tm;last=t;
        }
    }
    float repeat(const CarryPath& path)const{
        float cost=0;
        constexpr float weights[]={1200,570,255,110};
        for(int k=0;k<count;k++){
            int fork=path.fork(prior[k]);
            if(fork<0)cost+=weights[k];
            else cost+=weights[k]*.45f*float(fork)/std::max(1,path.n-1);
        }
        return cost;
    }
    void save(const CarryPath& path,float t){
        for(int k=std::min(count,3);k>0;k--)prior[k]=prior[k-1];
        prior[0]=path;count=std::min(count+1,4);last=t;
    }
};
inline RunLog previousRun[2]{};
inline bool liveTarget(const bot_t*,const edict_t*);
#include "vulpine_lane_risk.h"
inline int graphLane(bot_t* b,int cap,RunLog& log,bool& found,int& follow,bool review=false,
                     bool gunsOnly=false){
    follow=-1;
    int tm=b->current_team,src=b->current_wp;
    found=false;
    if(tm<0 || tm>1 || !indexOK(src) || !indexOK(cap))return -1;
    const int direct=WaypointDistanceFromTo(src,cap,tm);
    const LaneRisk risk(b,cap,gunsOnly);
    const bool urgent=risk.n>=2 || risk.sights;
    if(direct<(risk.sights?355:urgent?545:805) || direct>14900)return -1;
    CarryPath trunk,chosen;
    if(!trunk.make(src,cap,cap,tm))return -1;
    bool mainLine[MAX_WAYPOINTS]{};
    for(int k=0;k<trunk.n;k++)mainLine[trunk.id[k]]=true;
    if(!review)log.start(usesDamLayout()?vulpineGraphRevision:vulpine::profiles::map.serial,cap,tm,b->f_think_time);
    int best=-1;
    chosen=trunk;
    float cost=risk.cost(trunk)+(review?0.f:log.repeat(trunk)+random_long(0,235));
    // A node beyond a late fork is as valid as one near the start.
    // Avoid scoring each intermediate point in the same hallway.
    bool covered[MAX_WAYPOINTS]{};
    int evaluated=0;
    const int branchBudget=(gunsOnly && lethalLane(b))?42:18;
    for(int i=0;i<num_waypoints;i++){
        if(gunsOnly && evaluated>=branchBudget)break;
        if(mainLine[i] || covered[i] || !normal(i) || !vulpine::profiles::usable(i,tm) ||
           (waypoints[i].flags&W_FL_WALK))continue;
        int d=WaypointDistanceFromTo(src,i,tm),z=WaypointDistanceFromTo(i,cap,tm);
        if(d<115 || z<170 || z>=direct-65 || d>direct || d+z>direct+std::min(urgent?1850:1480,direct/(urgent?2:3)))continue;
        if(gunsOnly && d>1800)continue;
        CarryPath candidate;int fork;
        auto consider=[&](int exit,int len){
            if(!candidate.distinct(trunk,fork) ||
               WaypointDistanceFromTo(candidate.id[fork],cap,tm)<(urgent?390:570))return;
            for(int j=fork+1;j<candidate.n;j++)covered[candidate.id[j]]=true;
            found=true;
            ++evaluated;
            float score=(len-direct)*.34f+risk.cost(candidate)+
                (review?0.f:log.repeat(candidate)+random_long(0,180));
            if(score<cost){cost=score;best=i;follow=exit;chosen=candidate;}
        };
        if(candidate.make(src,i,cap,tm))consider(-1,d+z);
        else if(urgent){
            // Two parallel corridors can tie. The shortest path to either
            // end alone doubles back. Commit to crossing the connecting edge.
            for(auto* p=paths[i];p;p=p->next)for(auto j:p->index){
                if(!indexOK(j) || mainLine[j] || !normal(j) || !vulpine::profiles::usable(j,tm) ||
                   (waypoints[j].flags&W_FL_WALK) || WaypointRouteFromTo(i,j,tm)!=j)continue;
                int left=WaypointDistanceFromTo(j,cap,tm);
                int len=d+WaypointDistanceFromTo(i,j,tm)+left;
                if(left>=z || len>direct+std::min(1850,direct/2))continue;
                if(candidate.make(src,i,cap,tm,j))consider(j,len);
            }
        }
    }
    if(found && !review)log.save(chosen,b->f_think_time);
    return best;
}
// A detour can briefly increase the distance remaining. Retire a split
// only when the bot has reached it or is already on its outbound path.
inline bool pastFork(int from,int via,int cap,int team){
    if(!indexOK(via) || !indexOK(from))return true;
    for(int k=0;k<96 && indexOK(via);k++){
        if(via==from)return true;
        if(via==cap)break;
        via=WaypointRouteFromTo(via,cap,team);
    }
    return false;
}

// Review only when a dangerous route remains ahead. Reject reversals,
// marginal switches, and detours across inactive links.
inline void reconsiderLane(bot_t* b,Move& m,int cap,bool gunsOnly=false){
    const float t=b->f_think_time;
    int tm=b->current_team,src=b->current_wp;
    if(tm<0 || tm>1 || !indexOK(src) || !indexOK(cap) || t<m.reviewLane ||
       !grounded(b) || b->pEdict->v.waterlevel || b->pEdict->v.movetype==MOVETYPE_FLY)return;
    m.reviewLane=t+1.2f;
    if(WaypointDistanceFromTo(src,cap,tm)<((lethalLane(b)||capGun(b,cap))?320:545))return;
    LaneRisk risk(b,cap,gunsOnly);
    if(!risk.sights && !risk.n)return;
    const int via=indexOK(m.laneVia)?m.laneVia:cap;
    CarryPath old,next;
    if(!old.make(src,via,cap,tm,m.laneExit))return;
    float was=risk.cost(old);
    if(was<430)return;
    bool found=false;
    int exit=-1;
    int alt=graphLane(b,cap,previousRun[tm],found,exit,true,gunsOnly);
    if(alt<0)alt=cap;
    if(alt==via || !next.make(src,alt,cap,tm,exit) || next.n<2 ||
       risk.cost(next)+370.f>=was)return;
    auto heading=b->pEdict->v.velocity;heading.z=0;
    Vector step=wp(next.id[1])-b->pEdict->v.origin;step.z=0;
    if(heading.Length2D()>110 && DotProduct(heading.Normalize(),step.Normalize())<-.12f)return;
    b->branch_waypoint=m.laneVia=alt==cap?-1:alt;m.laneExit=exit;m.routePicked=true;
    b->lastgoto_wp=cap;m.reviewLane=t+3.2f;
    walks[b-bots]={};turns[b-bots]={};
}
