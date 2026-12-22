// Modified for FoXBot FG5.8 Universal on 2026-12-19. See the accompanying change notes.
// Modified for FoXBot FG5.7 Universal on 2026-12-19. See the accompanying change notes.
// Modified for FoXBot FG5.4 Universal on 2026-12-19. See the accompanying change notes.
// SPDX-License-Identifier: GPL-2.0-or-later
// Stock A/D and B3. Exercise one defender with no partner, on real geometry.
{
    for(int j=1;j<32;j++)bots[j].is_used=false;
    packEnt=nullptr;lastDrop={};fg5::carried[0]={};pipeEnt=series=nullptr;
    int from=enabled()?approachPad(cap):std::array<int,3>{78,293,237}[stage];
    auto& motion=state[0];auto& pack=packs[0];auto& guard=traps[0];
    auto prep=[&](){
        reset(0,TFC_CLASS_DEMOMAN,from);b.pEdict->v.flags=FL_ONGROUND;b.pEdict->v.team=2;
        b.detpack=2;b.current_weapon.iId=TF_WEAPON_PL;b.current_weapon.iClip=6;b.f_max_speed=280;
        pack={};motion={};motion.player=b.pEdict;motion.team=1;motion.last=b.f_think_time;
        motion.stage=enabled()?stage:-1;command.clear();guard={};watch[0]={};lives[0]={};
        lives[0].key=fg5::map.serial;lives[0].graph=fgGraph;lives[0].cls=TFC_CLASS_DEMOMAN;
    };
    prep();
    {
        int entry=enabled()?std::array<int,3>{198,439,734}[stage]:std::array<int,3>{30,106,202}[stage];
        reset(0,TFC_CLASS_DEMOMAN,entry);b.current_team=1;
        int phase=stage;bool hatchMap=false;
#include "opening_pack.inc"
        prep();
    }
    edict_t testFlag{};testFlag.v.origin=wp(cap)-Vector(0,0,24);testFlag.v.impulse=stage+300;
    if(enabled()){
        b.jobType[0]=JOB_DEFEND_FLAG;
        auto& work=b.job[0];work.origin=testFlag.v.origin;work.waypoint=from;work.object=&testFlag;
        work.f_bufferedTime=b.f_think_time;
    }else{
        fg5::remember(&testFlag,0);check(fg5::defenseItem(&b,&testFlag),"recognized drop");
        auto& post=watch[0];post.live=true;post.key=fg5::map.serial;post.team=1;
        post.flag=&testFlag;post.player=b.pEdict;post.last=b.f_think_time;post.spawn=b.last_spawn_time;
    }
    guard.player=b.pEdict;guard.flag=&testFlag;guard.drop=true;guard.base=testFlag.v.origin;
    guard.refreshed=b.f_think_time;guard.spawn=b.last_spawn_time;
    planPack(&b,motion);check(motion.mode==Free,"finish the flag ring before long fuse");
    {
        edict_t settled[3]{};
        series=settled;seriesN=pipes=3;
        for(int k=0;k<3;++k){
            auto& part=settled[k].v;
            part.origin=guard.base+Vector(float((k-1)*18),18,0);
            part.owner=b.pEdict;part.flags=FL_ONGROUND;
        }
        Pack trial{};
        check(longTarget(&b,trial) && trial.flag==&testFlag,"three settled pipes permit a 50-second detpack");
        series=nullptr;seriesN=pipes=0;
    }
    guard.full=true;b.f_think_time+=.51f;
    bool oldMap=enabled();
    if(oldMap)drive(&b);else universal(&b);
    std::cout<<"Solo "<<(oldMap?"B3":"Dust")<<" long pack "<<stage+1<<" from "<<from
             <<" at "<<pack.node<<" cover "<<pack.cover<<" via "<<(wp(from)-wp(cap)).Length()<<std::endl;
    check(motion.mode==Plant && pack.flag==&testFlag && pack.cover>=0 &&
          (pack.point-testFlag.v.origin).Length2D()<115,"solo flag pack with escape route");
    auto plant=[&](){
        b.pEdict->v.origin=pack.point;b.current_wp=pack.node;
        b.f_think_time+=.1f;packRun(&b,motion);b.f_think_time+=.21f;
        const bool retry=pack.declined%2;
        check(packRun(&b,motion) && motion.held==4 &&
              (retry?command=="+det50":(command=="detstart" && cmdArg=="50")),
              "solo 50s fuse including alternate after a failed attempt");
    };
    plant();
    b.f_think_time+=4.5f;
    check(!packRun(&b,motion) && !pack.armed && motion.mode==Free && command=="detstop",
          "no live pack, no imaginary fuse");
    check(pack.next>b.f_think_time && pack.next<b.f_think_time+4,"reject cooldown");
    b.f_think_time=pack.next+.01f;guard.refreshed=b.f_think_time;watch[0].last=b.f_think_time;
    planPack(&b,motion);check(motion.mode==Plant,"retry when still available");
    plant();
    edict_t live{};live.v.origin=pack.point-Vector(0,0,33);live.v.owner=b.pEdict;
    packEnt=&live;b.f_think_time+=3.5f;b.detpack=0;
    check(!packRun(&b,motion) && pack.armed && pack.live==&live && command=="detstop","confirmed pack");
#include "cover58.inc"
    ++live.serialnumber;planPack(&b,motion);check(!pack.armed,"disarmed or reused slot");
    packEnt=nullptr;fg5::carried[0]={};prep();
    b.detpack=0;planPack(&b,motion);check(motion.mode==Free,"no inventory");
    b.detpack=2;planPack(&b,motion);
    check(motion.mode==Plant && !pack.flag && pack.cover>=0,"cap approach fallback");
    prep();b.detpack=-1;
    planPack(&b,motion);check(motion.mode==Plant,"no inventory update yet");
    plant();check(!pack.armed,"pending is not confirmed");
    b.f_think_time+=4.6f;
    check(!packRun(&b,motion) && !pack.armed,"unconfirmed request ends");
    b.f_think_time+=4.f;planPack(&b,motion);
    check(motion.mode==Free,"no command loop while inventory unknown");
    b.detpack=2;planPack(&b,motion);
    check(motion.mode==Plant,"HUD can enable new request after supply");
    pack={};motion={};guard={};watch[0]={};command.clear();lives[0]={};
}
