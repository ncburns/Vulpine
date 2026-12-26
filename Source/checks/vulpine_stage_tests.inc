// Modified for Vulpine on 2026-12-19.
// SPDX-License-Identifier: GPL-2.0-or-later
// Synthetic player, inventory and clock, real hulls.
static int fakeIndex(const edict_t* e){return e==&other?2:1;}
int PlayerArmorPercent(const edict_t* e){return int(e->v.armorvalue);}
int UTIL_GetTeam(const edict_t* e){return e->v.team-1;}
static int costume=-1;
int UTIL_GetTeamColor(edict_t*){return costume;}
static void vulpineStageTests(){
    using namespace vulpine::ai;
    world.pStringBase=VULPINE_DAM_MAP "\0models/sentry3.mdl";
    g_engfuncs.pfnIndexOfEdict=fakeIndex;
    auto& b=bots[0];auto& m=state[0];
    auto setup=[&](int cls,int i,int team){
        reset(0,cls,i);b.current_team=team;
        b.pEdict->v.team=team+1;b.pEdict->v.flags=FL_ONGROUND;
        b.pEdict->v.armorvalue=140;b.f_max_speed=260;
        for(int n=1;n<5;++n)bots[n].is_used=false;
        gpGlobals->maxClients=0;other=edict_t{};other.v.health=80;other.v.team=team+1;
        other.v.origin=wp(i);other.v.armorvalue=32;
        shootFlag=gunEnt=rocketEnt=pipeEnt=hit=nullptr;
        shut=hole=shutHull=false;pipes=0;command.clear();
        m=Move{};m.stage=stage;m.team=team;m.player=b.pEdict;m.last=b.f_think_time;
        packs[0]=Pack{};waves[0]=Wave{};condition[0]=Condition{};
        builds[0]=Builder{};supply[0]=Supply{};traps[0]=Trap{};hops[0]=Hop{};
        lastDrop=Report{};canWalk=true;
    };
    redShift=0;
    door=edict_t{};
    int handoffs=0,arcCount=0;
    for(stage=0;stage<3;stage++){
        scriptState();
        int room=std::array<int,3>{190,371,638}[stage],post=std::array<int,3>{198,439,734}[stage];
        int spawn=std::array<int,3>{134,377,663}[stage],bagID=std::array<int,3>{9,15,21}[stage];
        check(route(spawn,room,1),"gate path across active graph");
        if(stage==2){
            check(WaypointRouteFromTo(629,638,1)==638,"no forced trip to bag 21");
        }else{
            int foot=stage?360:171;setup(TFC_CLASS_ENGINEER,foot,1);
            check(roomLadder(&b,room) && b.f_move_speed+b.f_side_speed!=0,"ladder alignment");
            b.pEdict->v.movetype=MOVETYPE_FLY;b.pEdict->v.origin=wp(foot+1);
            check(roomLadder(&b,room)&&(b.pEdict->v.button&IN_FORWARD) && look.z>b.pEdict->v.origin.z+70,"climb to deck");
            b.pEdict->v.origin=wp(foot+2);
            check(roomLadder(&b,room)&&b.current_wp==foot+2,"ladder dismount");
        }
        for(int cls:{TFC_CLASS_ENGINEER,TFC_CLASS_SNIPER}){
            int start=std::array<int,3>{46,165,430}[stage];setup(cls,start,0);
            auto& v=b.pEdict->v;b.mission=ROLE_ATTACKER;
            flag=edict_t{};flag.v.impulse=300+stage;flag.v.origin=wp(stage);
            job_struct pickup{};pickup.waypoint=stage;pickup.object=&flag;pickup.origin=flag.v.origin;
            check(assess_JobGetFlag(&b,pickup)==PRIORITY_NONE&&
                assess_JobPickUpFlag(&b,pickup)==PRIORITY_NONE,"support stays off home flag");
            int goal=cls==TFC_CLASS_SNIPER?899+2*stage:std::array<int,3>{869,873,877}[stage];
            check(route(start,goal,0),"support destination connected");
            int at=start;
            while(at!=goal){
                int step=WaypointRouteFromTo(at,goal,0);
                check(indexOK(step)&&step!=stage&&step!=at,"support does not path through flag");
                at=step;
            }
            b.bot_has_flag=true;
            check(!support(&b),"accidental carrier keeps capture priority");
            b.bot_has_flag=false;
            if(cls==TFC_CLASS_SNIPER){
                v.origin=wp(goal);b.current_wp=goal;
                b.jobType[0]=JOB_SNIPE;b.job[0].waypoint=goal;b.job[0].phase=3;
                b.current_weapon.iId=TF_WEAPON_SNIPERRIFLE;
                check(sweepLane(&b),"scan from the firing lane");
                auto a=look;b.f_think_time+=1.7f;
                check(sweepLane(&b)&&(a-look).Length()>100,"sweep changes direction");
                b.enemy.ptr=&other;check(!sweepLane(&b),"retain acquired target");
            }
        }
        setup(TFC_CLASS_ENGINEER,room,1);
        auto& v=b.pEdict->v;
        world.pStringBase=VULPINE_DAM_MAP "\0models/sentry3.mdl";
        edict_t gun{};gun.v.health=gun.v.max_health=170;gun.v.model=damEntityOffset;
        gun.v.origin=wp(room)+(wp(WaypointFindNearestAiming(wp(room)))-wp(room)).Normalize()*64;
        if(room==638)gun.v.origin=station(room,0,spillwayAim())+spillwayAim()*64;
        b.has_sentry=true;b.sentry_edict=&gun;b.sentryWaypoint=room;
        weapon_defs[TF_WEAPON_SPANNER].iAmmo1=3;b.m_rgAmmo[3]=187;
        observeWave(&b);
        check(!needsMetal(&b),"do not leave at start of wave");
        b.f_think_time+=2.7f;
        check(needsMetal(&b)&&upkeep(&b)&&b.jobType[0]==JOB_GET_AMMO,"lull triggers partial-stock refill");
        check(b.job[0].waypoint==bagID,"choose nearby tool room metal");
        b.m_rgAmmo[3]=193;b.f_think_time+=.2f;observeWave(&b);
        job_struct svc{};svc.object=&gun; check(!needsMetal(&b)&&servicePriority(&b,svc)>755,"any real fill sends engineer back");
        b.f_think_time+=6;observeWave(&b);
        check(needsMetal(&b),"later wave can restock");
        b.enemy.ptr=&other;b.enemy.f_lastSeen=b.f_think_time;b.enemy.f_seenDistance=550;observeWave(&b);
        check(!needsMetal(&b),"enemy wave cancels optional refill");
        b.enemy.ptr=nullptr;b.f_support_request_time=b.f_think_time+5;b.support_requester_index=2;
        job_struct help{};help.player=&other;help.f_bufferedTime=b.f_think_time;
        // A quiet owner can help within wrench reach of the post. A
        // call across the yard no longer pulls the owner off the gun.
        const Vector original=v.origin;
        other.v.origin=gun.v.origin+Vector(210,0,0);
        check(assess_JobBuffAlly(&b,help)==PRIORITY_NONE,"stay posted on distant call");
        v.origin=gun.v.origin+Vector(44,0,0);
        other.v.origin=v.origin+Vector(0,40,0);
        check(assess_JobBuffAlly(&b,help)==785,"nearby human call over normal upkeep");
        gun.v.health-=4;observeWave(&b);
        check(assess_JobBuffAlly(&b,help)==PRIORITY_NONE && urgentRepair(&b),"gun damage before optional armor");
        v.origin=original;gun.v.health=170;
        auto rear=rearOfGun(&b,gun.v.origin);
        check(DotProduct(rear,room==638?spillwayAim()*(-1.f):(wp(room)-gun.v.origin).Normalize())>.98f,"gate gun rear");
        v.origin=gun.v.origin+rear*42;b.f_move_speed=b.f_side_speed=0;
        check(repairStep(&b,gun.v.origin)&&!b.f_side_speed&&!b.f_move_speed,"stay behind gun");
        hole=true;check(!repairStep(&b,gun.v.origin),"unsafe rear rejected");hole=false;
        setup(TFC_CLASS_MEDIC,room,1);
        b.f_support_request_time=12;b.support_requester_index=2;help.f_bufferedTime=10;
        check(assess_JobBuffAlly(&b,help)==785,"Medic answers nearby player");
        other.v.team=1;check(assess_JobBuffAlly(&b,help)==PRIORITY_NONE,"ignore enemy calls");
        other.v.team=2;other.v.origin.x+=610;
        check(assess_JobBuffAlly(&b,help)==PRIORITY_NONE,"bound support pursuit");
        setup(TFC_CLASS_HWGUY,post,1);
        b.enemy.ptr=&other;other.v.origin.x+=1200;
        check(closeInstead(&b),"do not spin up across map");
        other.v.origin.x-=870;check(!closeInstead(&b),"close fight");
        other.v.origin.x+=420;b.f_injured_time=10;
        check(!closeInstead(&b),"return fire in midrange");
        setup(TFC_CLASS_DEMOMAN,post,1);
        for(int k=0;k<pipeLimit;k++){
            Vector target=wp(stage+3)-Vector(0,0,30);
            auto x=capSlot(target,frontOfCap(stage),k);
            float ahead=DotProduct(x-target,frontOfCap(stage));
            if(k<4)check((x-target).Length2D()<24,"four on the pad");
            else check(ahead>96 && ahead<=122 && floorAt(&b,x+Vector(0,0,35)),"four on supported approach");
            check(padBand(x-target,frontOfCap(stage))==k/4,"separate budgets");
            edict_t test{};pipeEnt=&test;test.v.owner=b.pEdict;test.v.origin=x;
            int mask=0;
            check(pipeLayout(&b,target,frontOfCap(stage),8,mask,true)==1&&mask==(1<<k),"live cap slot recognized");
            pipeEnt=nullptr;
        }
        const int seen=std::array<int,3>{188,243,512}[stage];
        const int drop=std::array<int,3>{90,244,478}[stage];
        setup(TFC_CLASS_DEMOMAN,seen,1);
        flag=edict_t{};flag.v.impulse=300+stage;flag.v.origin=wp(drop)-Vector(0,0,24);
        shootFlag=&flag;forwardDir=(flag.v.origin-v.origin-v.view_ofs).Normalize();
        lastDrop={&flag,flag.v.origin,b.f_think_time,flag.serialnumber};
        followFlag(&b);
        check(b.jobType[0]==JOB_DEFEND_FLAG && valid(&b,b.job[0]),"prompt visible or reported drop");
        int postID=b.job[0].waypoint;
        check((wp(postID)-flag.v.origin).Length2D()>=190,"pipe at a distance");
        flag.v.owner=&other;b.f_think_time+=.2f;followFlag(&b);
        check(!valid(&b,b.job[0]),"pickup retires old post");
        flag.v.owner=nullptr;
        bool changed=false;
        for(int i=30;i<num_waypoints && !changed;i++){
            if(!normal(i) || !WaypointAvailable(i,1) || (wp(i)-wp(drop)).Length()>585 ||
               (wp(i)-wp(drop)).Length()<98)continue;
            flag.v.origin=wp(i)-Vector(0,0,24);
            b.f_think_time+=.2f;lastDrop={&flag,flag.v.origin,b.f_think_time,flag.serialnumber};
            followFlag(&b);
            changed=valid(&b,b.job[0]) && (b.job[0].origin-flag.v.origin).Length()<2;
        }
        check(changed,"reassign buffered job at next flag drop");
        b.current_wp=b.job[0].waypoint;v.origin=wp(b.current_wp);
        v.flags|=FL_DUCKING;v.origin.z-=18;v.view_ofs.z=12;
        b.current_weapon.iId=TF_WEAPON_PL;b.current_weapon.iClip=4;
        edict_t old{};old.v.owner=b.pEdict;old.v.origin=v.origin+Vector(800,800,0);
        pipeEnt=&old;pipes=8;gpGlobals->maxClients=1;other.v.origin=old.v.origin;
        check(!retireOld(&b,traps[0]),"ally protects stale pipes from recycle");
        gpGlobals->maxClients=0;
        check(lay(&b,flag.v.origin,wp(drop),8,&flag)&&command=="detpipe","release stale pipe budget");
        pipes=0;pipeEnt=nullptr;shootFlag=nullptr;b.f_think_time+=.5f;
        if((v.origin-flag.v.origin).Length2D()<flagMinimum)
            v.origin=flag.v.origin+Vector(firstFlagRange,0,0);
        check(lay(&b,flag.v.origin,wp(drop),8,&flag)&&(v.button&IN_DUCK),"crouch to relay trap");
        for(auto x:attacks)if(x.stage==stage){
            setup(TFC_CLASS_SOLDIER,x.from,0);
            check(arcClear(&b,wp(x.from),wp(x.to),x.peak),"nominal attack hull arc");
            ++arcCount;
        }
#include "vulpine_class_tactics.inc"
#include "vulpine_pads.inc"
#include "vulpine_hops.inc"
#include "vulpine_gate_builds.inc"
#include "bays.inc"
#include "runs.inc"
#include "routes53.inc"
#include "push53.inc"
        {int home=stage,cap=stage+3;
#include "det53.inc"
#include "launch53.inc"
#include "pickup54.inc"
        }
#include "positions53.inc"
#include "boost52.inc"
#include "focus57.inc"
#include "range51.inc"
        int local=0;
        for(auto ex:exits)if(ex.stage==stage){
            setup(TFC_CLASS_SOLDIER,ex.from,1);
            b.current_weapon.iId=TF_WEAPON_RPG;b.current_weapon.iClip=4;
            planJump(&b,m);
            check(jumpRun(&b,m)&&m.mode==Air,"rollout jump");
            v.flags=0;v.button=0;b.f_think_time+=.02f;
            check(jumpRun(&b,m)&&m.shot,"rollout shot");
            v.flags=FL_ONGROUND;v.button=0;v.origin=wp(ex.to);b.f_think_time+=.72f;
            auto vec=v.origin-wp(ex.from);vec.z=0;v.velocity=vec.Normalize()*315;
            check(!jumpRun(&b,m)&&m.rolledUntil>b.f_think_time,"carry momentum into landing");
            if(hop(&b,true,800,10)){
                check(v.button&IN_JUMP,"next jump on first ground tick");local++;handoffs++;
            }
        }
        check(local>=1,"at least one supported direct hop per stage");
        std::cout<<"Stage "<<stage+1<<" new role checks, drop retarget and supported exits passed. Direct hops at 315 units/s "<<local<<".\n";
    }
    std::cout<<arcCount<<" static attack arcs. "<<handoffs<<" of 8 nominal rollout landings clear at the chosen test velocity.\n";
}
