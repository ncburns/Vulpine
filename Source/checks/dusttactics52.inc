// Modified for Vulpine on 2026-12-19.
// Exercise the actual Dustbowl graph and BSP for both stages of
// the attack decision: not at home, then at an open takeoff near the goal.
{
    const int cap=vulpine::profiles::map.goal[0],home=vulpine::profiles::map.home[0];
#include "dustpush53.inc"
#include "ladder53.inc"
#include "dustroutes53.inc"
#include "paths53.inc"
#include "det53.inc"
#include "launch53.inc"
#include "pickup54.inc"
#include "dust_recess.inc"
    for(int cls:{TFC_CLASS_SPY,TFC_CLASS_SOLDIER}){
        auto setRun=[&](int i){
            reset(0,cls,i);b.current_team=0;b.bot_has_flag=true;b.f_max_speed=cls==TFC_CLASS_SPY?300:240;
            auto& v=b.pEdict->v;v.team=1;v.maxspeed=b.f_max_speed;v.flags=FL_ONGROUND;
            v.health=cls==TFC_CLASS_SPY?90:100;v.armorvalue=cls==TFC_CLASS_SPY?100:200;
            b.grenades[0]=1;command.clear();
            if(cls==TFC_CLASS_SOLDIER){b.current_weapon.iId=TF_WEAPON_RPG;b.current_weapon.iClip=3;}
        };
        Move m{};m.goal=cap;m.team=0;
        setRun(home);
        if(cls==TFC_CLASS_SOLDIER){
            directCap(&b,m);check(!m.held && command.empty(),"no Blue frag out of Dustbowl spawn");
        }
        int starts=0;
        for(int i=0;i<num_waypoints;i++){
            if(!normal(i) || !vulpine::profiles::usable(i,0) || !route(home,i,0) || !route(i,cap,0) ||
               (wp(i)-wp(cap)).Length2D()>900 || !floorAt(&b,wp(i)))continue;
            setRun(i);m=Move{};m.goal=cap;m.team=0;
            if(!directCap(&b,m) || !m.direct)continue;
            check(m.carrying && m.land==cap && m.boost==(cls==TFC_CLASS_SPY?HandFrag:Rocket),
                  "Dustbowl live-cap jump choice");
            if(cls==TFC_CLASS_SPY){
                check(m.held==1 && command=="+gren1","Spy primes his primary frag");
                auto& v=b.pEdict->v;
                v.velocity=(launchAim(m,wp(m.land))-v.origin).Normalize()*runningSpeed(&b);
                b.f_think_time=m.prime+concTime(wp(m.land)-v.origin)+.01f;
            }
            check(jumpRun(&b,m) && (b.pEdict->v.button&IN_JUMP),"Dustbowl launch command");
            release(&b,m);++starts;
        }
        std::cout<<"Dustbowl "<<stage+1<<(cls==TFC_CLASS_SPY?" Spy frag":" Soldier rocket")
                 <<" direct cap launch positions "<<starts<<std::endl;
        check(starts>0,"Dustbowl reachable carrier approach");
    }
    reset(0,TFC_CLASS_DEMOMAN,stage==0?78:stage==1?191:237);
    b.current_team=1;b.mission=ROLE_DEFENDER;b.current_weapon.iId=TF_WEAPON_PL;b.current_weapon.iClip=6;
    auto& v=b.pEdict->v;v.team=2;v.flags=FL_ONGROUND;
    watch[0]={};traps[0]={};vulpine::profiles::carried[0]={};pipes=0;seriesN=0;
    edict_t item{};item.v.origin=wp(cap)-Vector(0,0,24);
    vulpine::profiles::remember(&item,0);
    const auto rest=item.v.origin;
    item.v.origin.x-=32;
    check(vulpine::profiles::defenseItem(&b,&item) && guardOther(&b) && watch[0].live &&
          !(v.button&IN_ATTACK),"select an initial lane for a nearby drop");
    item.v.origin.x+=20;item.v.velocity.x=95;b.f_think_time+=.05f;
    check(vulpine::profiles::defenseItem(&b,&item) && !guardOther(&b) && !watch[0].live &&
          !(v.button&IN_ATTACK),"release the old firing stance when the flag moves");
    item.v.origin=rest;item.v.velocity.x=0;b.f_think_time+=.1f;
    check(vulpine::profiles::defenseItem(&b,&item),"Dustbowl sighting of a dropped enemy flag");
    guardOther(&b);auto& p=watch[0].place;
    float d=(p.pose-item.v.origin).Length2D();
    std::cout<<"Dustbowl "<<stage+1<<" flag stance "<<d<<" via "<<p.via<<std::endl;
    check(p.picked && !p.retreat && d>=flagMinimum && d<=maximumSetback &&
        !(v.button&IN_ATTACK),"Dustbowl drop requires a distant firing lane");
    check(d>=349 && (p.origin-rest).Length2D()<.1f,"plan the full opening distance before any miss");
    v.origin=p.pose+(rest-p.pose).Normalize()*9;
    b.f_think_time+=.05f;guardOther(&b);
    check(!watch[0].settled && !(v.button&IN_ATTACK),"no early shot from inside the opening stance");
    v.origin=p.pose-Vector(0,0,18);v.view_ofs.z=12;v.flags|=FL_DUCKING;
    forwardDir=Vector(0,0,1);guardOther(&b);
    forwardDir=(look-v.origin-v.view_ofs).Normalize();
    b.f_think_time+=.05f;guardOther(&b);
    check((v.button&IN_ATTACK) && traps[0].shotAt>=0 &&
          (traps[0].desired-item.v.origin).Length2D()<.1f,"Dustbowl first shot targets the center");
    {
        int via=defendFromCover(&b,p,watch[0].post,watch[0].entry);
        check(indexOK(via) && !VulpineSpawnRoom(wp(via)) && !VulpineSpawnRoom(p.hide),
              "flag guard selects a field post outside all spawn groups");
        check(route(b.current_wp,via,1) && postView(&b,p,p.hide) &&
              (p.hide-p.origin).Length2D()<=watchRange,"reachable flag or approach watch");
        check(p.screen?crouchHidden(p.hide,p.watch):postView(&b,p,p.hide)==CrouchView,
              "hide from the primary lane or retain direct crouched sight");
        const auto prior=p.hide,from=v.origin;
        v.origin=prior-Vector(0,0,18);
        auto trial=p; trial.check=b.f_think_time-.2f;
        const float injured=b.f_injured_time;b.f_injured_time=b.f_think_time;
        check(exposedPost(&b,trial),"damage invalidates the shelter");
        defendFromCover(&b,trial,watch[0].post,watch[0].entry);
        check((prior-trial.hide).Length()>110 && postView(&b,trial,trial.hide) &&
              !spawnPost(&b,trial,trial.hide),"move to another valid watch after taking damage");
        v.origin=from;b.f_injured_time=injured;
        std::cout<<"Dustbowl cover stage "<<stage+1<<" via "<<via<<" corner "<<p.corner<<" primary screened "<<p.screen<<" range "<<(p.hide-item.v.origin).Length2D()<<std::endl;
    }
    {
        // Five close, dry, owned rounds are sufficient even with ammo
        // remaining. The sixth mock projectile is too far away to count.
        const Vector firingPost=p.pose;
        edict_t shots[6]{};series=shots;seriesN=pipes=6;
        for(int k=0;k<6;k++){
            shots[k].v.owner=b.pEdict;shots[k].v.flags=FL_ONGROUND;
            shots[k].v.origin=traps[0].base+Vector(k==5?75.f:float(4*k),0,0);
        }
        shots[4].v.velocity=Vector(32,0,0);
        v.button=0;b.f_think_time+=.4f;guardOther(&b);
        check(!traps[0].full && p.count==4,"no credit for rolling or distant shots");
        shots[4].v.velocity=Vector(0,0,0);
        v.button=0;b.f_think_time+=.21f;
        check(guardOther(&b) && traps[0].full && p.retreat && p.count==5 &&
              !(v.button&IN_ATTACK),"Dustbowl fifth close pipe releases the guard to cover");
        check(indexOK(p.cover) && !VulpineSpawnRoom(wp(p.cover)) && !VulpineSpawnRoom(p.pose),
              "actual five-pipe watch stays outside both teams' spawns");
        for(int k=0;k<6;k++){
            b.f_think_time+=.2f;v.button=0;
            check(guardOther(&b) && p.retreat && p.count==5 && !(v.button&IN_ATTACK),
                  "hold a five-pipe drop without refilling");
        }
        series=nullptr;seriesN=pipes=0;p.pose=firingPost;
    }
#include "dustpositions53.inc"
#include "finaldust54.inc"
    watch[0]={};traps[0]={};vulpine::profiles::carried[0]={};command.clear();
}
