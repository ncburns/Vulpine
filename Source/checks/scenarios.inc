// Modified for Vulpine on 2026-12-19.
// SPDX-License-Identifier: GPL-2.0-or-later
// A small regression suite followed by a deterministic map sweep.
static int regressions=0;
static void check(bool result,const char* label) {
    if(!result){std::cerr<<"FAIL "<<label<<"\n";std::exit(1);}
    ++regressions;
}
static void play(int seen,int dropWP,int home,int cap) {
    auto& b=bots[0];auto& second=bots[1];
    reset(0,TFC_CLASS_SOLDIER,seen);
    reset(1,TFC_CLASS_HWGUY,seen);
    reset(2,TFC_CLASS_PYRO,seen);
    reset(3,TFC_CLASS_DEMOMAN,seen);
    reset(4,TFC_CLASS_DEMOMAN,seen);
    flag=edict_t{};
    Vector drop=waypoints[dropWP].origin-Vector(0,0,24);
    flag.v.origin=drop;
    flag.v.impulse=300+stage;
    world.pStringBase=previousDamMap;
    check(!vulpine::ai::observe(&b,&flag),"other beta is untouched");
    world.pStringBase="dustbowl";
    check(!vulpine::ai::observe(&b,&flag),"other A/D maps retain stock behavior");
    world.pStringBase=VULPINE_DAM_MAP;
    b.current_team=0;
    check(!vulpine::ai::observe(&b,&flag),"Blue uses normal collection");
    b.current_team=1;
    flag.v.impulse=300+(stage+1)%3;
    vulpine::ai::observe(&b,&flag);
    check(b.jobType[0]==JOB_NONE,"ignore another stage's flag");
    flag.v.impulse=300+stage;
    flag.v.origin=waypoints[home].origin;
    check(vulpine::ai::observe(&b,&flag)&&b.jobType[0]==JOB_NONE,"ignore caged flag");
    flag.v.origin=drop;flag.v.owner=&people[2];vulpine::ai::observe(&b,&flag);
    check(b.jobType[0]==JOB_NONE,"no pursuit of someone carrying the flag");
    flag.v.owner=nullptr;flag.v.effects=EF_NODRAW;vulpine::ai::observe(&b,&flag);
    check(b.jobType[0]==JOB_NONE,"hidden flag");
    flag.v.effects=0;
    vulpine::ai::observe(&b,&flag);
    check(b.jobType[0]==JOB_DEFEND_FLAG && vulpine::ai::valid(&b,b.job[0]),"visible drop");
    auto& j=b.job[0];
    check(vulpine::ai::clear(waypoints[j.waypoint].origin+Vector(0,0,26),drop+Vector(0,0,12)),"clear eye line");
    check(vulpine::ai::route(seen,j.waypoint,1),"reachable position");
    vulpine::ai::observe(&second,&flag);
    check(second.jobType[0]==JOB_DEFEND_FLAG,"second defender can take a second angle");
    check((waypoints[j.waypoint].origin-waypoints[second.job[0].waypoint].origin).Length2D()>=210,"avoid stacking");
    vulpine::ai::observe(&bots[2],&flag);
    check(bots[2].jobType[0]==JOB_NONE,"no third defender piling in");
    b.enemy.ptr=&people[0];b.f_move_speed=149;
    check(vulpine::ai::guard(&b,j)==JOB_UNDERWAY&&b.f_move_speed==149,"combat first");
    b.enemy.ptr=nullptr;b.nadePrimed=1;
    check(vulpine::ai::guard(&b,j)==JOB_UNDERWAY&&b.f_move_speed==149,"grenade first");
    b.nadePrimed=0;
    b.current_wp=j.waypoint;b.pEdict->v.origin=waypoints[j.waypoint].origin;
    check(vulpine::ai::guard(&b,j)==JOB_UNDERWAY&&b.f_move_speed==0,"hold");
    check(vulpine::ai::indexOK(j.waypointTwo)&&look==waypoints[j.waypointTwo].origin+Vector(0,0,10),"look toward entry");
    b.f_think_time+=1.6f;vulpine::ai::guard(&b,j);
    check(look==drop+Vector(0,0,12),"recheck drop");
    shut=true;
    check(vulpine::ai::guard(&b,j)==JOB_UNDERWAY,"brief obstruction");
    b.f_think_time+=1.1f;
    check(vulpine::ai::guard(&b,j)==JOB_TERMINATED,"persistent obstruction");
    shut=false;
    flag.v.origin=drop+Vector(100,0,0);
    check(assess_JobDefendFlag(&b,j)==PRIORITY_NONE,"release moved flag");
    flag.v.origin=drop;flag.v.owner=&people[1];
    check(vulpine::ai::guard(&b,j)==JOB_TERMINATED,"release when carried");
    flag.v.owner=nullptr;flag.v.effects=EF_NODRAW;
    check(!vulpine::ai::valid(&b,j),"release hidden flag");
    flag.v.effects=0;b.f_think_time=44;
    check(!vulpine::ai::valid(&b,j),"timeout");
    b.f_think_time=14;b.f_killed_time=13;
    check(!vulpine::ai::valid(&b,j),"no stale task after death");
    b.f_killed_time=0;
    int oldStage=stage;stage=(oldStage+1)%3;scriptState();
    check(!vulpine::ai::valid(&b,j),"captured stage retires its post");stage=oldStage;scriptState();
    canWalk=false;
    check(vulpine::ai::guard(&second,second.job[0])==JOB_TERMINATED,"failed route releases post");
    canWalk=true;
    b.jobType[0]=second.jobType[0]=JOB_NONE;
    auto& d=bots[3];
    auto& d2=bots[4];
    vulpine::ai::observe(&d,&flag);
    check(d.jobType[0]==JOB_DEFEND_FLAG,"near drop Demo");
    vulpine::ai::observe(&d2,&flag);
    check(d2.jobType[0]==JOB_NONE,"one Demo per drop");
    d.jobType[0]=JOB_NONE;
    flag.v.origin=drop+Vector(0,-12000,0);
    vulpine::ai::observe(&d,&flag);
    check(d.jobType[0]==JOB_NONE,"unreachable drop does not steal Demo");
    flag.v.origin=drop;
    d.current_weapon.iId=TF_WEAPON_PL;d.current_weapon.iClip=3;
    weapon_defs[TF_WEAPON_PL].iAmmo1=2;d.m_rgAmmo[2]=12;
    d.pEdict->v.origin=waypoints[d.job[0].waypoint].origin;
    const Vector eye=d.pEdict->v.origin+d.pEdict->v.view_ofs;
    forwardDir=Vector(0,0,1);
    check(vulpine::ai::lay(&d,drop,drop,7)&&!(d.pEdict->v.button&IN_ATTACK),"wait to turn");
    d.pEdict->v.flags=FL_DUCKING|FL_ONGROUND;
    forwardDir=(look-eye).Normalize();
    check(vulpine::ai::lay(&d,drop,drop,7)&&(d.pEdict->v.button&IN_ATTACK),"aligned shot");
    d.pEdict->v.button=0;
    vulpine::ai::lay(&d,drop,drop,7);
    check(!(d.pEdict->v.button&IN_ATTACK),"shooting cadence");
    pipes=8;
    edict_t placed[8]{};
    for(int i=0;i<8;++i){
        placed[i].v.owner=d.pEdict;placed[i].v.origin=vulpine::ai::capSlot(drop,vulpine::ai::frontOfCap(stage),i);
    }
    series=placed;seriesN=8;
    check(!vulpine::ai::lay(&d,drop,drop,8,nullptr,true,true),"cap stops at eight confirmed pipes");
    series=nullptr;seriesN=0;pipes=4;
    check(vulpine::ai::lay(&d,drop,drop,7),"nearby drop can still be piped");
    pipes=7;
    check(!vulpine::ai::lay(&d,drop,drop,7),"respect pipe budget");
    pipes=0;shut=true;
    check(!vulpine::ai::lay(&d,drop,drop,7),"blocked aim");
    shut=false;
    job_struct& trap=d.job[1];
    trap=job_struct{};
    trap.waypoint=std::array<int,3>{198,439,734}[stage];d.jobType[1]=JOB_PIPETRAP;
    d.current_wp=trap.waypoint;d.pEdict->v.origin=waypoints[trap.waypoint].origin;
    check(vulpine::ai::holdCap(&d,trap)==JOB_UNDERWAY&&trap.waypointTwo==cap,"active cap fallback");
    check(vulpine::ai::capTaken(&d2),"reserve cap for a single Demo");
    d.jobType[0]=JOB_DEFEND_FLAG;check(!vulpine::ai::capTaken(&d2),"another Demo can backfill");
    for(int i=0;i<5;++i) bots[i].is_used=false;
}
struct Counts {
    int n=0,up=0,cover=0,visible=0;
    void add(int wp,Vector drop,int lane){
        auto p=waypoints[wp].origin, eye=p+Vector(0,0,26),v=drop-p;
        Vector side=Vector(-v.y,v.x,0).Normalize()*92.0f;
        ++n;
        if(p.z-drop.z>=72)++up;
        if(!vulpine::ai::clear(eye,eye+side)||!vulpine::ai::clear(eye,eye-side))++cover;
        if(lane>=0) {
            auto q=waypoints[lane].origin+Vector(0,0,10);
            if(DotProduct(v.Normalize(),(q-eye).Normalize())>0.30f&&vulpine::ai::clear(eye,q))++visible;
        }
    }
};
static int observer(Vector drop) {
    int seen=-1;float best=1.e6f;
    for(int i=0;i<num_waypoints;++i) if(vulpine::ai::normal(i)&&WaypointAvailable(i,1)) {
        auto p=waypoints[i].origin;
        float d=(p-drop).Length();
        float score=std::fabs(d-370);
        if(score<best && d<990 && contents(p)==CONTENTS_EMPTY
           && vulpine::ai::clear(p+Vector(0,0,28),drop)) {best=score; seen=i;}
    }
    return seen;
}
// Supply a repeatable offset to the upstream random-position baseline.
static int baseline(Vector drop,int offset) {
    offsetSeed=offset;
    return WaypointFindInRange(drop,100.0f,1000.0f,1,true);
}
static void blueSweep(int goal){
    int possible=0,improved=0,hitA=0,hitB=0,example=0,totalExtra=0;
    for(int pos=0;pos<num_waypoints;++pos) {
        if(!(waypoints[pos].flags&W_FL_TFC_SENTRY)||!teamOK(pos,1)
            ||!(waypoints[pos].script_flags&(9<<stage))) continue;
        const auto stand=waypoints[pos].origin;
        int aim=-1;
        float best=128;
        for(int k=0;k<num_waypoints;++k) if(waypoints[k].flags&W_FL_AIMING) {
            float d=(stand-waypoints[k].origin).Length();
            if(d<best){best=d;aim=k;}
        }
        assert(aim>=0);
        // Simulated build position, 64 units down the build direction.
        const auto gun=stand+(waypoints[aim].origin-stand).Normalize()*64;
        for(int i=0;i<num_waypoints;++i) {
            if(!vulpine::ai::normal(i)||!WaypointAvailable(i,0)||!teamOK(i,0)
               || (gun-waypoints[i].origin).Length()>1650) continue;
            const auto opt=vulpine::ai::safer(i,goal,gun);
            if(opt.normalHits<2)continue;
            ++possible;
            if(opt.via<0)continue;
            if(!example){
                std::cout<<"Blue example: start "<<i<<", SG marker "<<pos<<", via "<<opt.via<<", hits "<<opt.normalHits<<" -> "<<opt.newHits<<", extra "<<opt.extra<<"\n";
                example=1;
                reset(0,TFC_CLASS_MEDIC,i);
                auto& b=bots[0];
                b.current_team=0;b.bot_has_flag=true;b.goto_wp=goal;b.branch_waypoint=-1;
                check(!vulpine::ai::carrier(&b),"unknown SG preserves stock behavior");
                edict_t sg{};
                const char names[]=VULPINE_DAM_MAP "\0building_sentrygun";
                world.pStringBase=names;
                b.lastEnemySentryGun=&sg;
                sg.v.classname=damEntityOffset;
                sg.v.origin=gun-Vector(0,0,24);
                sg.v.colormap=0xA096;sg.v.health=150;
                check(!vulpine::ai::carrier(&b),"friendly gun");
                sg.v.colormap=0x04FA;sg.v.health=0;
                check(!vulpine::ai::carrier(&b),"destroyed gun");
                sg.v.health=150;b.bot_has_flag=false;
                check(!vulpine::ai::carrier(&b),"non-carrier retains stock behavior");
                b.bot_has_flag=true;
                check(vulpine::ai::carrier(&b)&&b.branch_waypoint==opt.via,"known enemy SG prompts covered alternative");
                check(!vulpine::ai::carrier(&b),"no rebranch during detour");
                world.pStringBase=VULPINE_DAM_MAP;
                b.lastEnemySentryGun=nullptr;b.is_used=false;
            }
            const int direct=WaypointDistanceFromTo(i,goal,0);
            assert(opt.extra<=360 && opt.extra<=direct/3 && opt.newHits>=0 && opt.normalHits-opt.newHits>=2);
            assert(WaypointDistanceFromTo(opt.via,goal,0)+60 < direct && WaypointAvailable(opt.via,0));
            ++improved;hitA+=opt.normalHits;hitB+=opt.newHits;totalExtra+=opt.extra;
        }
    }
    std::cout<<"  Blue: "<<possible<<" start/SG pairs with 2+ exposed samples, "<<improved<<" changes, "<<hitA<<" -> "<<hitB<<" exposed samples on changed routes, "<<totalExtra<<" extra units total\n";
}
static void engineers(int cap) {
    int start=std::array<int,3>{198,439,734}[stage];
    reset(0,TFC_CLASS_ENGINEER,start);
    reset(1,TFC_CLASS_ENGINEER,start);
    auto& b=bots[0];
    auto& mate=bots[1];
    world.pStringBase=previousDamMap;
    check(vulpine::ai::sentry(&b).id<0,"no site override on B2");
    world.pStringBase=VULPINE_DAM_MAP;
    for(redShift=0;redShift<=3;redShift+=3) {
        scriptState();
        std::cout<<"  Red "<<(redShift?"fallback":"opening")<<" SG probes [near, distant, cap]";
        for(int i=0;i<num_waypoints;++i) {
            if(!(waypoints[i].flags&W_FL_TFC_SENTRY)||!WaypointAvailable(i,1)) continue;
            auto item=vulpine::ai::rateSite(i,cap);
            std::cout<<" "<<i<<"["<<item.closeViews<<","<<item.longViews<<","<<item.seesPad<<"]";
            if(item.id<0) std::cout<<"-blocked";
            else if(!vulpine::ai::route(start,i,1)) std::cout<<"-off-route";
        }
        auto site=vulpine::ai::sentry(&b);
        std::cout<<" chose "<<site.id<<std::endl;
        check(site.id>=0 && WaypointAvailable(site.id,1),"active engineer site");
        check(bool(waypoints[site.id].flags&W_FL_TFC_SENTRY_180)==(site.id!=709),"correct rotation");
        if(!redShift) check(site.id==std::array<int,3>{190,371,638}[stage],"opening tool room");
        if(stage==2 && redShift) check(vulpine::ai::rateSite(709,5).id==709 && vulpine::ai::route(start,709,1),"03 fallback remains reachable");
        mate.jobType[0]=JOB_BUILD_SENTRY;mate.job[0].waypoint=site.id;
        check(vulpine::ai::sentry(&b).id>=0 && (site.id==190?vulpine::ai::freeBay(&b)==-1:vulpine::ai::sentry(&b).id!=site.id),"reserve teammate's build site");
        edict_t held{};held.v.origin=vulpine::ai::wp(site.id);mate.sentry_edict=&held;
        mate.jobType[0]=JOB_NONE;mate.has_sentry=true;mate.sentryWaypoint=site.id;
        check(vulpine::ai::sentry(&b).id>=0 && (site.id==190?vulpine::ai::freeBay(&b)==1:vulpine::ai::sentry(&b).id!=site.id),"avoid occupied site");mate.sentry_edict=nullptr;
        mate.has_sentry=false;
        shut=true;
        check(vulpine::ai::sentry(&b).id<0,"skip obstructed placements");
        shut=false;
    }
    redShift=0;scriptState();
    vulpine::ai::recentBuilds[0]={};
    int lastSite=vulpine::ai::sentry(&b).id;
    for(int retry=0;retry<4;retry++){
        vulpine::ai::rememberBuild(&b,lastSite);
        int id=vulpine::ai::sentry(&b).id;
        check(id>=0 && id!=lastSite && vulpine::ai::route(start,id,1),"vary Red rebuild where alternatives exist");
        lastSite=id;
    }
    vulpine::ai::recentBuilds[0]={};
    b.current_team=mate.current_team=0;
    b.current_wp=mate.current_wp=stage;
    const int first=vulpine::ai::sentry(&b).id;
    check(first>=0,"Blue site one");
    mate.jobType[0]=JOB_BUILD_SENTRY;mate.job[0].waypoint=first;
    const int second=vulpine::ai::sentry(&b).id;
    check(second>=0 && first!=second,"Blue sites split");
    std::cout<<"  Blue separate sites "<<first<<" and "<<second<<std::endl;
    b.is_used=false;mate.is_used=false;
}
#include "universal.inc"
#include "attack_rates.inc"
#include "dust51.inc"
#include "copper.inc"
int UTIL_GetBotIndex(const edict_t* p){
    for(int i=0;i<32;++i)if(bots[i].is_used && bots[i].pEdict==p)return i;
    return -1;
}
static void handoffChecks(const char* file){
    using namespace vulpine::ai;
    in.close();in.clear();in.open(file,std::ios::binary);
    int len=get<int>();check(len>124 && len<128*1024*1024,"continuous map fixture");
    std::vector<unsigned char> raw(len);in.read((char*)raw.data(),len);
    lump(planes);lump(nodes);lump(leaves);lump(roots);lump(clips);lump(hulls);in.close();
    num_waypoints=0;world.pStringBase="asti_r";world.mapname=0;world.maxClients=2;
    for(auto& bot:bots)bot.is_used=false;
    vulpine::Graph g;
    check(vulpine::build(raw.data(),raw.size(),g) && VulpineInstall(std::move(g)) &&
          VulpineFlagStages() && generated.objectives.size()==3,"continuous stage graph");
    gateTime::beginMap("asti_r");pickupInfo::used=0;
    edict_t items[3]{};
    for(int i=0;i<3;++i){
        items[i].v.origin=wp(generated.objectives[i].flag);items[i].v.solid=SOLID_TRIGGER;
        pickupInfo::read(items+i,"item_tfgoal","goal_no",std::to_string(i+1).c_str());
    }
    auto& b=bots[0];auto& v=people[0].v;
    secondEnemy=&people[0];canWalk=true;flat=hole=shut=shutHull=testWall=false;
    for(int team:{0,1}){
        int home=-1;
        for(auto s:generated.starts)if(s.team==0){home=s.index;break;}
        reset(0,TFC_CLASS_MEDIC,home);b.current_team=team;v.team=team+1;
        b.f_max_speed=320;v.flags=FL_ONGROUND;v.maxspeed=320;b.last_spawn_time=1;
        VulpineSpawn(team,wp(home));
        job_struct oldGet{};
        for(int i=0;i<3;++i){
            const auto j=generated.objectives[i];
            if(i){
                const auto old=generated.objectives[i-1];
                check(VulpineRelayStage()==i-1,"relay graph installed");
                VulpineScored("unrelated");
                check(VulpineRelayStage()==i-1,"ignore unrelated manager");
                VulpineScored(sequence[i-1].signal.c_str());
                const unsigned fresh=vulpineGraphRevision;
                VulpineScored(sequence[i-1].signal.c_str());
                check(vulpineGraphRevision==fresh && VulpineRelayStage()==i && vulpine::profiles::available() &&
                      vulpine::profiles::map.defend(1-team)==j.cap,"new defense before the next flag appears");
                UpdateFlagCarrierList();
                check(!vulpine::profiles::waiting.dropped() && VulpineRelayStage()==i,"ignore the previous visible flag");
                const int from=generated.nodes[old.cap].links.front();
                for(const int cls:{TFC_CLASS_SOLDIER,TFC_CLASS_ENGINEER,TFC_CLASS_DEMOMAN,TFC_CLASS_SNIPER}){
                    reset(1,cls,from);
                    auto& defender=bots[1];
                    defender.current_team=1-team;defender.pEdict->v.team=2-team;
                    defender.f_max_speed=240;defender.pEdict->v.flags=FL_ONGROUND;
                    defender.goto_wp=from;defender.branch_waypoint=from;defender.f_pause_time=20;
                    defender.routeFailureTally=2;defender.f_navProblemStartTime=4;
                    syncLevel(&defender);
                    check(universal(&defender) && defender.branch_waypoint<0 && defender.f_pause_time==0 &&
                          !defender.routeFailureTally && defender.f_current_wp_deadline>defender.f_think_time &&
                          defender.goto_wp!=from && route(from,defender.goto_wp,1-team) &&
                          (wp(defender.goto_wp)-wp(j.cap)).Length()<=560,
                          "defenders take reachable positions at the new point without a respawn");
                    defender.is_used=false;
                }
            }
            shootFlag=items+i;
            b.bot_has_flag=false;b.f_think_time+=5;UpdateFlagCarrierList();
            check(vulpine::profiles::waiting.dropped() && vulpine::profiles::map.home[team]==j.flag,"new pickup without a respawn");
            Vector lane=inboundLane(j.cap);
            check(onApproach(j.cap,lane*104) && !onApproach(j.cap,lane*(-104)),
                  "fallback dispenser belongs on the incoming lane");
            if(i)check(assess_JobGetFlag(&b,oldGet)==PRIORITY_NONE,"discard old pickup job");
            oldGet.waypoint=j.flag;
            syncLevel(&b);b.goto_wp=-1;
            check(universal(&b) && b.goto_wp==j.flag,"an attacker goes to the respawned flag");
            v.origin=wp(j.flag);b.current_wp=j.flag;
            shootFlag->v.owner=b.pEdict;b.f_think_time+=.1f;UpdateFlagCarrierList();
            b.bot_has_flag=PlayerHasFlag(b.pEdict);
            b.routeFailureTally=3;b.f_pause_time=b.f_think_time+5;
            check(b.bot_has_flag && !vulpine::profiles::waiting.valid() && universal(&b) && b.goto_wp==j.cap &&
                  !b.routeFailureTally && !b.f_pause_time,
                  "carry toward the next scoring point");
            auto leg=WaypointRouteFromTo(j.flag,j.cap,team);
            v.origin=wp(j.flag)+Vector(53,0,0);b.current_wp=leg;b.f_think_time+=.1f;
            b.goto_wp=j.flag;
            check(universal(&b) && b.goto_wp==j.cap,"knockback must not restore pickup route");
            shootFlag->v.owner=nullptr;shootFlag->v.effects=EF_NODRAW;
            v.origin=wp(j.cap);b.current_wp=j.cap;b.f_think_time+=.1f;UpdateFlagCarrierList();
            check(!PlayerHasFlag(b.pEdict) && !vulpine::profiles::waiting.valid(),"wait for the next active flag");
            shootFlag->v.effects=0;
        }
    }
    secondEnemy=shootFlag=nullptr;world.maxClients=0;pickupInfo::used=0;
    vulpine::profiles::waiting={};vulpine::profiles::carried[0]=vulpine::profiles::carried[1]={};
    releasePaths();VulpineClear();num_waypoints=0;
    std::cout<<"Continuous pickup, cap, knockback, delayed flag, and defender retreat checks passed for both teams.\n";
}
#include "relay_checks.inc"
#include "shore.inc"
int main(int argc,char** argv){
    assert(argc>=2 && (argc<=7 || argc==9));
    load(argv[1]);
    world.pStringBase=VULPINE_DAM_MAP;
    g_engfuncs.pfnPointContents=contents;
    g_engfuncs.pfnTraceHull=trace;
    g_engfuncs.pfnEntOffsetOfPEntity=fakeOffset;
    g_engfuncs.pfnAngleVectors=face;
    g_engfuncs.pfnFindEntityByString=entity;g_engfuncs.pfnPEntityOfEntIndex=indexEntity;
    std::cout<<"Fixed geometry. Synthetic drops on neutral walkway waypoints.\n";
    if(std::getenv("VULPINE_LANES_ONLY")){releasePaths();fieldChecks();return 0;}
    if(argc==5 && std::getenv("VULPINE_COPPER_ONLY")){releasePaths();barrierChecks(argv[4]);return 0;}
    if(argc==9 && std::getenv("VULPINE_RELAY_ONLY")){releasePaths();relayChecks(argv[7],argv[8]);return 0;}
    bool suite=false;
    for(stage=0;stage<3;stage++) {
        scriptState();
        if(stage==0)shoreChecks();
        const int home=vulpine::ai::active(W_FL_TFC_FLAG),cap=vulpine::ai::active(W_FL_TFC_FLAG_GOAL);
        check(home==stage&&cap==stage+3,"stage tags");
        attackTrials(stage,home,cap);
        int offered=0,paired=0,noPost=0,peak=0;
        Counts ours,stock;
        int example=-1;
        for(int i=0;i<num_waypoints;++i) {
            auto p=waypoints[i].origin;
            if(waypoints[i].flags!=0||!WaypointAvailable(i,0)||contents(p)!=CONTENTS_EMPTY||
               (p-waypoints[cap].origin).Length()>1400||(p-waypoints[home].origin).Length()<160) continue;
            const Vector drop=p-Vector(0,0,24);
            if(contents(drop)!=CONTENTS_EMPTY) continue;
            int start=observer(drop);
            if(start<0) continue;
            ++offered;
            traceCount=0;
            auto first=vulpine::ai::choose(start,drop,home,cap,-1,false);
            peak=std::max(peak,traceCount);
            if(first.stand<0){++noPost;continue;}
            const int lane=vulpine::ai::entry(home,drop);
            const auto post=waypoints[first.stand].origin;
            assert(vulpine::ai::clear(post+Vector(0,0,26),drop+Vector(0,0,12)));
            assert(vulpine::ai::clear(post+Vector(0,0,10),drop+Vector(0,0,6)));
            assert(vulpine::ai::route(start,first.stand,1) && (post-drop).Length2D()>=140);
            ours.add(first.stand,drop,lane);
            for(int seed=0;seed<32;++seed) {
                int w=baseline(drop,(seed*num_waypoints/32+i*53)%num_waypoints);
                if(w>=0)stock.add(w,drop,lane);
            }
            const auto second=vulpine::ai::choose(start,drop,home,cap,first.stand,false);
            if(second.stand>=0){
                ++paired;
                assert((post-waypoints[second.stand].origin).Length2D()>=210);
            }
            if(first.lane>=0 && second.stand>=0 && start!=second.stand
               && (drop-waypoints[cap].origin).Length()<960 && waypoints[first.stand].script_flags==(9<<stage)) {
                auto demo=vulpine::ai::choose(start,drop,home,cap,-1,true);
                if(demo.stand>=0 && vulpine::ai::clear(waypoints[demo.stand].origin+Vector(0,0,28),drop+Vector(0,0,9))){
                    if(example<0) {
                        example=i;
                        std::cout<<"Stage "<<stage+1<<" example drop at WP "<<i<<", observer "<<start<<", posts "<<first.stand<<" and "<<second.stand<<", lane "<<first.lane<<"\n";
                    }
                    if(!suite || stage>0) {
                        if(example==i) {play(start,i,home,cap);suite=true;}
                    }
                }
            }
        }
        std::cout<<"Stage "<<stage+1<<": "<<offered<<" tested, "<<noPost<<" declined, "<<paired<<" with second angle, peak "<<peak<<" traces for first selection\n";
        for(auto m:{stock,ours})std::cout<<"  "<<(m.n>offered?"baseline":"prototype")<<" n="<<m.n<<" side cover="<<m.cover<<" entry="<<m.visible<<" height="<<m.up<<"\n";
        blueSweep(cap);
        engineers(cap);
        redShift=3;scriptState();
        check(vulpine::ai::active(W_FL_TFC_FLAG_GOAL)==cap,"fallback script preserves cap");
        redShift=0;scriptState();
        check(ours.n>0 && example>=0 && peak<=120,"at least one reproducible scenario per stage");
    }
    movementTests();
    objectiveTests();
    sniperTests();
    timingTests();
    maintenanceTests();
    vulpineStageTests();
    cannonChecks();
    releasePaths();
    if(argc>=3 && std::strcmp(argv[2],"-"))stockChecks(argv[2]);
    if(argc>=4 && std::strcmp(argv[3],"-"))dustChecks(argv[3]);
    fieldChecks();
    if(argc>=5)barrierChecks(argv[4]);
    if(argc>=6)handoffChecks(argv[5]);
    if(argc>=7)barrierChecks(argv[6],true);
    if(argc==9)relayChecks(argv[7],argv[8]);
    std::cout<<"Passed "<<regressions<<" regression checks.\n";
    return 0;
}
