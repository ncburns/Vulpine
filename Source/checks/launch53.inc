// Modified for Vulpine on 2026-12-19.
// Synthetic player physics and pipe lifetimes over the BSP hulls.
// No impulses are applied by the plugin. Feed a rising frame, then a
// hypothetical flight frame, to test only the players' input decisions.
{
    auto& dem=bots[0];auto& runner=bots[1];
    boostTeam={};state[0]={};state[1]={};traps[0]={};
    reset(0,TFC_CLASS_DEMOMAN,home);reset(1,TFC_CLASS_MEDIC,home);
    for(auto* player:{&dem,&runner}){
        player->not_started=false;player->current_team=0;player->pEdict->v.team=1;
        player->pEdict->v.flags=FL_ONGROUND;player->f_max_speed=285;
        player->pEdict->v.maxspeed=285;player->branch_waypoint=-1;
    }
    auto& dv=dem.pEdict->v;auto& rv=runner.pEdict->v;
    dem.current_weapon.iId=TF_WEAPON_PL;dem.current_weapon.iClip=5;
    weapon_defs[TF_WEAPON_PL].iAmmo1=2;dem.m_rgAmmo[2]=15;
    command.clear();pipes=0;series=nullptr;seriesN=0;pipeEnt=nullptr;canWalk=true;
    dem.jobType[0]=JOB_PICKUP_FLAG;
    check(!teamPlay(&dem,home,cap),"pickup of loose flag takes priority");
    runner.bot_has_flag=true;
    check((usesDamLayout()?drive(&dem):universal(&dem)) && boostTeam.demo==&dem && state[0].assisting,
         "Blue volunteer joins through normal decision with held flag and stale pickup");
    dem.jobType[0]=JOB_NONE;
    auto& lane=boostTeam.lane;
    const Vector initial=lane.center;
    const Vector roll=lane.dir*9.f;
    std::cout<<"Assist "<<(usesDamLayout()?"B3 ":"Dust ")<<stage+1<<" via "<<lane.node
        <<" route "<<WaypointDistanceFromTo(home,lane.node,0)<<" + "<<WaypointDistanceFromTo(lane.node,cap,0)
        <<" range "<<(wp(cap)-lane.floor).Length2D()<<" peak "<<lane.peak<<" trigger "<<lane.offset<<std::endl;
    dem.current_wp=lane.via;dv.origin=lane.post-Vector(0,0,18);dv.view_ofs.z=12;
    dv.flags=FL_ONGROUND|FL_DUCKING;
    auto tick=[&](float seconds){
        dem.f_think_time+=seconds;runner.f_think_time=dem.f_think_time;
        dv.button=rv.button=0;command.clear();
    };
    edict_t mines[4]{};series=mines;
    auto& r=traps[0];
    for(int i=0;i<lane.count;i++){
        tick(.13f);forwardDir=Vector(0,0,1);
        check(teamPlay(&dem,home,cap) && !(dv.button&IN_ATTACK),"assist lines up");
        forwardDir=(look-dv.origin-dv.view_ofs).Normalize();
        tick(.03f);
        check(teamPlay(&dem,home,cap) && (dv.button&IN_ATTACK) && r.shotAt>=0,"assist crouched shot");
        mines[i].serialnumber=5+i;mines[i].v.owner=dem.pEdict;
        mines[i].v.origin=lane.center+roll+Vector(i*2-(lane.count-1),0,0);
        mines[i].v.flags=FL_ONGROUND;
        ++seriesN;++pipes;tick(.49f);
        check(teamPlay(&dem,home,cap) && boostTeam.ready<0 && !(dv.button&IN_ATTACK),"hold pending stable set");
        tick(.19f);
        check(teamPlay(&dem,home,cap) && !(dv.button&IN_ATTACK),"no duplicate shot");
        if(i==lane.count-2){
            const auto pair=boostTeam;const auto rBot=runner;const auto view=rv;const auto aim=look;
            runner.current_wp=lane.node;rv.origin=lane.floor-lane.dir*105;rv.velocity=lane.dir*240;
            check(teamPlay(&runner,home,cap) && boostTeam.runner==&runner &&
                  !(rv.button&IN_JUMP) && boostTeam.fire<0,"join early and hold for the final pipe");
            boostTeam=pair;runner=rBot;rv=view;look=aim;
        }
    }
    tick(.18f);
    check(teamPlay(&dem,home,cap) && boostTeam.ready>=0 && !(dv.button&IN_ATTACK),"verified cluster, stop firing");
    tick(.30f);check(teamPlay(&dem,home,cap),"wait for carrier");
    check((lane.center-initial-roll).Length()<1.f,"use measured cluster center after a small roll");
    tick(.03f);dem.f_blinded_time=dem.f_think_time+.24f;
    check(!teamPlay(&dem,home,cap) && boostTeam.demo==&dem && !boostTeam.runner &&
          command.empty(),"short interruption leaves the settled set untouched");
    tick(.30f);check(teamPlay(&dem,home,cap) && boostTeam.ready>=0,"resume with verified launch cluster");
    {
        auto prev=other;const int count=gpGlobals->maxClients;gpGlobals->maxClients=1;
        other={};auto& hv=other.v;hv.flags=FL_CLIENT;hv.movetype=MOVETYPE_WALK;
        hv.team=1;hv.health=100;hv.solid=SOLID_SLIDEBOX;
        hv.origin=lane.floor+lane.dir*lane.offset+Vector(0,0,15);
        hv.velocity=lane.dir*285+Vector(0,0,225);
        const float stamp=dem.f_think_time;
        check(!humanPulse(boostTeam,stamp),"human crossing without jump");
        hv.button=IN_JUMP;
        check(humanPulse(boostTeam,stamp),"human voluntary launch on settled pipes");
        hv.team=2;check(!humanPulse(boostTeam,stamp),"opponent never accepted");
        hv.team=1;hv.flags|=FL_FAKECLIENT;check(!humanPulse(boostTeam,stamp),"fake client cannot request human launch");
        hv.flags=FL_CLIENT;hv.velocity=lane.dir*(-285)+Vector(0,0,225);
        check(!humanPulse(boostTeam,stamp),"human wrong direction");
        other=prev;gpGlobals->maxClients=count;
    }
#include "assist_frames.inc"
#include "assist57.inc"
    runner.current_wp=lane.node;runner.bot_has_flag=true;
    rv.origin=lane.floor-lane.dir*105;rv.velocity=lane.dir*285;
    check((usesDamLayout()?drive(&runner):universal(&runner)) && state[1].assisting &&
          !(rv.button&IN_JUMP),"take runway through actual bot decision, no early jump");
    tick(.04f);
    rv.origin=lane.floor+lane.dir*(lane.offset-18);
    check(teamPlay(&runner,home,cap) && (rv.button&IN_JUMP),"carrier commands jump in window");
    check(!canPulse(boostTeam,dem.f_think_time),"no ground detonation");
    tick(.062f);
    rv.flags=0;rv.velocity.z=225;
    rv.origin=lane.floor+lane.dir*lane.offset+Vector(0,0,15);
    check(teamPlay(&runner,home,cap) && !(rv.button&IN_JUMP),"release jump");
    float now=dem.f_think_time;
    check(canPulse(boostTeam,now),"clean rising frame");
    --seriesN;check(!canPulse(boostTeam,now),"missing pipe");++seriesN;
    mines[1].v.velocity.x=95;check(!canPulse(boostTeam,now),"rolling pipe");mines[1].v.velocity.x=0;
    mines[lane.count].v.owner=dem.pEdict;++seriesN;check(!canPulse(boostTeam,now),"extra remote pipe");--seriesN;
    runner.bot_has_flag=false;check(!canPulse(boostTeam,now),"carrier dropped it");runner.bot_has_flag=true;
    rv.velocity.z=-35;check(!canPulse(boostTeam,now),"descending jump");rv.velocity.z=225;
    auto actual=rv.origin;rv.origin=actual+Vector(lane.dir.y*52,-lane.dir.x*52,0);
    check(!canPulse(boostTeam,now),"sideways");rv.origin=actual;
    check(!canPulse(boostTeam,now+1),"late pulse");
    check((usesDamLayout()?drive(&dem):universal(&dem)) && command=="detpipe" && boostTeam.fire>=0,"one owner detonation");
    series=nullptr;seriesN=pipes=0;
    tick(.04f);
    rv.velocity=lane.dir*750+Vector(0,0,540);
    check(!teamPlay(&dem,home,cap) && command.empty(),"no repeat");
    check(teamPlay(&runner,home,cap) && (look-wp(cap)).Length()<1 && (rv.button&IN_DUCK),"air steering to active cap");
    tick(.3f);rv.flags=FL_ONGROUND;
    check(!teamPlay(&runner,home,cap) && !boostTeam.demo,"release on landing");
    runner.is_used=false;boostTeam={};state[0]={};state[1]={};traps[0]={};
}
