// SPDX-License-Identifier: GPL-2.0-or-later
// Map hull and decision checks. Does not emulate explosions or player physics.
#include <sys/stat.h>
#include <unistd.h>
#define main previousMain
#include "replay.cpp"
#undef main
using namespace vulpine::ai;
void scene(const char* file,bool dust){
    in.open(file,std::ios::binary);num_waypoints=get<int>();assert(num_waypoints>0 && num_waypoints<=MAX_WAYPOINTS);
    for(int i=0;i<num_waypoints;i++)waypoints[i]=get<WAYPOINT>();
    loadEdges();lump(planes);lump(nodes);lump(leaves);lump(roots);lump(clips);lump(hulls);authoredRooms(false);in.close();
    world.pStringBase=dust?"dustbowl":"floodgate_b4";world.mapname=0;
    g_engfuncs.pfnAlertMessage=quiet;g_engfuncs.pfnRandomLong=seed;
    g_engfuncs.pfnPointContents=contents;g_engfuncs.pfnTraceHull=trace;
    g_engfuncs.pfnEntOffsetOfPEntity=fakeOffset;g_engfuncs.pfnAngleVectors=face;
    g_engfuncs.pfnFindEntityByString=entity;g_engfuncs.pfnPEntityOfEntIndex=indexEntity;
    WaypointRouteInit();RoleStatus[0]=90;RoleStatus[1]=15;max_teams=2;world.maxClients=0;
    gateTime::beginMap(world.pStringBase);canWalk=true;world.frametime=.025;
}
static void make(int slot,int cls,int id,int team){
    reset(slot,cls,id);auto& b=bots[slot];b.current_team=team;b.pEdict->v.team=team+1;
    b.pEdict->v.flags=FL_ONGROUND;b.pEdict->v.armorvalue=100;b.pEdict->v.maxspeed=280;b.f_max_speed=400;b.branch_waypoint=-1;
}
static void rangeTests(int cap,int hp,int at){
 make(0,6,at,1);auto& b=bots[0];make(1,5,hp,0);auto p=bots[1].pEdict;
 b.enemy.ptr=p;b.enemy.f_lastSeen=10;b.enemy.seenWithFlag=true;b.enemy.lastLocation=wp(hp);
 p->v.origin=wp(hp);p->v.velocity=Vector(220,30,0);b.pEdict->v.origin=wp(hp)-Vector(200,0,0);
 lastRunner[0]=TraceRunner{};chaseCorner(&b);b.enemy.ptr=nullptr;b.f_think_time=10.3f;
 auto &c=lastRunner[0];bool a=chaseValid(&b,c,10.5f);bool actual=chaseCorner(&b);int j=b.goto_wp;
 bool x=!chaseValid(&b,c,13);p->v.health=0;bool died=!chaseValid(&b,c,10.5f);p->v.health=100;
 assert(a && actual && indexOK(j) && x && died);
 printf("pursuit cap %d memory %d acted %d to %d timeout %d death %d\n",cap,a,actual,j,x,died);
}
int main(int argc,char**argv){
 setvbuf(stdout,nullptr,_IOLBF,0);
 assert(argc>=3);
 bool dust=!strcmp(argv[2],"dustbowl");scene(argv[1],dust);
 world.pStringBase=argv[2];gateTime::beginMap(argv[2]);
 if(!dust && strcmp(argv[2],"floodgate_b4")){
    unsigned n=0;
    for(int st=0;st<8;st++){
        mask(1<<st);vulpine::profiles::available();
        const auto& m=vulpine::profiles::map;
        printf("AUTO %s %d profile %d attack %d home %d goal %d",argv[2],st,m.kind,m.attacker,m.home[0],m.goal[0]);
        int origin=m.home[0],cap=m.goal[0];bool eligible=assistGame();
        printf(" allowed %d",eligible);
        if(indexOK(origin)&&indexOK(cap)){
            make(0,4,origin,0);Launch x;
            bool ok=launchSite(bots,origin,cap,x);
            printf(" geometry %d count %d",ok,ok?x.count:0);
            if(ok){
               assert(x.preset==-1 && launchProtected(bots,x));
               assert(x.count==2||x.count==3);
               ++n;
            }
        }
        puts("");
    }
    printf("AUTO total %u\n",n);return 0;
 }
 
 for(int st=0;st<3;st++){
  mask(1<<st);if(dust)blue_av[7]=st==2;
  gateTime::start(st,90);gateTime::clock.opening=-1;gateTime::clock.pendingUntil=-1;vulpine::profiles::available();
  int home=vulpine::profiles::map.home[0],cap=vulpine::profiles::map.goal[0];
  printf("Stage %d %d->%d\n",st,home,cap);
  if(std::getenv("VULPINE_ATTACK_TRIALS")){attackTrials(st,home,cap);continue;}
  if(!dust && st==1){
    edict_t rotor{};rotor.v.solid=SOLID_TRIGGER;rotor.v.dmg=20000;
    rotor.v.absmin=Vector(1406,-852,-1388);rotor.v.absmax=Vector(2214,-44,-1332);
    auto* saved=hurtEnt;hurtEnt=&rotor;overheadScan={};
    make(0,TFC_CLASS_SCOUT,245,0);
    Vector a(1830,-880,-1390),z(1830,-859,-1438);
    assert(!rotorZone(bots,a) && !rotorZone(bots,z) && rotorSpan(bots,a,z));
    assert(!arcClear(bots,{2496,-880,-1624},wp(cap),337,{-11,-155,0}));
    assert(!rotorSpan(bots,{1810,-950,-1464},{1810,-832,-1464}));
    hurtEnt=saved;overheadScan={};
    puts("Turbines rejected a clipped descent between samples and allowed the walking lane");
  }
  // An actual trigger is required. Check both buffered jobs even if
  // a committed action would otherwise skip job reassessment.
  {
   for(auto& it:bots)it.is_used=false;
   make(0,TFC_CLASS_MEDIC,home,0);
   auto& runner=bots[0];
   flat=true;
   edict_t flag{};flag.v.origin=wp(home);flag.v.solid=SOLID_TRIGGER;
   observeStand(&flag,home,10);
   runner.currentJob=0;runner.goto_wp=home;
   runner.jobType[0]=JOB_GET_FLAG;runner.jobType[1]=JOB_PICKUP_FLAG;
   for(int j:{0,1}){
     runner.job[j].object=&flag;runner.job[j].origin=wp(home);
     runner.job[j].waypoint=home;
     assert(flagJobCurrent(&runner,runner.job[j],runner.jobType[j]));
   }
   flag.v.owner=&other;cancelOldPickups(&runner);
   assert(runner.jobType[0]==JOB_NONE && runner.jobType[1]==JOB_NONE && runner.goto_wp!=home);
   flag.v.owner=nullptr;flag.v.effects=EF_NODRAW;
   assert(!recoveryOwner(&runner));flag.v.effects=0;
   flag.serialnumber++;assert(!recoveryOwner(&runner));
   // Stale move orders can survive the pickup job itself.
   runner.currentJob=-1;runner.goto_wp=runner.branch_waypoint=home;
   runner.jobType[1]=JOB_ROAM;runner.job[1].waypoint=home;
   cancelOldPickups(&runner);
   assert(runner.goto_wp==cap && runner.branch_waypoint==-1 && runner.job[1].waypoint==cap);
   duty={};flat=false;
   if(!dust && st==2){
      assert(route(401,437,0) && route(401,home,0));
      assert(WaypointRouteFromTo(406,437,0)==441 && WaypointRouteFromTo(407,445,0)==445);
      for(int at:{401,406,407,441,444,445}){
          int p=at;
          for(int j=0;j<12 && p!=437;j++){
              assert(p!=home && p!=408);
              p=WaypointRouteFromTo(p,437,0);assert(indexOK(p));
          }
          assert(p==437);
      }
      assert(safePickupLeg(&runner,wp(406),wp(441)) && safePickupLeg(&runner,wp(407),wp(445)));
      puts("Both dry routes bypass the Spillway cage and genuine flag access remains");
   }
  }
  // Both teams rely on the physical gate, even across an opening-time
  // script revision. Test a solid lift, a sliding door and an edict reuse.
  {
   make(0,1,home,0);
   edict_t brush{};brush.v.absmin=Vector(-8,-160,0);brush.v.absmax=Vector(8,160,232);
   brush.v.solid=SOLID_BSP;
   assembly=GateGroup{};assembly.level=gateTime::level;assembly.graph=vulpineGraphRevision;
   assembly.count=1;assembly.home=home;assembly.release=10;
   assembly.doors[0]={&brush,0,brush.v.absmin,brush.v.absmax,Vector(1,0,0)};
   // A moving Blue Sniper has priority over a teammate in the gate lane.
   // Check a bot and a human, blocked shoulders and immediate gate release.
   {
    const bool oldFlat=flat;
    const auto idx=g_engfuncs.pfnPEntityOfEntIndex;
    const int oldCount=world.maxClients;
    world.maxClients=2;flat=true;
    g_engfuncs.pfnPEntityOfEntIndex=[](int i)->edict_t*{return &people[i-1];};
    make(1,TFC_CLASS_SNIPER,home,0);
    auto& a=bots[0];auto& v=a.pEdict->v;auto& sn=people[1].v;
    v.origin=Vector(-400,0,36);v.v_angle=Vector(0,0,0);v.solid=SOLID_SLIDEBOX;
    sn.origin=Vector(-510,0,36);sn.velocity=Vector(260,0,0);sn.solid=SOLID_SLIDEBOX;
    assert(blueQueueOrder(&bots[1])==1 && queueDepth(0)>=400);
    for(int k=0;k<16;++k)assert(std::fabs(queueOffset(k))>=96);
    assert(stageAway(&a) && std::fabs(a.f_side_speed)>30);
    for(int who:{FL_CLIENT,FL_FAKECLIENT}){
       gateSteps[0]={};sn.flags=FL_ONGROUND|who;
       assert(yieldToGateSniper(&a) && std::fabs(a.f_side_speed)>150);
       assert(!yieldToGateSniper(&bots[1]));
    }
    gateSteps[0]={};shutHull=true;
    assert(!yieldToGateSniper(&a));shutHull=false;
    sn.team=2;assert(!yieldToGateSniper(&a));sn.team=1;
    sn.origin.z+=100;assert(!yieldToGateSniper(&a));sn.origin.z-=100;
    assert(yieldToGateSniper(&a));
    brush.v.solid=SOLID_NOT;
    assert(!stageAway(&a) && !yieldToGateSniper(&a));
    brush.v.solid=SOLID_BSP;
    gateSteps[0]={};flat=oldFlat;world.maxClients=oldCount;
    g_engfuncs.pfnPEntityOfEntIndex=idx;bots[1].is_used=false;
    make(0,1,home,0);
    puts("Blue waits off center, yields on safe ground and releases with the gate.");
   }
   assert(assembling(bots));brush.v.velocity.z=250;brush.v.absmin.z=120;brush.v.absmax.z+=120;
   --assembly.graph;readGates(bots);assert(assembling(bots));
   brush.v.velocity.z=0;brush.v.absmin.z=242;brush.v.absmax.z=474;
   assert(!assembling(bots) && !stageAway(bots));
   brush.v.absmin=Vector(-8,160,0);brush.v.absmax=Vector(8,480,232);assert(!assembling(bots));
   brush.v.absmin=assembly.doors[0].low;brush.v.absmax=assembly.doors[0].high;
   ++brush.serialnumber;assert(!assembling(bots));
   assembly=GateGroup{};
   make(0,6,cap,1);coverSlot[0]={};
   Vector sight=guardView(bots,cap,home)-wp(cap),incoming=wp(home)-wp(cap);
   assert(sight.x*incoming.x+sight.y*incoming.y>0);
   printf("gate lift + slide, script refresh, Heavy facing %d passed\n",cap);
  }
  {
   make(0,TFC_CLASS_DEMOMAN,cap,1);auto& d=bots[0];Placement post{};
   for(float t:{1.2f,1.8f,2.25f,4.16f}){
    d.f_think_time=t;d.pEdict->v.button=IN_JUMP;
    holdPost(&d,post,wp(home));
    assert((d.pEdict->v.button&(IN_JUMP|IN_DUCK))==IN_DUCK && d.f_duck_time>t);
    d.pEdict->v.button=IN_JUMP;duckInCover(&d);assert((d.pEdict->v.button&(IN_JUMP|IN_DUCK))==IN_DUCK);
   }
   d.pEdict->v.movetype=MOVETYPE_FLY;d.pEdict->v.button=0;duckInCover(&d);assert(!d.pEdict->v.button);
   const auto saved=world.pStringBase;
   world.pStringBase=dust?"dustbowl\0models/sentry3.mdl":"floodgate_b4\0models/sentry3.mdl";
   int id=dust?(st==0?496:st==1?95:538):(st==0?197:st==1?423:616);
   make(0,TFC_CLASS_ENGINEER,id,1);auto& owner=bots[0];edict_t gun{};
   gun.v.model=dust?9:13;gun.v.health=gun.v.max_health=180;gun.v.origin=wp(id);
   owner.has_sentry=true;owner.sentryWaypoint=id;owner.sentry_edict=&gun;
   assert(canPad(&owner));gun.v.health=155;assert(!canPad(&owner));gun.v.health=180;
   PadWatch a{};a.eng=owner.pEdict;a.cap=cap;job_struct build{};
   bool plan=padSpot(&owner,build,a,true);
   assert(plan && padRoom(&owner,a.stand,build.origin));
   printf("cap owner %d planned %d via %d site %.0f %.0f %.0f exit %d\n",id,plan,build.waypoint,build.origin.x,build.origin.y,build.origin.z,plan&&padRoom(&owner,a.stand,build.origin));
   if(!dust){
    // Measure the facing and real build request on the current BSP.
    const Vector center=st==0?Vector(-1188,2416,-1654):st==1?Vector(1810,-832,-1458):Vector(0,1632,10);
    const Vector front(0,st==0?1.f:-1.f,0);
    auto& v=owner.pEdict->v;
    auto old=pads[0];const auto savedForward=forwardDir;
    const auto savedCmd=command,savedArg=cmdArg;
    std::fill_n(owner.m_rgAmmo,MAX_AMMO_SLOTS,200);assert(metal(&owner)>=100);
    for(int i=0;i<6;++i){
     auto& test=pads[0];test={};test.eng=owner.pEdict;test.cap=cap;test.attempt=i;
     job_struct j{};j.f_bufferedTime=owner.f_think_time;
     v.origin=wp(id);
     assert(padSpot(&owner,j,test,true) && test.attempt==i);
     const auto offset=test.stand-center;
     assert(DotProduct(offset,front)<=-64 && std::fabs(offset.x)<=24 && std::fabs(offset.y)<=72);
     assert((j.origin-center).Length2D()<28 && std::fabs(offset.z)<1 && padRoom(&owner,test.stand,j.origin));
     assert((j.origin-test.stand-front*64).Length()<1);
     v.origin=test.stand;v.velocity=Vector(0,0,0);
     owner.current_wp=j.waypoint;
     command.clear();forwardDir=-front;
     assert(placePad(&owner,j)==JOB_UNDERWAY && j.phase==0 && command.empty());
     forwardDir=front;v.velocity=front*60;
     assert(placePad(&owner,j)==JOB_UNDERWAY && j.phase==0 && command.empty());
     v.velocity=front*6; // Residual slide while turning into the build line.
     assert(placePad(&owner,j)==JOB_UNDERWAY && j.phase==0 && command.empty());
     v.velocity=Vector(0,0,0);
     assert(placePad(&owner,j)==JOB_UNDERWAY && command=="build" && cmdArg=="1" && j.phase==1);
     owner.current_wp=id;
    }
    printf("Rear stance, forward heading, braking and build 1 verified for all six positions on pad %d\n",st+1);
    command=savedCmd;cmdArg=savedArg;forwardDir=savedForward;pads[0]=old;receipts[0]={};
   }
   world.pStringBase=saved;
  }
  if(dust && st==2){
    make(0,TFC_CLASS_ENGINEER,392,0);auto& owner=bots[0];
    assert(WaypointFindNearestAiming(wp(392))==393);
    Vector dir=sentryLine(&owner,392,wp(393)-wp(392));dir.z=0;
    assert(!turnSentry(&owner,392) && dir.x<0 && dir.y<0);
    assert(turnSentry(&owner,365));
    owner.current_team=1;assert(turnSentry(&owner,392));
    puts("Dustbowl final Blue corner faces the Red approach, other turns preserved");
  }
  if(dust && st==1){
   world.pStringBase="dustbowl\0models/sentry3.mdl";
   for(int i:{95,449}){
    make(0,9,i,1);auto& owner=bots[0];edict_t gun{};
    gun.v.model=9;gun.v.health=gun.v.max_health=180;gun.v.origin=wp(i);
    owner.has_sentry=true;owner.sentryWaypoint=i;owner.sentry_edict=&gun;
    printf("owner %d live %d upgrade %d damage %d pad %d second %d model %s\n",i,liveGun(&owner),upgrading(&owner),damaged(&owner),defendedPad(&owner),capOwner(&owner),STRING(gun.v.model));
    assert(liveGun(&owner) && canPad(&owner));
    gun.v.health=155;assert(!canPad(&owner));gun.v.health=180;
    gun.v.model=0;assert(!canPad(&owner));gun.v.model=9;
    PadWatch a{};a.eng=owner.pEdict;a.cap=cap;job_struct build{};
    assert(padSpot(&owner,build,a,true));
    const Vector d=build.origin-deviceCenter(cap);
    assert(d.x>=41 && d.x<=60 && std::fabs(d.y)<=34 && padRoom(&owner,a.stand,build.origin));
    printf("Dustbowl 2 post %d via %d build %.0f %.0f\n",i,build.waypoint,build.origin.x,build.origin.y);
   }
   world.pStringBase=argv[2];
  }
  make(0,4,home,0);auto* b=bots;
  if(dust){
    if(st<2){
     auto& c=tunnels;
     c=TunnelMap{};c.count=1;c.change=1;c.links[0]=st?Shutter{288,100,false}:Shutter{678,434,false};
     make(0,TFC_CLASS_MEDIC,home,0);b->bot_has_flag=true;
     assert(tunnelDetour(b,cap)<0);
     c.links[0].open=true;
     int pick=tunnelDetour(b,cap);
     printf("Timed tunnel %d via %d detour %d\n",st,trips[0].via,pick);
     assert(pick==0 && (st?trips[0].via==606:trips[0].via==434));
     const auto savedRoll=offsetSeed;
     // Exhaust the roll domain. Flipping the roll on the next frame
     // must not force everybody into the passage over many frames.
     for(bool carrying:{true,false}){
       b->bot_has_flag=carrying;
       int chosen=0;
       for(int roll=0;roll<100;++roll){
         trips[0]=Passage{};
         offsetSeed=roll;
         int via=timedPassage(b,cap);
         if(via>=0)++chosen;
         offsetSeed=99-roll;
         assert(timedPassage(b,cap)==via);
         if(via>=0){
           b->branch_waypoint=via;
           c.links[0].open=false;++c.change;
           assert(timedPassage(b,cap)<0 && b->branch_waypoint<0);
           c.links[0].open=true;++c.change;
         }
       }
       assert(chosen==(carrying?55:28));
       printf("Dustbowl %d carrier %d selected %d/100 roll values, no frame rerolls\n",st+1,carrying,chosen);
     }
     offsetSeed=savedRoll;
     c=TunnelMap{};trips[0]=Passage{};
    }
    if(st==0){
     make(0,TFC_CLASS_SCOUT,home,0);b->bot_has_flag=true;b->mission=ROLE_ATTACKER;
     b->grenades[SecondaryGrenade]=2;b->pEdict->v.health=100;b->last_spawn_time=0;
     Move m{};m.goal=cap;m.team=0;offsetSeed=2;
     chooseBranch(b,m,cap);offsetSeed=0;
     printf("Scout ladder approach %d\n",b->branch_waypoint);
     assert(b->branch_waypoint==41 || b->branch_waypoint==60 || b->branch_waypoint==265);
     for(int cls:{TFC_CLASS_MEDIC,TFC_CLASS_SOLDIER}){
        make(0,cls,home,0);b->bot_has_flag=true;b->mission=ROLE_ATTACKER;
        b->grenades[0]=b->grenades[1]=2;b->pEdict->v.armorvalue=200;
        b->current_weapon.iId=TF_WEAPON_RPG;
        Move z{};z.goal=cap;z.team=0;chooseBranch(b,z,cap);
        assert(b->branch_waypoint==41 || b->branch_waypoint==60 || b->branch_waypoint==265);
     }
     // Empty RPG and a primary grenade available. A Soldier can still
     // use a handheld to score but cannot prime in the flag room.
     {
        bool frag=false;int site=-1;
        for(int i=0;i<num_waypoints && !frag;i++){
           if(!normal(i) || !vulpine::profiles::usable(i,0) || !route(home,i,0) || !route(i,cap,0) ||
              (wp(i)-wp(cap)).Length2D()>780)continue;
           make(0,TFC_CLASS_SOLDIER,i,0);b->bot_has_flag=true;b->mission=ROLE_ATTACKER;
           b->f_think_time=35;b->last_spawn_time=0;b->pEdict->v.health=100;b->pEdict->v.armorvalue=175;
           b->grenades[PrimaryGrenade]=1;b->current_weapon.iId=TF_WEAPON_RPG;b->current_weapon.iClip=0;
           Move z{};z.goal=cap;z.team=0;command.clear();
           if(directCap(b,z)){
              assert(z.boost==HandFrag && z.carrying && z.land==cap && z.held==1 && command=="+gren1");
              assert(!boostBlocked(b,z.start) && arcClear(b,z.start,wp(cap),z.peak,z.bow));
              release(b,z);frag=true;site=i;
           }
        }
        assert(frag);
        printf("Empty RPG at %d, safe handheld fallback to pad %d\n",site,cap);
        make(0,TFC_CLASS_SOLDIER,home,0);b->bot_has_flag=true;
        b->grenades[PrimaryGrenade]=1;b->pEdict->v.health=100;b->pEdict->v.armorvalue=200;
        Move z{};z.goal=cap;z.team=0;assert(!directCap(b,z));
     }
     for(int i:{41,60,265}){
       make(0,TFC_CLASS_SCOUT,i,0);b->bot_has_flag=true;b->mission=ROLE_ATTACKER;
       b->last_spawn_time=0;b->f_max_speed=b->pEdict->v.maxspeed=400;
       b->pEdict->v.health=100;b->pEdict->v.armorvalue=200;
       b->grenades[0]=b->grenades[1]=2;
       Move move{};move.goal=cap;move.team=0;
       assert(directCap(b,move) && move.land==cap);
       if(i==41){
         auto names=world.pStringBase;world.pStringBase="dustbowl\0building_sentrygun";
         edict_t gun{};gun.v.classname=9;gun.v.colormap=0x04FA;gun.v.team=2;
         gun.v.health=180;gun.v.origin=wp(cap)+Vector(0,115,0);
         b->f_think_time=10;reportGun(b,&gun,gun.v.origin);
         assert(!capGun(b,cap));
         b->f_think_time=13;reportGun(b,&gun,gun.v.origin);
         b->f_think_time=44;assert(capGun(b,cap));
         Move evade{};evade.goal=cap;evade.team=0;
         assert(directCap(b,evade) && evade.land==cap);
         b->bot_has_flag=false;startVolley(b,&gun);throwReleased(b,true);
         assert(repeatGun(b)==&gun && pendingThrow(b,&gun));
         b->f_think_time+=4.5f;assert(!pendingThrow(b,&gun) && repeatGun(b)==&gun);
         ++gun.serialnumber;assert(!repeatGun(b));--gun.serialnumber;
         b->last_spawn_time++;assert(!repeatGun(b));b->last_spawn_time--;
         startVolley(b,&gun);throwReleased(b,true);assert(!repeatGun(b) && volleys[0].releases==2);
         volleys[0]={};b->bot_has_flag=true;
         {
           const auto find=g_engfuncs.pfnFindEntityByString;
           const auto direction=forwardDir;
           static edict_t targets[2]{};
           targets[0]=targets[1]=gun;
           targets[0].v.origin=Vector(420,-50,64);targets[1].v.origin=Vector(600,80,64);
           for(auto& e:targets){
             e.v.absmin=e.v.origin-Vector(17,17,22);
             e.v.absmax=e.v.origin+Vector(17,17,22);
           }
           g_engfuncs.pfnFindEntityByString=[](edict_t* prev,const char*,const char*)->edict_t*{
             return !prev?targets:prev==targets?targets+1:nullptr;
           };
           flat=true;boxGun=targets;secondGun=targets+1;
           forwardDir=Vector(1,0,0);
           Vector aim;
           for(int j:{2,3}){
             make(j,TFC_CLASS_SNIPER,cap,0);auto& m=bots[j];
             m.pEdict->v.origin=Vector(0,0,36);
             auto* chosen=scanSentries(&m,aim);
             assert(chosen==targets+j-2);
             gunLocks[j].observe(&m,chosen,aim);
           }
           assert(scanSentries(&bots[2],aim)==targets);
           assert(scanSentries(&bots[3],aim)==targets+1);
           // Both Snipers see both guns through the same barred gate.
           // Opaque geometry or a second obstacle must hide the targets.
           edict_t gate{};
           gate.v.solid=SOLID_BSP;gate.v.rendermode=kRenderTransAlpha;
           gate.v.absmin=Vector(64,-128,0);gate.v.absmax=Vector(80,128,160);
           auto savedGroup=assembly;
           // Both doors are named gate_1. Brush order and spawn side
           // must not select the ladder for the opening rifle position.
           {
             auto savedClock=gateTime::clock;
             edict_t ladder{},mainGate{};
             ladder.v.solid=mainGate.v.solid=SOLID_BSP;
             ladder.v.absmin=Vector(-2129,2687,-465);ladder.v.absmax=Vector(-2111,2785,-367);
             mainGate.v.absmin=Vector(-2225,2303,-465);mainGate.v.absmax=Vector(-2207,2433,-351);
             gateTime::clock.map=gateTime::Dust;gateTime::clock.stage=0;
             assembly=GateGroup{};assembly.count=2;
             assembly.doors[0]={&ladder,0,ladder.v.absmin,ladder.v.absmax,Vector(1,0,0)};
             assembly.doors[1]={&mainGate,0,mainGate.v.absmin,mainGate.v.absmax,Vector(1,0,0)};
             assert(dustRifleLane()==1);
             if(dust && st==0){
                 const bool restoreFlat=flat;flat=false;
                 Vector places[12];
                 for(int k=0;k<12;++k){
                     assert(dustQueueSpot(k,Vector(-2690,2480,-428),places[k]));
                     assert(places[k].x<=-2580 && floorAt(&bots[2],places[k]));
                     assert((places[k]-wp(home)).Length2D()>135);
                     for(int j=0;j<k;++j)assert((places[k]-places[j]).Length2D()>75);
                 }
                 flat=restoreFlat;
                 puts("All twelve first-stage waiting spots leave the Dustbowl fork clear.");
             }

             std::swap(assembly.doors[0],assembly.doors[1]);assert(dustRifleLane()==0);
             gateTime::clock.stage=1;assert(dustRifleLane()==-1);
             gateTime::clock.stage=0;gateTime::clock.map=gateTime::Other;assert(dustRifleLane()==-1);
             gateTime::clock.map=gateTime::Dust;
             mainGate.v.absmin.z+=128;mainGate.v.absmax.z+=128;assert(dustRifleLane()==-1);
             gateTime::clock=savedClock;
           }
           assembly=GateGroup{};assembly.level=gateTime::level;assembly.graph=vulpineGraphRevision;
           assembly.count=1;assembly.home=blueStand();
           assembly.doors[0]={&gate,0,gate.v.absmin,gate.v.absmax,Vector(1,0,0)};
           closedBrush=&gate;
           assert(assembly.doors[0].blocked());
           assert(gateObjective(&bots[2]));
           assert(assembling(&bots[2]));
           assert(!exposedGun(&bots[2],targets,aim));
           assert(scanSentries(&bots[2],aim)==targets && scanSentries(&bots[3],aim)==targets+1);
           gate.v.rendermode=kRenderNormal;assert(!scanSentries(&bots[2],aim));
           gate.v.rendermode=kRenderTransAlpha;flagWall=200;assert(!scanSentries(&bots[3],aim));
           flagWall=0;
           {
             auto& sniper=bots[2];sniper.enemy.ptr=targets;
             sniper.current_weapon.iId=TF_WEAPON_SNIPERRIFLE;sniper.current_weapon.iAmmo1=20;
             sniper.pEdict->v.v_angle=Vector(0,0,0);
             // Exercise the output buttons and eye positions through a
             // complete gate shot. Only the normal view trace authorizes it.
             {
               const auto original=sniper;
               const auto pose=sniper.pEdict->v;
               const auto savedAim=forwardDir;
               auto savedCharge=charges[2];
               auto savedGate=gate.v;
               for(int tm:{0,1})for(bool low:{false,true}){
                 auto& v=sniper.pEdict->v;
                 sniper=original;v=pose;sniper.current_team=tm;v.team=tm+1;
                 targets[0].v.colormap=tm?0xA096:0x04FA;
                 charges[2]=Charge{};gate.v=savedGate;
                 if(low){v.origin.z-=18;v.view_ofs.z=12;v.flags|=FL_DUCKING;}
                 else v.flags&=~FL_DUCKING;
                 forwardDir=(targets[0].v.origin-v.origin-v.view_ofs).Normalize();
                 // The gate controller must neither demand nor cancel a duck.
                 const int stance=low?IN_DUCK:0;
                 auto tick=[&](float dt,bool expectCharge){
                   sniper.f_think_time+=dt;
                   v.button=IN_JUMP|stance;
                   rifleInput(&sniper,false);
                   assert((v.button&(IN_JUMP|IN_DUCK))==stance);
                   assert(bool(v.button&IN_ATTACK)==expectCharge);
                   assert(charges[2].active==expectCharge);
                 };
                 for(int k=0;k<56;k++)tick(.1f,true);
                 v.button=IN_JUMP|stance;keepGateCharge(&sniper);
                 assert((v.button&(IN_JUMP|IN_DUCK|IN_ATTACK))==(stance|IN_ATTACK));
                 gate.v.absmin.z+=132;gate.v.absmax.z+=132;gate.v.velocity.z=90;
                 tick(.1f,true);
                 gate.v.velocity.z=0;
                 tick(.1f,true);
                 tick(.12f,false);
               }
               targets[0].v.colormap=0x04FA;
               sniper=original;sniper.pEdict->v=pose;charges[2]=savedCharge;
               gate.v=savedGate;forwardDir=savedAim;
               puts("Both teams hold the charge through gate movement in either stance.");
             }
             assert(backFromGate(&sniper) && sniper.f_move_speed<0);
             rifleRetreat[2]={};
             sniper.pEdict->v.flags|=FL_DUCKING;
             sniper.pEdict->v.origin.z-=18;sniper.pEdict->v.view_ofs.z=12;
             assert(backFromGate(&sniper) && sniper.f_move_speed<0 && sniper.f_move_speed>=-120);
             sniper.pEdict->v.flags&=~FL_DUCKING;
             sniper.pEdict->v.origin.z+=18;sniper.pEdict->v.view_ofs.z=28;
             Vector point=targets->v.origin;Charge charge{};
             assert(waitForLift(&sniper,charge,point,false));
             gate.v.velocity.z=95;gate.v.absmin.z+=132;gate.v.absmax.z+=132;
             assert(waitForLift(&sniper,charge,point,true));
             gate.v.velocity.z=0;
             assert(waitForLift(&sniper,charge,point,true));
             sniper.f_think_time+=.05f;assert(waitForLift(&sniper,charge,point,false));
             sniper.f_think_time+=.08f;assert(waitForLift(&sniper,charge,point,true));
             sniper.f_think_time+=.12f;assert(!waitForLift(&sniper,charge,point,true));
             gate.v.absmin.z-=132;gate.v.absmax.z-=132;
             sniper.f_think_time-=.25f;sniper.enemy.ptr=nullptr;
             puts("Sniper backs away with sight and waits for lift, re-aim and clear shot");
           }
           targets[1].v.health=0;assert(scanSentries(&bots[3],aim)==targets);
           assert(claimedGun(&bots[3],targets));
           bursts[0]={targets,bots[2].pEdict,targets[0].serialnumber,bots[2].pEdict->serialnumber,gateTime::level,10};
           assert(busyGun(&bots[3],targets) && !busyGun(&bots[2],targets));
           bots[3].f_think_time+=.35f;assert(!busyGun(&bots[3],targets));
           bots[2].pEdict->v.health=0;assert(!claimedGun(&bots[3],targets));
           assembly=savedGroup;bursts[0]={};forwardDir=direction;
           printf("Sniper split, shared gate, second barrier, lock release and burst expiry passed\n");
           for(int j:{2,3}){gunLocks[j]={};bots[j].is_used=false;}
           g_engfuncs.pfnFindEntityByString=find;flat=false;closedBrush=boxGun=secondGun=nullptr;
         }
         ++gun.serialnumber;assert(!capGun(b,cap));
         for(auto& g:contacts[0])g={};
         world.pStringBase=names;
       }
     }
    }
  }
  make(0,4,home,0);
  Launch picked;
  bool found=launchSite(b,home,cap,picked);
  assert(found==(dust||st!=1));
  if(found){
    assert(picked.count==(dust && st>0?3:2) && picked.preset==(dust?st:(st==0?4:3)));
    assert(runSpace(b,picked) && measuredArc(b,picked));
    assert(route(home,picked.via,0) && route(home,picked.node,0) && route(picked.node,cap,0));
    if(dust&&st==1){
       Launch u=picked;u.floor.y+=60;
       assert(!measuredArc(b,u));
    }
    bool base=launchProtected(b,picked);Launch exposure=picked;
    exposure.post=wp(cap)+Vector(45,0,0);
    bool front=launchProtected(b,exposure);
    make(1,3,cap,1);b->enemy.ptr=bots[1].pEdict;b->enemy.lastLocation=picked.floor+Vector(25,20,0);b->enemy.f_lastSeen=10;
    bool hostile=launchProtected(b,picked);
    b->enemy.ptr=nullptr;
    assert(base && !front && !hostile);
    // A real volunteer must be able to commit from the active flag room.
    make(0,TFC_CLASS_DEMOMAN,home,0);make(1,TFC_CLASS_MEDIC,home,0);
    boostTeam={};state[0]={};state[1]={};traps[0]={};
    bots[0].not_started=bots[1].not_started=false;
    b->current_weapon.iId=TF_WEAPON_PL;b->current_weapon.iClip=5;
    weapon_defs[TF_WEAPON_PL].iAmmo1=2;b->m_rgAmmo[2]=15;
    bots[1].bot_has_flag=true;
    g_engfuncs.pfnCVarGetFloat=[](const char* key){return !strcmp(key,"mp_friendlyfire")?1.f:0.f;};
    assert(!assistGame());g_engfuncs.pfnCVarGetFloat=nullptr;
    bots[1].bot_has_flag=false;
    assert(teamPlay(b,home,cap) && boostTeam.demo==b);
    releasePair(boostTeam,b->f_think_time);boostTeam={};traps[0]={};
    bots[1].bot_has_flag=true;
    bool chosen=teamPlay(b,home,cap);
    printf("Team selection cap %d eligible %d selected %d assigned %d\n",cap,assistGame(),chosen,boostTeam.demo==b);
    assert(chosen && boostTeam.demo==b && boostTeam.lane.preset==picked.preset);
    {
      auto& a=boostTeam;auto& v=b->pEdict->v;auto& foe=b->enemy;
      auto saved=v;auto prior=foe;const float t=b->f_think_time;
      v.origin=a.lane.post;v.flags=FL_ONGROUND;v.button=IN_ATTACK|IN_ATTACK2|IN_JUMP;
      edict_t volley[3]{};series=volley;seriesN=pipes=a.lane.count;
      for(int i=0;i<seriesN;++i){
        volley[i].v.origin=a.lane.center;volley[i].v.owner=b->pEdict;volley[i].v.flags=FL_ONGROUND;
      }
      a.ready=t-1;a.observed=a.lane.center;
      edict_t opponent{};opponent.v.team=2;foe.ptr=&opponent;
      foe.lastLocation=a.lane.floor+Vector(25,20,0);foe.f_lastSeen=t;foe.f_seenDistance=850;
      assert(!launchProtected(b,a.lane) && !keepLaunchPost(b,a,t,false));
      assert(teamPlay(b,home,cap) && boostTeam.demo==b && a.ready>=0 && a.fire<0);
      assert((v.button&IN_DUCK) && !(v.button&(IN_JUMP|IN_ATTACK|IN_ATTACK2)) &&
             !b->f_move_speed && !b->f_side_speed && trapCheck(b));
      foe.f_seenDistance=500;
      assert(keepLaunchPost(b,a,t,true));
      foe.f_lastSeen=t+2.2f;
      assert(!keepLaunchPost(b,a,t+2.2f,true));
      foe=prior;
      assert(launchProtected(b,a.lane) && keepLaunchPost(b,a,t,true));
      {
        const auto before=a;auto savedOther=other;auto oldFlag=shootFlag;
        const int clients=world.maxClients;world.maxClients=1;
        edict_t item{};shootFlag=&item;other={};item.v.owner=&other;
        auto& h=other.v;h.team=1;h.health=90;h.flags=FL_CLIENT;
        h.movetype=MOVETYPE_WALK;h.solid=SOLID_SLIDEBOX;other.serialnumber=7;
        UpdateFlagCarrierList();assert(PlayerHasFlag(&other));
        a.runner=&bots[1];a.player=bots[1].pEdict; // old claim during a handoff
        int attempts=0;
        for(int line=0;line<=(a.lane.preset==0?1:0);++line){
          auto heading=line?Vector(1,0,0):a.lane.dir;
          if(line){
              auto blocked=lineTo(a.lane.floor,a.lane.goal,0);
              assert(!measuredArc(b,a.lane,blocked-a.lane.dir));
              h.button=IN_JUMP;h.origin=a.lane.floor+blocked*(a.lane.takeoff+320*a.lane.delay)+Vector(0,0,16);
              h.velocity=blocked*320+Vector(0,0,200);sampleCarrier(a,t);
              assert(!humanPulse(a,t));h.button=0;
          }
        for(int speed:{225,240,280,320,400}){
            for(int hz:{20,30,60,100}){
                for(int shift=0;shift<8;++shift){
                    h.origin=a.lane.floor+heading*a.lane.takeoff;h.velocity=heading*speed;
                    h.flags=FL_CLIENT|FL_ONGROUND;h.button=IN_JUMP;h.oldbuttons=0;
                    sampleCarrier(a,t);
                    assert(a.human==&other && !humanPulse(a,t));
                    h.flags=FL_CLIENT;h.button=0;
                    bool accepted=false;
                    for(int j=0;j<18;++j){
                        float dt=(j+shift*.125f)/hz;if(dt>.17f)break;
                        h.origin=a.lane.floor+heading*(a.lane.takeoff+speed*dt)+Vector(0,0,268*dt-400*dt*dt);
                        h.velocity=heading*speed+Vector(0,0,268-800*dt);
                        a.frame=1.f/hz;sampleCarrier(a,t+dt);
                        if(humanPulse(a,t+dt)){accepted=true;break;}
                    }
                    if(!accepted)fprintf(stderr,"Miss speed %d hz %d shift %d\n",speed,hz,shift);
                    assert(accepted);++attempts;
                }
            }
        }
        }
        h.origin=a.lane.floor+a.lane.dir*(a.lane.takeoff+320*a.lane.delay)+Vector(0,0,16);
        h.velocity=a.lane.dir*320+Vector(0,0,200);
        assert(!humanPulse(a,t+.20f)); // old tap
        h.button=IN_JUMP;sampleCarrier(a,t+.3f);h.button=0;
        assert(humanPulse(a,t+.38f));
        h.velocity.z=-100;assert(!humanPulse(a,t+.38f));h.velocity.z=200;
        h.velocity=h.velocity*(-1);h.velocity.z=200;assert(!humanPulse(a,t+.38f));
        h.velocity=a.lane.dir*320+Vector(0,0,200);
        edict_t bystander{};bystander.v.team=1;bystander.v.health=75;
        bystander.v.origin=a.lane.floor;secondEnemy=&bystander;world.maxClients=2;
        assert(!humanPulse(a,t+.38f));secondEnemy=nullptr;world.maxClients=1;
        ++other.serialnumber;sampleCarrier(a,t+.38f);
        assert(!humanPulse(a,t+.38f));
        h.button=IN_JUMP;sampleCarrier(a,t+.40f);h.button=0;
        item.v.owner=nullptr;UpdateFlagCarrierList();sampleCarrier(a,t+.41f);
        assert(!a.human && !humanPulse(a,t+.43f));
        item.v.owner=&other;UpdateFlagCarrierList();h.button=IN_JUMP;
        sampleCarrier(a,t+.5f);h.button=0;command.clear();b->f_think_time=t+.57f;
        assert(demoPlay(b,a,b->f_think_time) && a.fire>=0 && !a.runner && command=="detpipe");
        assert(!humanPulse(a,t+.58f));command.clear();b->f_think_time=t;
        a=before;other=savedOther;shootFlag=oldFlag;world.maxClients=clients;UpdateFlagCarrierList();
        printf("Human flag handoff cap %d, %d tap timings, blocked pulses and one detpipe passed.\n",cap,attempts);
      }
      float old=b->f_injured_time;b->f_injured_time=t;
      assert(!keepLaunchPost(b,a,t,true));b->f_injured_time=old;
      foe.ptr=&opponent;foe.f_lastSeen=t;foe.f_seenDistance=110;
      assert(!demoPlay(b,a,t) && !a.demo && pipeTeamHold[0]<0);
      v=saved;foe=prior;series=nullptr;seriesN=pipes=0;
      printf("Launch hold at cap %d passed cover, exposure, sustained pressure, damage and close defence.\n",cap);
    }
    releasePair(boostTeam,b->f_think_time);
    bots[1].bot_has_flag=false;
    printf("pick goal%d id%d floor %.0f %.0f safety%d exposed%d hostile%d\n",cap,picked.node,picked.floor.x,picked.floor.y,base,front,hostile);
  } else printf("pick goal%d skip\n",cap);
  if(!dust&&st==0){
   assert(intakeLanes());
   if(num_waypoints==976){
       make(0,9,197,1);
       auto saved=opening;opening=StageDefence{};opening.team=1;opening.cap=3;opening.home=0;
       findForwardPost(bots);
       assert(opening.authored && opening.count>=2 && opening.slots[0].id==193 &&
              wp(193).x>-1400 && wp(195).x<-1600);
       opening=saved;
       printf("Intake east window first and west window second passed\n");
   }
   assert(!WaypointAvailable(115,0) && WaypointAvailable(115,1));
   assert(!route(114,115,0) && route(114,3,0) && route(114,115,1));
   assert(WaypointRouteFromTo(114,3,0)==115 && WaypointRouteFromTo(115,3,0)==97);
   assert(WaypointRouteFromTo(62,9,0)==77 && route(39,9,0));
   assert(WaypointRouteFromTo(60,3,0)==175 && WaypointRouteFromTo(60,61,1)==72);
   assert(firingWalk(b,wp(60),wp(175),640) && firingWalk(b,wp(114),wp(115)) &&
          firingWalk(b,wp(115),wp(97)) && !firingWalk(b,wp(114),wp(97)));
   CarryPath full;
   assert(full.make(0,103,3,0) && full.make(0,55,3,0));
   int east=0,west=0,miss=0,fail=0;
   for(int k=0;k<100;k++){
    b->bot_has_flag=true;Move m{};m.team=0;m.goal=3;
    bool e=false,w=false;b->current_wp=0;
    for(int j=0;j<100&&b->current_wp!=3;j++){
     b->pEdict->v.origin=wp(b->current_wp);chooseBranch(b,m,3);
     int dest=indexOK(b->branch_waypoint)?b->branch_waypoint:3;
     b->current_wp=WaypointRouteFromTo(b->current_wp,dest,0);
     if(b->current_wp==87)e=true;if(b->current_wp==7)w=true;
     assert(b->current_wp<72 || b->current_wp>77);
     if(b->current_wp==93)assert(WaypointRouteFromTo(93,3,0)==94);
     if(b->current_wp==63)assert(w && !e);
     if(!indexOK(b->current_wp))break;
    }
    east+=e;west+=w;miss+=w==e;fail+=b->current_wp!=3;
   }
   assert(east==75 && west==25 && !miss && !fail);
   printf("intake graph east %d grenade %d miss %d fail %d\n",east,west,miss,fail);
  }
  if(!dust&&st==1){gateTime::start(1,90);
   edict_t doors[2]{};assembly=GateGroup{};assembly.graph=vulpineGraphRevision;assembly.home=1;assembly.count=2;assembly.level=gateTime::level;
   for(int i=0;i<2;i++){auto& d=doors[i];d.v.solid=SOLID_BSP;d.v.absmin=Vector(-8,2400+i*496,-1980);d.v.absmax=Vector(8,2720+i*496,-1644);assembly.doors[i]={&d,0,d.v.absmin,d.v.absmax,Vector(1,0,0)};}
   int yes=0;for(int k=0;k<12;k++){
    int tm=k%2;make(k,3,tm?289:233,tm);
    int id=stagingPost(tm,groupOrder(&bots[k]));bool act=assemblyLine(&bots[k]);
    assert(bots[k].goto_wp==id && groupOrder(&bots[k])==k/2);
    printf("rank %d team %d to %d act %d assigned %d\n",groupOrder(&bots[k]),tm,id,act,bots[k].goto_wp);yes+=act;
   }
   make(1,3,239,1);
   auto &guard=bots[1];guard.pEdict->v.origin=wp(239);
   assert(assemblyLine(&guard) && guards[1].who==guard.pEdict && !openingFight(&guard));
   {
     using namespace pickupInfo;
     auto names=world.pStringBase;
     world.pStringBase="floodgate_b4\0models/backpack.mdl";
     const int old=used;
     edict_t bag{};bag.v.solid=SOLID_TRIGGER;bag.v.model=13;
     bag.v.origin=Vector(698,2808,-1826);
     read(&bag,"info_tfgoal","health","50");read(&bag,"info_tfgoal","armorvalue","50");
     read(&bag,"info_tfgoal","ammo_cells","90");read(&bag,"info_tfgoal","ammo_rockets","20");
     assert(find(&bag) && !find(&bag)->metal());
     auto post=wp(239)+Vector(80,66,0);guard.pEdict->v.origin=post;guard.pEdict->v.health=55;
     assert(assemblyLine(&guard) && tripsForStock[1].bag==&bag && stockClaimed(&bots[3],&bag));
     guard.pEdict->v.origin=tripsForStock[1].dest;
     bag.v.effects=EF_NODRAW;guard.f_think_time+=.11f;
     assert(assemblyLine(&guard) && !tripsForStock[1].bag);
     assert(tripsForStock[1].returning);
     guard.pEdict->v.origin=post;guard.f_think_time+=.11f;
     assert(assemblyLine(&guard) && !tripsForStock[1].returning);
     bag.v.effects=0;read(&bag,"info_tfgoal","ammo_cells","200");
     read(&bag,"info_tfgoal","health","25");read(&bag,"info_tfgoal","armorvalue","25");
     assert(find(&bag)->metal());
     guard.f_think_time+=5;assert(!postRefill(&guard,post,384));
     read(&bag,"info_tfgoal","health","100");assert(!find(&bag)->metal());
     read(&bag,"info_tfgoal","ammo_shells","50");
     const auto save=weapon_defs[TF_WEAPON_SNIPERRIFLE];
     weapon_defs[TF_WEAPON_SNIPERRIFLE].iId=TF_WEAPON_SNIPERRIFLE;
     weapon_defs[TF_WEAPON_SNIPERRIFLE].iAmmo1=1;
     edict_t metal=bag;metal.v.origin.x-=30;
     read(&metal,"info_tfgoal","ammo_shells","50");read(&metal,"info_tfgoal","ammo_cells","200");
     edict_t enemy=bag;enemy.v.origin.x-=42;
     read(&enemy,"info_tfgoal","ammo_shells","50");
     auto savedGate=assembly;assembly=GateGroup{};
     for(int team:{0,1}){
        make(14,TFC_CLASS_SNIPER,239,team);auto& sniper=bots[14];auto& r=ammoTrips[14];
        state[14]={};sniper.pEdict->v.origin={650,2808,-1813.875};
        const Vector start=sniper.pEdict->v.origin;
        sniper.current_weapon.iId=VALVE_WEAPON_CROWBAR;sniper.pEdict->v.button=IN_ATTACK;
        sniper.m_rgAmmo[1]=1;assert(!ammoRefill(&sniper));
        sniper.m_rgAmmo[1]=0;enemy.v.team=2-team;
        assert(ammoRefill(&sniper) && r.bag==&bag && !r.back && r.local);
        assert(!(sniper.pEdict->v.button&IN_ATTACK));
        sniper.pEdict->v.origin=r.goal;sniper.f_think_time+=1;
        sniper.m_rgAmmo[1]=50;bag.v.effects=EF_NODRAW;
        assert(ammoRefill(&sniper) && r.back && (r.home-start).Length()<.1f);
        sniper.pEdict->v.origin=start;sniper.f_think_time+=1;
        assert(!ammoRefill(&sniper) && !r.active);
        bag.v.effects=0;sniper.m_rgAmmo[1]=0;
        assert(ammoRefill(&sniper));sniper.last_spawn_time=sniper.f_think_time;
        assert(!ammoRefill(&sniper) && !r.active);
        sniper.is_used=false;
     }
     // A known empty primary is different from a magazine reload.
     // Use the actual map hull and supply scan, with one closer wrong pack.
     read(&bag,"info_tfgoal","ammo_nails","60");
     read(&bag,"info_tfgoal","ammo_rockets","20");read(&bag,"info_tfgoal","ammo_cells","90");
     read(&bag,"info_tfgoal","ammo_shells","50");read(&bag,"info_tfgoal","health","100");
     edict_t wrong=bag;wrong.v.origin.x-=18;
     read(&wrong,"info_tfgoal","health","100");
     auto* shared=const_cast<Bag*>(find(&bag));
     auto* decoy=const_cast<Bag*>(find(&wrong));
     const int allItems=shared->items;
     int routes=0;
     for(int team:{0,1})for(int role:{TFC_CLASS_SCOUT,TFC_CLASS_SNIPER,TFC_CLASS_SOLDIER,
           TFC_CLASS_DEMOMAN,TFC_CLASS_MEDIC,TFC_CLASS_HWGUY,TFC_CLASS_PYRO,TFC_CLASS_SPY,TFC_CLASS_ENGINEER}){
        make(14,role,239,team);
        auto &bot=bots[14];auto &trip=ammoTrips[14];trip={};state[14]={};
        const Vector post(650,2808,-1813.875);
        bot.pEdict->v.origin=post;bot.current_weapon.iId=TF_WEAPON_AXE;
        const auto kit=supplyKit(role);assert(kit.preferred>0 && (kit.items&allItems));
        auto prior=weapon_defs[kit.preferred];
        weapon_defs[kit.preferred].iId=kit.preferred;weapon_defs[kit.preferred].iAmmo1=1;
        decoy->items=allItems&~kit.items;enemy.v.team=2-team;
        bot.m_rgAmmo[1]=2;assert(!ammoRefill(&bot));
        bot.m_rgAmmo[1]=0;bot.combatClips[kit.preferred]=1;assert(!ammoRefill(&bot));
        bot.combatClips[kit.preferred]=0;bot.nadePrimed=true;assert(!ammoRefill(&bot));
        bot.nadePrimed=false;bot.bot_has_flag=true;assert(!ammoRefill(&bot));
        bot.bot_has_flag=false;bot.bot_weapons=(1<<kit.preferred)|(1<<kit.backup);
        bot.combatClips[kit.backup]=2;assert(supplyBackup(&bot,kit)==kit.backup);
        bot.combatClips[kit.backup]=0;
        bot.pEdict->v.button=IN_ATTACK;
        assert(ammoRefill(&bot) && trip.bag==&bag && !trip.back && trip.local);
        assert(!(bot.pEdict->v.button&IN_ATTACK) && trip.items==kit.items);
        bot.pEdict->v.origin=trip.goal;bot.f_think_time+=.25f;
        assert(ammoRefill(&bot) && !trip.back);
        bot.m_rgAmmo[1]=35;bot.f_think_time+=.2f;bag.v.effects=EF_NODRAW;
        assert(ammoRefill(&bot) && trip.back && (trip.home-post).Length()<.1f);
        bot.pEdict->v.origin=post;bot.f_think_time+=.4f;
        assert(!ammoRefill(&bot) && !trip.active);
        bag.v.effects=0;weapon_defs[kit.preferred]=prior;bot.is_used=false;++routes;
     }
     assert(!supplyKit(TFC_CLASS_CIVILIAN).preferred && routes==18);
     printf("Ammo return passed for %d team/class pairs with a nearer incompatible bag, active grenades and loaded clips checked\n",routes);
     assembly=savedGate;weapon_defs[TF_WEAPON_SNIPERRIFLE]=save;
     puts("Both Snipers bypassed metal and enemy bags, refilled, returned and reset on respawn");
     used=old;world.pStringBase=names;tripsForStock[1]={};
     puts("Red gate guard took the shared bag, released it and skipped the metal bag");
   }
   make(12,4,249,1);bool demo=assemblyLine(&bots[12]);
   world.pStringBase="floodgate_b4\0gate2";
   for(auto& d:doors){
      d.v.targetname=13;Vector dir;
      assert(gateSide(&d,-1,4,dir,"gate2") && !gateSide(&d,-1,4,dir,"bypass"));
      d.v.absmin.z+=348;d.v.absmax.z+=348;
      assert(!gateSide(&d,-1,4,dir,"gate2"));
   }
   edict_t seal{};seal.v.targetname=13;seal.v.solid=SOLID_BSP;
   seal.v.absmin=Vector(-8,2400,-2064);seal.v.absmax=Vector(8,3216,-2008);
   Vector sealAxis;
   assert(!gateSide(&seal,-1,4,sealAxis,"gate2"));
   world.pStringBase=argv[2];
   assert(yes==12 && !demo && !assemblyLine(bots));
   printf("gates %d demoExcluded %d release %d\n",yes,!demo,!assemblyLine(bots));
   assert(openingFight(&guard) && guards[1].active && !openingFight(bots+12));
   guard.last_spawn_time+=1;assert(!openingFight(&guard) && !guards[1].active);
   Vector before=wp(427)-wp(426),after=sentryLine(&guard,426,before);
   assert(after.x>0 && after.y>0 && std::fabs(DotProduct(before,after))<.01 &&
       (sentryLine(&guard,428,before)-before).Length()<.1 && (sentryLine(bots,426,before)-before).Length()<.1);
   assert(fieldFootprint(&guard,wp(426),after.Normalize()));
   if(num_waypoints==976){
     for(int id:{423,882}){
       int aim=WaypointFindNearestAiming(wp(id));
       assert(indexOK(aim));
       auto builder=id==423?&guard:bots;
       assert(turnSentry(builder,id)==(id==882));
       Vector dir=sentryLine(builder,id,wp(aim)-wp(id));dir.z=0;dir=dir.Normalize();
       Vector base=wp(id)+dir*64;
       assert(fieldFootprint(builder,wp(id),dir));
       printf("Turbines %d projected %.2f %.2f %.2f\n",id,base.x,base.y,base.z);
       if(id==423)assert((base-Vector(1830,-1056,-1464)).Length()<3 &&
                        DotProduct(-dir,(wp(4)-base).Normalize())>.999f);
       else assert((base-Vector(2061,2640,-1816)).Length()<3 && dir.y<-.995f);
     }
   }
   printf("Opening hold, respawn release, metal post rotation and base clearance passed\n");
   assembly=GateGroup{};
  }
  if(!dust&&st==2){
   for(int cls=1;cls<=9;cls++){
    make(0,cls,579,1);bool leave=clearWorkshop(bots);
    assert(leave==(cls!=2 && cls!=9));
    printf("role %d egress %d %d\n",cls,leave,bots[0].goto_wp);
   }
   assert(reserveWest(1,682) && !reserveWest(1,616) && !reserveWest(1,721));
   printf("West %d Cap %d Sign %d\n",reserveWest(1,682),reserveWest(1,616),reserveWest(1,721));
  }
  int i=dust?(st==0?65:st==1?119:241):(st==0?55:st==1?250:568);
  int to=dust?(st==0?66:st==1?125:242):(st==0?57:st==1?239:569);rangeTests(cap,i,to);
  for(int t=0;t<2;t++){
   make(0,3,i,t);
   auto src=wp(i)-Vector(0,0,28);auto at=wp(i);
   int r=refuge(i,src,t,&at,nullptr,-1,true);
   if(r<0)r=refuge(i,src,t,&at,nullptr);
   assert(indexOK(r) && packScreen(src,wp(r))!=Screen::Open && hears(t,2-t,1,480) && !hears(t,t+1,1,480));
   edict_t first{},second{};
   rememberWarning(bots,&first,src,9.f);rememberWarning(bots,&second,src+Vector(25,0,0),10.f);
   auto active=[&](float now){int n=0;for(auto& a:heard[0])n+=activeWarning(a,bots,now);return n;};
   assert(active(10)==2);first.free=true;assert(active(11)==1 && active(15.3f)==0);
   second.serialnumber++;assert(active(11)==0);for(auto& a:heard[0])a={};
   printf("alarm tm%d at%d cover%d screened%d hear%d friendly%d\n",t,i,r,indexOK(r)&&packScreen(src,wp(r))!=Screen::Open,hears(t,2-t,1,480),hears(t,t+1,1,480));
  }
 }
 if(std::getenv("VULPINE_ATTACK_TRIALS"))return 0;
 // Artificial open air, blocked air, learned cooldown and both impulse sizes.
 flat=true;
 {
   auto oldLine=g_engfuncs.pfnTraceLine;
   g_engfuncs.pfnTraceLine=[](const float* a,const float* z,int,edict_t* e,TraceResult* tr){
     traceWorld58(Vector(a[0],a[1],a[2]),Vector(z[0],z[1],z[2]),ignore_monsters,e,tr);
   };
   make(0,3,65,0);auto* bot=bots;auto& v=bot->pEdict->v;
   v.origin=Vector(0,0,36);v.view_ofs=Vector(0,0,28);v.maxspeed=400;
   edict_t e{};e.v.flags=FL_ONGROUND|FL_CLIENT;e.v.team=2;e.v.health=100;e.v.solid=SOLID_SLIDEBOX;
   e.v.origin=Vector(550,0,36);e.v.velocity=Vector(0,160,0);
   auto shot=soldierShot(bot,&e,Vector(0,0,0));
   assert(shot.splash && shot.clear && shot.impact.y>88 && shot.impact.y<110 && shot.impact.z==1);
   flagWall=120;assert(!soldierShot(bot,&e,Vector(0,0,0)).clear);flagWall=0;
   e.v.origin.x=110;assert(!soldierShot(bot,&e,Vector(0,0,0)).clear);
   {
     auto save=g_engfuncs.pfnTraceLine;
     static edict_t target{};static float wall;
     target.v.origin=Vector(500,0,42);
     target.v.absmin=Vector(484,-16,20);target.v.absmax=Vector(516,16,64);
     g_engfuncs.pfnTraceLine=[](const float* a,const float* p,int,edict_t*,TraceResult* tr){
        *tr={};tr->flFraction=1;
        if(p[0]<=80)return;
        float t=(80-a[0])/(p[0]-a[0]);
        if(a[2]+t*(p[2]-a[2])<wall){tr->flFraction=t;return;}
        if(p[0]>500){tr->flFraction=(500-a[0])/(p[0]-a[0]);tr->pHit=&target;}
     };
     const Vector eye=v.origin+v.view_ofs;Vector aim;
     wall=0;assert(gunRocketAim(bot,&target,eye,aim));
     wall=74;assert(!gunRocketAim(bot,&target,eye,aim));
     assert(gunRocketAim(bot,&target,eye+Vector(0,0,38),aim));
     wall=130;assert(!gunRocketAim(bot,&target,eye+Vector(0,0,38),aim));
     g_engfuncs.pfnTraceLine=save;
   }
   e.v.team=1;e.v.velocity=Vector(180,0,0);v.v_angle=Vector(0,0,0);
   assert(overtake(bot,&e,Vector(1,0,0),400) && bot->f_side_speed>0);
   v.origin=Vector(110,-56,36);assert(overtake(bot,nullptr,Vector(1,0,0),400) && bot->f_move_speed>390);
   v.origin.x=180;assert(!overtake(bot,nullptr,Vector(1,0,0),400));
   v.origin=Vector(0,0,36);shutHull=true;assert(!overtake(bot,&e,Vector(1,0,0),400));shutHull=false;
   e.v.velocity.x=395;assert(!overtake(bot,&e,Vector(1,0,0),400));
   for(float pace:{0.f,-260.f}){
     e.v.velocity.x=pace;overtaking[0]=Shoulder{};
     assert(overtake(bot,&e,Vector(1,0,0),400) && bot->f_side_speed>0);
   }
   overtaking[0]=Shoulder{};
   bot->current_team=1;
   Vector exit;
   assert(padExit(bot,v.origin,Vector(64,0,36),exit) && exit.x<0);
   shutHull=true;assert(!padExit(bot,v.origin,Vector(64,0,36),exit));shutHull=false;
   state[0].mode=Plant;packs[0].gate=&e;packs[0].step=ApproachPack;packs[0].point=Vector(240,0,36);
   assert(packInTransit(bot));
   packs[0].step=SettlePack;assert(packInTransit(bot));
   packs[0].point.x=20;assert(!packInTransit(bot));
   packs[0].step=HoldPack;assert(!packInTransit(bot));
   const int savedClass=v.playerclass;v.playerclass=TFC_CLASS_DEMOMAN;
   packs[0].step=LeavePack;assert(!packInTransit(bot));
   packs[0].guard={bot->pEdict,bot->pEdict->serialnumber,1,bot->last_spawn_time,bot->f_think_time};
   assert(packInTransit(bot));v.playerclass=savedClass;
   packs[0]=Pack{};state[0]=Move{};bot->current_team=0;
   Vector offset;assert(onWay(Vector(112,39,0),Vector(1,0,0),offset) && offset.y==29);
   for(auto delta:{Vector(-75,23,0),Vector(26,50,0),Vector(165,25,0),Vector(110,72,0)})
      assert(!onWay(delta,Vector(1,0,0),offset));
   v.max_health=100;v.health=71;assert(missingStock(bot)&pickupInfo::Health);
   v.health=100;assert(!(missingStock(bot)&pickupInfo::Health));
   const int used=pickupInfo::used;pickupInfo::read(&e,"i_t_g","a_r","3");pickupInfo::read(&e,"i_t_g","no_grenades_2","1");
   assert(pickupInfo::find(&e)->items==(pickupInfo::Rockets|pickupInfo::Secondary));pickupInfo::used=used;
   g_engfuncs.pfnTraceLine=oldLine;
   printf("Rocket lead, blocked shots, pass/hold/merge and pickup corridor passed\n");
 }
 launchMemory::table=launchMemory::Book{};
 
 for(int range:{800,1200,1600,2000,2400,2700}){
  Launch x;x.floor=Vector(0,0,36);x.dir=Vector(1,0,0);x.goal=Vector(range,0,36);x.node=100;x.cap=15;
  bool good=chooseImpulse(bots,x);
  printf("MODEL %d good%d pipes%d take%.1f\n",range,good,x.count,x.takeoff);
 }
 Launch trial;trial.floor=Vector(0,0,36);trial.dir=Vector(1,0,0);trial.goal=Vector(2700,0,36);trial.cap=15;trial.node=100;
 assert(chooseImpulse(bots,trial) && trial.count==2);
 curveWall=2;assert(!chooseImpulse(bots,trial));curveWall=0;
 auto record=launchMemory::find(launchMemory::key(15,100,2),true);
 record->retry=bots->f_think_time+10;
 bool three=chooseImpulse(bots,trial);
 printf("Backup count %d accepted %d\n",trial.count,three);
 assert(three && trial.count==3);
 if(dust){
    // Replace just two positions for the synthetic level-ground exercise.
    const Vector original=wp(243),pad=wp(238);
    waypoints[243].origin=Vector(0,0,36);waypoints[238].origin=Vector(2700,0,36);
    make(0,4,243,0);
    Launch synthetic;
    flagWall=75;
    bool plan=prepareLane(bots,243,238,synthetic);
    printf("Synthetic wall enabled, site %d via %d count %d\n",plan,synthetic.via,synthetic.count);
    flagWall=0;
    assert(plan && synthetic.count==2 && !launchProtected(bots,synthetic));
    waypoints[243].origin=original;waypoints[238].origin=pad;
 }
 // Use an isolated, disposable working directory containing a test BSP.
 if(argc>=4 && !strcmp(argv[3],"--cache")){
    g_engfuncs.pfnGetGameDir=[](char* d){strcpy(d,".");};
    g_engfuncs.pfnCVarGetFloat=[](const char* key){return !strcmp(key,"vulpine_launch_memory")?1.f:0.f;};
    namespace lm=launchMemory;
    lm::sync();assert(lm::table.signature);
    unsigned k=lm::key(trial.cap,trial.node,trial.count);
    lm::start(bots,trial);
    auto& v=bots->pEdict->v;v.health=80;v.waterlevel=0;v.origin=trial.goal;
    lm::outcome(bots,"touchdown",1000);
    assert(lm::find(k)&&lm::find(k)->good==1);
    lm::start(bots,trial);v.origin.x-=230;
    lm::outcome(bots,"touchdown",1000);
    assert(lm::find(k)->miss==1 && lm::find(k)->retry>world.time && lm::find(k)->early==1);
    lm::find(lm::key(15,15,3),true)->miss=1;lm::save();
    lm::table={};lm::sync();
    assert(lm::find(k) && lm::find(k)->good==1 && lm::find(k)->early==1 && lm::find(k)->retry<0);
    assert(!lm::find(lm::key(15,15,3)));
    auto origin=wp(0);waypoints[0].origin.x+=1;lm::table={};lm::sync();assert(!lm::find(k));
    waypoints[0].origin=origin;lm::table={};lm::sync();assert(lm::find(k));

    // map_checks.sh runs in a disposable directory, with no live server files.
    static int notices=0;
    auto print=g_engfuncs.pfnServerPrint;
    g_engfuncs.pfnServerPrint=[](const char* text){
        if(strstr(text,"Could not save launch history"))++notices;
    };
    const std::string path=lm::table.path;
    auto disk=[&]{
        std::ifstream f(path,std::ios::binary);
        assert(f.good());
        return std::string(std::istreambuf_iterator<char>(f),{});
    };
    auto land=[&]{
        lm::sync();lm::start(bots,trial);v.origin=trial.goal;
        lm::outcome(bots,"touchdown",1000);
    };
    auto saved=disk();
    assert(!vulpine::writeLaunchCache("test.fwp","bad",3));
    // An absent parent works even in a test runner with elevated privileges.
    assert(rename("addons/vulpine","addons/held")==0);
    land();
    assert(lm::table.writeFailed && lm::find(k)->good==2 && notices==1);
    assert(rename("addons/held","addons/vulpine")==0);
    land();
    assert(notices==1 && lm::find(k)->good==3 && disk()==saved);
    // A new load of the same map must try storage again.
    const auto firstLevel=gateTime::level;
    ++gateTime::level;
    lm::sync();assert(!lm::table.writeFailed && lm::find(k)->good==1);
    land();assert(lm::find(k)->good==2 && disk()!=saved);
    saved=disk();
    if(geteuid()!=0){
        for(const bool directory:{true,false}){
            const char* lock=directory?"addons/vulpine":path.c_str();
            struct stat original{};
            assert(stat(lock,&original)==0);
            assert(chmod(lock,directory?0555:0444)==0);
            ++gateTime::level;
            lm::sync();assert(lm::find(k)->good==2);
            int before=notices;
            land();land();
            assert(chmod(lock,original.st_mode&0777)==0);
            assert(lm::table.writeFailed && lm::find(k)->good==4);
            assert(notices==before+1 && disk()==saved);
        }
        puts("Read-only plugin directory and read-only launch file passed");
    }
    gateTime::level=firstLevel;
    auto memoryOn=g_engfuncs.pfnCVarGetFloat;
    g_engfuncs.pfnCVarGetFloat=[](const char*){return 0.f;};
    lm::sync();assert(!lm::table.persistent && !lm::find(k));
    land();land();assert(lm::find(k)->good==2 && disk()==saved);
    g_engfuncs.pfnCVarGetFloat=memoryOn;
    g_engfuncs.pfnServerPrint=print;
    lm::sync();assert(lm::find(k)->good==2 && !lm::table.writeFailed);
    lm::table.signature++;lm::table.rows[0]={};lm::load();assert(!lm::find(k));
    g_engfuncs.pfnCVarGetFloat=nullptr;g_engfuncs.pfnGetGameDir=nullptr;
    lm::sync();assert(!lm::table.persistent && !lm::find(k));
    puts("Launch memory tests passed");
 }
 flat=false;
 edict_t e{},old{},g{};make(0,9,0,1);auto b=bots;
 e.v.origin=old.v.origin=Vector(0,0,0);g.v.origin=Vector(850,0,0);
 std::string names(dust?"dustbowl":"floodgate_b4");
 size_t dOfs=names.size()+1;names.push_back(0);names+="building_dispenser";size_t model=names.size()+1;
 names.push_back(0);names+="models/sentry3.mdl";world.pStringBase=names.data();
 int post=-1;for(int i=0;i<num_waypoints;i++)if((waypoints[i].flags&W_FL_TFC_SENTRY) && WaypointAvailable(i,1) && VulpinePost(i,1)){post=i;break;}
 if(post<0)post=vulpine::profiles::map.goal[0];
 e.v.health=g.v.health=old.v.health=150;e.v.team=2;e.v.owner=b->pEdict;
 e.v.classname=dOfs;old.v.model=g.v.model=model;g.v.max_health=150;
 b->current_wp=post;b->sentryWaypoint=post;b->sentry_edict=&old;b->has_sentry=b->has_dispenser=true;b->dispenser_edict=&e;
 recentBuilds[0]={b->pEdict,b->pEdict->serialnumber,redGoal(b),post,-1,vulpineGraphRevision,9,false,true,&old,old.serialnumber};
 command.clear();retireGateDepot(b);
 assert(trail[0].unit==&e && command.empty());
 printf("device post %d live %d gate %d stored %d sent %d\n",post,liveGun(b),gateDuty(b),trail[0].unit==&e,!command.empty());
 // The actual removal callback clears the sentry pointer. No fallback
 // gun has been built. A living teammate still blocks the explosion.
 noteLoss(b);b->has_sentry=false;b->sentry_edict=nullptr;
 other.v.team=2;other.v.health=100;other.v.origin=e.v.origin;world.maxClients=1;
 retireGateDepot(b);assert(command.empty() && trail[0].retiring);
 world.maxClients=0;b->last_spawn_time=b->f_think_time;b->f_think_time+=.4f;
 retireGateDepot(b);assert(command=="detdispenser" && b->has_dispenser);
 command.clear();retireGateDepot(b);assert(command.empty());
 b->f_think_time+=1.1f;retireGateDepot(b);assert(command=="detdispenser");command.clear();
 // Engine confirmation, then a different unit in a reused edict slot.
 b->has_dispenser=false;b->dispenser_edict=nullptr;retireGateDepot(b);
 b->sentry_edict=&g;b->has_sentry=true;g.v.health=72;
 recentBuilds[0].gate=false;recentBuilds[0].gun=&g;
 b->f_think_time+=1.1f;retireGateDepot(b);assert(command.empty() && trail[0].retiring);
 e.serialnumber++;b->dispenser_edict=&e;b->has_dispenser=true;g.v.health=150;
 retireGateDepot(b);assert(command.empty() && !trail[0].unit);
 puts("Gate depot cleared on gun loss without a second gun, ally delay, retry and fallback protected");

 // Regression for a retreat that advanced back inside 700 units when
 // one of two overlapping warning entities expired.
 assert(stayOutsideBlast(835,3.6f) && !stayOutsideBlast(690,3.6f) && !stayOutsideBlast(835,1.f));
 // Only bot 0 heard the fuse. Bot 1 is warned by 0. Bot 2, just beyond
 // 0's reach, must not learn about it through a second relay from 1.
 for(auto& item:bots)item.is_used=false;
 for(int i=0;i<4;i++){
   make(i,5,0,i==3?1:0);
   bots[i].pEdict->v.origin=Vector(i==3?640.f:800.f+415.f*i,0,0);
   for(auto& a:heard[i])a={};
 }
 world.time=10;world.pStringBase="a\0detpack";
 edict_t charge{};charge.v.classname=2;charge.v.owner=bots[3].pEdict;
 g_engfuncs.pfnTraceLine=[](const float*,const float*,int,edict_t*,TraceResult* tr){tr->flFraction=1;};
 auto aware=[](int i){for(auto& w:heard[i])if(activeWarning(w,bots+i,10))return true;return false;};
 detSound(&charge,"weapons/mine_charge.wav",1);
 assert(aware(0) && aware(1) && !aware(2) && !aware(3));
 for(auto& a:heard[1])a={};
 g_engfuncs.pfnTraceLine=[](const float*,const float*,int,edict_t*,TraceResult* tr){tr->flFraction=.4f;};
 detSound(&charge,"weapons/mine_charge.wav",1);
 assert(aware(0) && !aware(1));
 {
    auto prev=assembly;assembly=GateGroup{};assembly.level=gateTime::level;assembly.home=gateOrigin();
    assembly.count=1;edict_t door{};door.v.solid=SOLID_BSP;
    assembly.doors[0]={&door,0,{-8,-144,-32},{8,144,204},{1,0,0}};
    bots[3].pEdict->v.playerclass=TFC_CLASS_DEMOMAN;
    g_engfuncs.pfnTraceLine=[](const float*,const float*,int,edict_t*,TraceResult* tr){tr->flFraction=1;};
    charge.v.origin={40,0,0};
    for(int j=TFC_CLASS_SCOUT;j<=TFC_CLASS_ENGINEER;j++){
       for(auto& alarms:heard)for(auto& a:alarms)a={};
       bots[0].pEdict->v.playerclass=j;
       detSound(&charge,"weapons/mine_charge.wav",1);
       assert(aware(0)==(j!=TFC_CLASS_SNIPER) && aware(1) && !aware(2) && !aware(3));
    }
    for(auto& a:heard[0])a={};
    bots[0].pEdict->v.playerclass=TFC_CLASS_SNIPER;
    charge.v.origin={342,0,0};detSound(&charge,"weapons/mine_charge.wav",1);
    assert(aware(0));assembly=prev;
    puts("Blue gate detpack warnings checked for nine classes, relay and off-gate charge");
 }
 {
    auto fn=g_engfuncs.pfnPEntityOfEntIndex;int count=world.maxClients;
    g_engfuncs.pfnPEntityOfEntIndex=[](int i)->edict_t*{return &people[i-1];};
    world.maxClients=5;
    for(int team:{0,1}){
       make(0,TFC_CLASS_SPY,0,team);make(1,TFC_CLASS_PYRO,0,team);
       make(2,TFC_CLASS_ENGINEER,0,1-team);make(3,TFC_CLASS_PYRO,0,1-team);make(4,TFC_CLASS_PYRO,0,1-team);
       for(int i=0;i<5;i++)people[i].v.flags=i==2?FL_CLIENT:FL_FAKECLIENT;
       people[3].free=1;people[4].v.flags|=FL_SPECTATOR;
       assert(disguiseChoice(bots)==TFC_CLASS_ENGINEER);
       people[2].v.playerclass=TFC_CLASS_MEDIC;people[3].free=0;
       assert(enemyUniforms(bots)==((1u<<TFC_CLASS_MEDIC)|(1u<<TFC_CLASS_PYRO)));
       people[3].v.team=0;people[2].v.team=6;assert(!disguiseChoice(bots));
    }
    world.maxClients=count;g_engfuncs.pfnPEntityOfEntIndex=fn;
    puts("Spy disguises on both teams tracked players, switches, spectators and departures");
 }
 puts("Warning relay, wall, friendly and chain checks passed");
 // Flat test lane, no gun waypoint and no assigned enemy required.
 {
   g_engfuncs.pfnTraceLine=nullptr;
   for(auto& it:bots)it.is_used=false;
   shut=shutHull=testWall=hole=botdontshoot=false;flat=canWalk=true;spyScene=0;
   gunEnt=teleEnt=shootFlag=rocketEnt=dispEnt=sgBase=hit=pipeEnt=series=nullptr;
   pipes=seriesN=world.maxClients=0;bot_use_grenades=2;
   gateTime::beginMap("lane5");world.pStringBase="lane5";world.time=60;
   state[0]={};state[1]={};assembly=GateGroup{};
    auto& b=bots[0];auto& v=people[0].v;auto& m=state[0];
    auto setup=[&](int cls,int at,int tm){
        reset(0,cls,at);b.current_team=tm;v.team=tm+1;v.flags=FL_ONGROUND;
        b.f_max_speed=v.maxspeed=275;v.armorvalue=110;b.branch_waypoint=-1;b.goto_wp=-1;
        b.f_think_time=60;command.clear();forwardDir=Vector(1,0,0);
        lives[0]={};syncLevel(&b);
    };
#include "sentry_throw.inc"
   {
     const auto* oldNames=world.pStringBase;
     std::string names="lane5";
     auto tag=[&](const char* s){names.push_back(0);int k=int(names.size());names+=s;return k;};
     const int gun=tag("building_sentrygun"),depot=tag("building_dispenser"),
       pad=tag("building_teleporter"),model=tag("models/sentry3.mdl");
     world.pStringBase=names.data();
     const int slot=weapon_defs[TF_WEAPON_SPANNER].iAmmo1;
     weapon_defs[TF_WEAPON_SPANNER].iAmmo1=3;
     for(int team:{0,1})for(int type:{gun,depot,pad}){
       setup(TFC_CLASS_ENGINEER,0,team);serviceTrips[0]={};waves[0]={};pads[0]={};
       v.origin=Vector(0,0,36);v.view_ofs=Vector(0,0,9);b.current_wp=b.sentryWaypoint=-1;
       b.current_weapon.iId=TF_WEAPON_SPANNER;b.m_rgAmmo[3]=100;b.sentry_ammo=160;
       edict_t own{},other{},builder{},wall{};
       b.sentry_edict=&own;b.has_sentry=true;own.v.health=216;own.v.model=model;
       own.v.origin=Vector(0,38,30);own.v.classname=gun;own.v.team=team+1;
       builder.v.flags=FL_CLIENT;builder.v.team=team+1;
       other.v.team=team+1;other.v.classname=type;other.v.health=40;other.v.owner=&builder;
       other.v.origin=Vector(40,0,type==pad?5:27);
       if(type==gun){gunEnt=&other;other.v.model=model;}
       else if(type==depot)dispEnt=&other;
       else teleEnt=&other;
       boxGun=&other;
       other.v.absmin=other.v.origin-Vector(11,11,5);other.v.absmax=other.v.origin+Vector(11,11,5);
       forwardDir=(other.v.origin-v.origin-v.view_ofs).Normalize();
       b.goto_wp=11;b.branch_waypoint=2;b.f_move_speed=160;b.f_side_speed=25;
       v.button=0;
       assert(fieldRepair(&b,true) && (v.button&IN_ATTACK) && (v.button&IN_DUCK));
       assert(serviceTrips[0].slot==3 && !b.f_move_speed && !b.f_side_speed && b.goto_wp==11 &&
              b.branch_waypoint==2 && b.sentry_edict==&own);
       auto step=[&](){v.button=0;b.f_think_time+=.45f;return fieldRepair(&b,true);};
       own.v.health-=12;
       assert(!step() && !(v.button&IN_ATTACK) && serviceTrips[0].slot<0);
       own.v.health=216;assert(step());other.serialnumber++;assert(!step());
       if(type==depot){
          // Finished TFC dispensers may have no owner, team or colour.
          other.v.team=0;other.v.owner=nullptr;
          assert(!step());
          auto& mate=bots[1];mate.is_used=true;mate.pEdict=&builder;mate.current_team=team;
          builder.v.playerclass=TFC_CLASS_ENGINEER;
          mate.has_dispenser=true;mate.dispenser_edict=&other;
          assert(step() && (v.button&IN_ATTACK));
          builder.v.team=2-team;mate.current_team=1-team;assert(!step());
          builder.v.team=team+1;mate.is_used=false;mate.pEdict=nullptr;
          mate.has_dispenser=false;mate.dispenser_edict=nullptr;other.v.owner=&builder;
       }
       other.v.team=2-team;assert(!step());other.v.team=1+team;
       builder.v.team=2-team;assert(!step());builder.v.team=1+team;
       own.v.origin.y=92;assert(!step());own.v.origin.y=38;
       b.sentry_ammo=10;assert(!step());b.sentry_ammo=160;
       b.m_rgAmmo[3]=10;assert(!step());b.m_rgAmmo[3]=100;
       other.v.origin.x=100;assert(!step());other.v.origin.x=40;
       secondGun=&wall;wall.v.absmin=Vector(12,-15,1);wall.v.absmax=Vector(18,15,68);
       assert(!step());secondGun=nullptr;assert(step());
       other.v.health=type==gun?216:type==depot?150:80;
       assert(!step() && !step() && !(v.button&IN_ATTACK));
       assert(b.goto_wp==11 && b.branch_waypoint==2 && b.sentry_edict==&own);
       gunEnt=teleEnt=dispEnt=boxGun=nullptr;serviceTrips[0]={};
     }
     weapon_defs[TF_WEAPON_SPANNER].iAmmo1=slot;world.pStringBase=oldNames;
     puts("Both teams repaired friendly sentries, dispensers and teleporters in reach and kept their own post.");
   }
   {
     auto base=world.pStringBase;
     world.pStringBase="lane5\0tf_weapon_normalgrenade\0tf_gl_pipebomb";
     static edict_t hazard{};
     auto old=g_engfuncs.pfnFindEntityInSphere;
     g_engfuncs.pfnFindEntityInSphere=[](edict_t* e,const float*,float)->edict_t*{return e?nullptr:&hazard;};
     for(int team:{0,1}){
        setup(3,0,team);v.origin=Vector(0,0,36);v.v_angle=Vector(0,0,0);m={};b.current_wp=-1;
        hazard={};hazard.v.classname=6;hazard.v.origin=Vector(-81,0,5);grenadeSteps[0]={};
        assert(evadeLoose(&b) && b.f_move_speed>0);
        hazard.v.flags=FL_KILLME;assert(!evadeLoose(&b));
        hazard.v.flags=0;b.f_think_time+=.15f;shutHull=true;
        assert(!evadeLoose(&b));shutHull=false;
        hazard.v.classname=6+sizeof("tf_weapon_normalgrenade");b.f_think_time+=.15f;
        assert(!evadeLoose(&b));
     }
     g_engfuncs.pfnFindEntityInSphere=old;world.pStringBase=base;
     puts("Both teams evade a rear grenade, reject a blocked step and ignore pipe clusters");
   }
   world.pStringBase="lane5\0building_teleporter";
   for(int tm:{0,1})for(int type:{W_FL_TFC_TELEPORTER_ENTRANCE,W_FL_TFC_TELEPORTER_EXIT}){
     setup(TFC_CLASS_SNIPER,0,tm);sightings[0]={};charges[0]={};
     edict_t pad{};teleEnt=&pad;pad.v.classname=6;
     pad.v.health=105;pad.v.iuser1=type;pad.v.origin=v.origin+Vector(96,0,-25);
     pad.v.team=2-tm;b.current_weapon.iId=TF_WEAPON_AUTORIFLE;
     weapon_defs[TF_WEAPON_AUTORIFLE].iAmmo1=0;b.m_rgAmmo[0]=38;
     forwardDir=(pad.v.origin+Vector(0,0,5)-v.origin-v.view_ofs).Normalize();
     hit=&pad;
     check(destroyExit(&b)&&(v.button&IN_ATTACK),"enemy entrance or exit is attacked");
     v.button=0;b.bot_has_flag=true;b.f_move_speed=260;
     check(shootPadInLane(&b,Vector(1,0,0)) && (v.button&IN_ATTACK) && b.f_move_speed==260,"carrier fires on the move");
     check(!shootPadInLane(&b,Vector(0,1,0)),"carrier does not turn aside");
     b.bot_has_flag=false;hit=nullptr;shut=true;
     check(!destroyExit(&b),"wall conceals pad");
     shut=false;pad.v.team=tm+1;b.f_think_time+=.3f;
     check(!destroyExit(&b),"never shoot own team's pad");
     pad.v.team=2-tm;team_allies[tm]=1<<(1-tm);b.f_think_time+=.3f;
     check(!destroyExit(&b),"never shoot an allied pad");
     team_allies[tm]=0;teleEnt=nullptr;
   }
   puts("Entrance, exit, carrier, friendly, allied and wall checks passed on both teams.");
   for(int tm:{0,1}){
      setup(TFC_CLASS_MEDIC,0,tm);
      int start=-1,goal=-1;
      for(int i=0;i<num_waypoints && start<0;++i){
          if(!WaypointAvailable(i,tm) || !route(i,i,tm))continue;
          for(int j=0;j<num_waypoints;j++)if(WaypointAvailable(j,tm) &&
             WaypointDistanceFromTo(i,j,tm)>1600 && route(i,j,tm)){
              start=i;goal=j;break;
          }
      }
      assert(start>=0);
      static edict_t one,two,otherSide;
      one=two=otherSide={};
      b.current_wp=start;v.origin=wp(start);
      for(auto* e:{&one,&two,&otherSide}){
        e->v.classname=6;e->v.team=tm+1;e->v.health=80;
        e->v.iuser1=W_FL_TFC_TELEPORTER_ENTRANCE;e->serialnumber=11;
      }
      one.v.origin=v.origin;two.v.origin=v.origin+Vector(18,0,0);
      otherSide.v.iuser1=W_FL_TFC_TELEPORTER_EXIT;
      auto find=g_engfuncs.pfnFindEntityByString;
      g_engfuncs.pfnFindEntityByString=[](edict_t* e,const char*,const char* key)->edict_t*{
        if(strcmp(key,"building_teleporter"))return nullptr;
        return !e?&one:e==&one?&two:e==&two?&otherSide:nullptr;
      };
      for(auto& pair:b.telePair)pair={};
      for(auto& pause:padPauses)pause={};
      make(1,TFC_CLASS_MEDIC,start,tm);
      auto& mate=bots[1];mate.is_used=true;mate.currentJob=0;
      mate.jobType[0]=JOB_USE_TELEPORT;mate.bot_has_flag=false;
      auto first=chooseEntrance(&b,goal,true);
      assert(first.pad==&one || first.pad==&two);
      rememberChoice(mate.job[0],first);
      auto second=chooseEntrance(&b,goal,true);
      assert(second.pad && second.pad!=first.pad && second.pad!=&otherSide);
      pauseEntrance(second.pad,b.f_think_time,4);
      assert(!chooseEntrance(&b,goal,true).pad);
      mate.is_used=false;
      assert(chooseEntrance(&b,goal,true).pad==first.pad);
      // A real player standing on the free pad also occupies it.
      const auto savedPlayer=other;world.maxClients=1;
      other.v.team=tm+1;other.v.health=90;other.v.deadflag=DEAD_NO;
      other.v.origin=first.pad->v.origin+Vector(0,0,30);
      assert(!chooseEntrance(&b,goal,true).pad);
      other.v.health=0;assert(chooseEntrance(&b,goal,true).pad==first.pad);
      world.maxClients=0;other=savedPlayer;
      b.f_think_time+=5;
      b.telePair[0]={&one,start,one.serialnumber,goal};
      b.telePair[1]={&two,start,two.serialnumber,goal};
      auto seen=chooseEntrance(&b,goal,false);
      assert(seen.pad && seen.goal==goal);
      pauseEntrance(seen.pad,b.f_think_time,4);
      auto alt=chooseEntrance(&b,goal,false);
      assert(alt.pad && alt.pad!=seen.pad);
      ++alt.pad->serialnumber;assert(!chooseEntrance(&b,goal,false).pad);
      --alt.pad->serialnumber;alt.pad->v.team=2-tm;
      assert(!chooseEntrance(&b,goal,true).pad);alt.pad->v.team=1+tm;
      mate.is_used=true;mate.pEdict->v.playerclass=TFC_CLASS_ENGINEER;
      mate.jobType[0]=JOB_NONE;mate.tpEntrance=alt.pad;mate.tpExit=nullptr;
      assert(!chooseEntrance(&b,goal,true).pad);mate.tpExit=&otherSide;
      assert(chooseEntrance(&b,goal,false).pad==alt.pad);
      b.bot_has_flag=true;assert(!chooseEntrance(&b,goal,true).pad);b.bot_has_flag=false;
      v.playerclass=TFC_CLASS_SPY;assert(!chooseEntrance(&b,goal,true).pad);
      mate.is_used=false;mate.tpEntrance=mate.tpExit=nullptr;
      g_engfuncs.pfnFindEntityByString=find;
      b.is_used=false;
   }
   puts("Blue and Red split across entrances on discovery and known shortcuts. Busy, retry, unpaired, stale, Spy and carrier checks passed.");
 }
#include "push_spacing.inc"
 // Check both tactical teams with a delayed sighting of an owned
 // charge. The short fuse starts at placement, not on observation.
 for(int tm=0;tm<2;tm++){
    make(0,TFC_CLASS_DEMOMAN,0,tm);
    auto& b=bots[0];b.currentJob=0;b.jobType[0]=JOB_DETPACK_WAYPOINT;
    b.job[0]={};b.job[0].waypoint=0;b.job[0].phase=1;
    state[0]={};packs[0]={};breachRequests[0]={};packEnt=nullptr;
    b.f_think_time=60;command.clear();
    assert(JobDetpackWaypoint(&b)==JOB_UNDERWAY && b.job[0].phase==2);
    assert(command=="+det5" && breachRequests[0].mine(&b));
    edict_t live{};live.v.owner=b.pEdict;live.v.origin=b.pEdict->v.origin-Vector(0,0,33);
    packEnt=&live;b.f_think_time=64.f;
    escapeDue(&b);
    assert(packs[0].guard.player==b.pEdict && packs[0].live==packEnt &&
           packs[0].fuse==5 && packs[0].until==68.f);
    live.v.flags=FL_KILLME;
    assert(!escapeDue(&b) && !packs[0].guard.player);
    packEnt=nullptr;
 }
 puts("Both teams requested +det5 for demolition, tracked a delayed confirmation and cleared a defused pack.");
}
