// Modified for Vulpine on 2026-12-19.
// SPDX-License-Identifier: GPL-2.0-or-later
// Compiles the production tactics header against the real FoXBot SDK.
// The test world, fixture links, bot state and server calls are supplied here.
#include <cassert>
#include <fstream>
#include <iostream>
#include <array>
#include <string>
#include <utility>
#include <climits>
#include <vector>
// Include the upstream implementation in this test TU to exercise the
// private Floyd matrix initialization without exposing a new plugin API.
#include "waypoint.cpp"
#include "bot_func.h"
#include "bot_job_assessors.h"
#include "vulpine_tactics.h"
#include "vulpine_motion.h"

int JobDetpackWaypoint(bot_t*);
int spawnAreaWP[4]={-1,-1,-1,-1};
bot_t bots[32]{};
int max_teams=2,team_allies[4]{},RoleStatus[4]={50,50,50,50};
bool blue_av[8]{},red_av[8]{},green_av[8]{},yellow_av[8]{};
int mod_id=TFC_DLL;
#include "bot_client.h"
extern int g_state;
#include "bot_client.h"
edict_t* clients[32]{};
void script(const char*){}
static void constructionReply(const char* msg,int who=0){
    int destination=4;g_state=0;
    BotClient_Engineer_BuildStatus(&destination,who);
    BotClient_Engineer_BuildStatus(const_cast<char*>(msg),who);
    g_state=0;
}
enginefuncs_t g_engfuncs{};
globalvars_t world{};
globalvars_t* gpGlobals=&world;
jobList_struct jl[JOB_TYPE_TOTAL]{};
// Negative control to catch accidental activation on earlier layouts.
static constexpr char previousDamMap[] = "floodgate_b2";
static constexpr int damEntityOffset = sizeof(VULPINE_DAM_MAP);
static int stage=0;
static int redShift=0;
static edict_t *gunEnt=nullptr,*rocketEnt=nullptr,*pipeEnt=nullptr,*hit=nullptr;
static int traceCount=0, pipes=0;
static bool shut=false, fired=false,testWall=false;
static edict_t *teleEnt=nullptr,*series=nullptr;
static int seriesN=0,spyScene=0;
static bool overhead=false;
static Vector look,forwardDir;
static edict_t people[32]{},flag{};
static job_struct offer{};
static bool canWalk=true;
static int navCalls=0,blocks=0;
static bool teamOK(int i,int team) {
    int f=waypoints[i].flags;
    return !(f&W_FL_TEAM_SPECIFIC) || (f&W_FL_TEAM)==team;
}
static void scriptState() {
    std::fill_n(blue_av,8,false);std::fill_n(red_av,8,false);
    blue_av[stage]=true;red_av[stage+redShift]=true;
}
static int offsetSeed=0;
static int32 seed(int32 low,int32 high) { assert(low<=offsetSeed && offsetSeed<=high);return offsetSeed; }
static void quiet(ALERT_TYPE,const char*,...) {}
struct Plane { float x,y,z,d; int type; };
struct Node { int plane; short side[2]; short box[6]; unsigned short faces[2]; };
struct Leaf { int contents; char pad[24]; };
static_assert(sizeof(Plane)==20 && sizeof(Node)==24 && sizeof(Leaf)==28 && sizeof(WAYPOINT)==20);
std::vector<Plane> planes;
std::vector<Node> nodes;
std::vector<Leaf> leaves;
std::vector<int> roots;
struct Clip{ int plane; short side[2]; };
std::vector<Clip> clips;std::vector<int> hulls;
std::ifstream in;
template<class T> T get(){
    T x;
    in.read(reinterpret_cast<char*>(&x),sizeof(T));
    assert(in);
    return x;
}
template<class T> void lump(std::vector<T>& v) {
    int n=get<int>();
    assert(n>0 && n<500000);
    v.resize(n);
    in.read(reinterpret_cast<char*>(v.data()),v.size()*sizeof(T));
    assert(in);
}
int loadEdges(){
    int jumpTargets=0;
    for(int row=0;row<num_waypoints;row++) {
        if(waypoints[row].flags & W_FL_TFC_JUMP) ++jumpTargets;
        int n=get<short>();
        assert(n>=0 && n<1025);
        PATH** tail=&paths[row];
        while(n>0) {
            *tail=static_cast<PATH*>(std::malloc(sizeof(PATH)));
            assert(*tail);
            auto* segment=*tail;
            segment->next=nullptr;
            for(int j=0;j<MAX_PATH_INDEX;j++){
                segment->index[j]=-1;
                if(n>0){
                    int target=get<short>(); assert(vulpine::ai::indexOK(target));
                    segment->index[j]=target;
                    --n;
                }
            }
            tail=&segment->next;
        }
    }
    return jumpTargets;
}
static void authoredRooms(bool requireMarks=true){
    const int n=get<int>();
    assert(n>=124 && n<=(128<<20));
    std::vector<unsigned char> raw(n);
    in.read(reinterpret_cast<char*>(raw.data()),n);
    assert(in);
    vulpine::readRelay(raw.data(),raw.size(),&generated.rooms);
    if(requireMarks)assert(!generated.rooms.marked.empty());
}
void load(const char* path){
    in.open(path,std::ios::binary);
    num_waypoints=get<int>();
    assert(num_waypoints==916);
    for(int i=0;i<num_waypoints;++i) waypoints[i]=get<WAYPOINT>();
    int jumpTargets=loadEdges();
    std::cout<<"Special rocket/conc jump markers "<<jumpTargets<<"\n";
    assert(jumpTargets==11);
    lump(planes);lump(nodes);lump(leaves);lump(roots);
    lump(clips);lump(hulls);
    authoredRooms();
    assert(VulpineSpawnRoom(Vector(-2216,1808,-50)) && VulpineSpawnRoom(Vector(2216,1808,-50)));
    assert(!VulpineSpawnRoom(Vector(0,1808,-50)));
    g_engfuncs.pfnAlertMessage=quiet;
    g_engfuncs.pfnRandomLong=seed;
    WaypointRouteInit();
}
void releasePaths() {
    WaypointFree();
    generated.rooms={};
    for (int i=0;i<4;++i) {
        std::free(from_to[i]);from_to[i]=nullptr;
        std::free(shortest_path[i]);shortest_path[i]=nullptr;
    }
}
float planeD(const Plane& p,const Vector& v){return p.x*v.x+p.y*v.y+p.z*v.z-p.d;}
static bool flat=false;
int contents(const float* x) {
    if(flat)return x[2]>=0?CONTENTS_EMPTY:CONTENTS_SOLID;
    int k=roots[0];
    Vector p(x[0],x[1],x[2]);
    while(k>=0) {
        auto const& n=nodes.at(k);
        k=n.side[planeD(planes.at(n.plane),p)<0];
    }
    return leaves.at(-k-1).contents;
}
bool ray(int k,const Vector& a,const Vector& b) {
    while(k>=0) {
        auto& n=nodes.at(k);
        auto& p=planes.at(n.plane);
        float da=planeD(p,a), db=planeD(p,b);
        if((da<0)==(db<0)){k=n.side[da<0];continue;}
        Vector mid=a+(b-a)*(da/(da-db));
        return ray(n.side[da<0],a,mid) && ray(n.side[db<0],mid,b);
    }
    return leaves.at(-k-1).contents!=CONTENTS_SOLID;
}
// A vertical shot or a slope probe needs the first contact and its
// normal. Traverse near then far leaves in the actual BSP.
bool firstFloor(int root,Vector a,Vector b,float start,float end,Vector normal,TraceResult* tr){
    if(start>=tr->flFraction)return false;
    if(root<0){
        if(leaves.at(-root-1).contents!=CONTENTS_SOLID)return false;
        tr->flFraction=start;tr->vecEndPos=a;tr->vecPlaneNormal=normal;
        tr->fStartSolid=start==0;return true;
    }
    auto& n=nodes.at(root);
    auto& p=planes.at(n.plane);
    float x=planeD(p,a),y=planeD(p,b);
    int nearSide=x<0;
    if((y<0)==nearSide)return firstFloor(n.side[nearSide],a,b,start,end,normal,tr);
    float f=x/(x-y),t=start+f*(end-start);
    Vector mid=a+(b-a)*f;
    if(firstFloor(n.side[nearSide],a,mid,start,t,normal,tr))return true;
    return firstFloor(n.side[1-nearSide],mid,b,t,end,Vector(p.x,p.y,p.z)*(nearSide?-1:1),tr);
}
static float flagWall=0;
static void traceWorld58(const Vector& a,const Vector& b,IGNORE_MONSTERS,edict_t*,TraceResult* tr){
    ++traceCount;
    if(flat){
        if(flagWall && (a.x-207)*(b.x-207)<=0 && a.x!=b.x){
            float t=(207-a.x)/(b.x-a.x);
            if(a.z+(b.z-a.z)*t<flagWall){tr->flFraction=t;return;}
        }
        if(overhead && (a.z>78 || b.z>78)){tr->flFraction=.4f;return;}
        tr->flFraction=shut?0.f:1.f;tr->pHit=hit;
        if(!shut && b.z<0 && a.z>=0){
            tr->flFraction=a.z/(a.z-b.z);tr->vecPlaneNormal=Vector(0,0,1);
            tr->vecEndPos=a+(b-a)*tr->flFraction;
        }
        return;
    }
    if(spyScene){
        tr->flFraction=1;
        if(spyScene==2 && (a.x-207)*(b.x-207)<=0 && a.x!=b.x){
            float t=(207-a.x)/(b.x-a.x);
            if(a.z+(b.z-a.z)*t<39)tr->flFraction=t;
        }
        return;
    }
    if(testWall){
        tr->flFraction=1;
        if(a.y<80 && b.y>=80){
            tr->flFraction=(80-a.y)/(b.y-a.y);
            tr->vecEndPos=a+(b-a)*tr->flFraction;
            tr->vecPlaneNormal=Vector(0,-1,0);
        }
        return;
    }
    tr->pHit=shut?nullptr:hit;
    if(!shut && a.x==b.x && a.y==b.y && a.z>b.z+90){
        tr->flFraction=1;
        for(int k:roots)firstFloor(k,a,b,0,1,Vector(0,0,0),tr);
        return;
    }
    bool ok=!shut;
    for(int k:roots) if(!ray(k,a,b)){ok=false;break;}
    tr->flFraction=shut?0:1;
    // Cover requires an actual hit fraction, including on oblique rays.
    if(!ok && !shut)for(int k:roots)firstFloor(k,a,b,0,1,Vector(0,0,0),tr);
}
#include "target_box58.inc"
int BufferedJobIndex(const bot_t* b,int what) {
    for(int i=0;i<JOB_BUFFER_MAX;++i) if(b->jobType[i]==what) return i;
    return -1;
}
job_struct* InitialiseNewJob(const bot_t* b,int what){
    if(BufferedJobIndex(b,what)>=0) return nullptr;
    offer=job_struct{};offer.waypoint=offer.waypointTwo=-1;return &offer;
}
bool SubmitNewJob(bot_t* b,int what,job_struct* j) {
    j->f_bufferedTime=b->f_think_time;
    if (what==JOB_DEFEND_FLAG) assert(assess_JobDefendFlag(b,*j)==(b->pEdict->v.playerclass==TFC_CLASS_DEMOMAN?805:660));
    b->jobType[0]=what;b->job[0]=*j;return true;
}
void BlacklistJob(bot_t*,int,float){++blocks;}
bool NavigateRelay(bot_t*,bool);
int JobConcussionJump(bot_t*);
static bool driveRoute=false;
bool BotNavigateWaypoints(bot_t* b,bool strafe){
    ++navCalls;
    return driveRoute?NavigateRelay(b,strafe):canWalk;
}
void BotSetFacing(const bot_t*,Vector aim){look=aim;}
static std::vector<std::string> selections;
void UTIL_SelectItem(edict_t*,const char* name){fired=true;selections.emplace_back(name);}
static void face(const float*,float* f,float*,float*){forwardDir.CopyToArray(f);}
static int fakeOffset(const edict_t* e){return e!=nullptr;}
static void reset(int i,int cls,int wp){
    vulpine::ai::volleys[i]={}; // Independent scenario with a new match clock.
    vulpine::ai::lastRocket[i]={}; // A fresh simulated player, even if its slot and clock are reused.
    vulpine::ai::orders[i]={};
    auto& b=bots[i];b=bot_t{};b.pEdict=&people[i];people[i]=edict_t{};
    b.hw={-1,-1,0,0.f};
    b.is_used=true;b.current_team=1;b.mission=ROLE_DEFENDER;b.current_wp=wp;
    b.f_think_time=10;b.pEdict->v.playerclass=cls;b.pEdict->v.health=100;
    b.pEdict->v.origin=waypoints[wp].origin;b.pEdict->v.view_ofs=Vector(0,0,28);
    std::fill_n(b.jobType,JOB_BUFFER_MAX,JOB_NONE);
}
int CountPipebombs(const bot_t*){return pipes;}

#include "movement.inc"
#include "objectives.inc"
#include "vulpine_stage_tests.inc"
#include "cannon55.inc"
#include "scenarios.inc"
bool VectorsNearerThan(const Vector& a,const Vector& b,double d){return (a-b).Length()<d;}
// As in util.cpp, for linking the stock assessor fallback.
bool IsAlive(const edict_t* pEdict) { return pEdict->v.deadflag == DEAD_NO && pEdict->v.health > 0 && !(pEdict->v.flags & FL_NOTARGET) && pEdict->v.movetype != MOVETYPE_NOCLIP; }
bool WaypointVisibleFromTo(int i,int j){return vulpine::ai::indexOK(i) && vulpine::ai::indexOK(j) && vulpine::ai::clear(vulpine::ai::wp(i),vulpine::ai::wp(j));}
Vector GetGunPosition(const edict_t* e){return e->v.origin+e->v.view_ofs;}
