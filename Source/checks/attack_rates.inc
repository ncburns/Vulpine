// SPDX-License-Identifier: GPL-2.0-or-later
// Optional matched trials. Start each healthy attacker with a fresh inventory
// at the same directed approach sites. Inject the planned run-up and velocity.
// Count the real jump input and shot/release, not just a successful plan.
static void attackTrials(int stage,int start,int cap){
    using namespace vulpine::ai;
    if(!std::getenv("VULPINE_ATTACK_TRIALS"))return;
    const int clients=world.maxClients,use=bot_use_grenades;
    const bool quiet=botdontshoot;
    world.maxClients=0;bot_use_grenades=2;botdontshoot=false;
    for(bool carrying:{false,true})for(int cls:{TFC_CLASS_SCOUT,TFC_CLASS_MEDIC,TFC_CLASS_DEMOMAN,
                                               TFC_CLASS_SOLDIER,TFC_CLASS_SPY,TFC_CLASS_PYRO}){
        int sample=0,planned=0,count[4]={};
        for(int i=0;i<num_waypoints;i++){
            if(!normal(i) || !vulpine::profiles::usable(i,0) || !route(start,i,0) || !route(i,cap,0))continue;
            int next=WaypointRouteFromTo(i,cap,0);
            if(!indexOK(next) || i==next || (wp(i)-wp(next)).Length2D()<10)continue;
            if((wp(cap)-wp(i)).Length()+(wp(i)-wp(start)).Length()>(wp(cap)-wp(start)).Length()+1750)continue;
            ++sample;
            reset(0,cls,i);auto& b=bots[0];auto& v=b.pEdict->v;
            b.current_team=0;b.branch_waypoint=-1;b.goto_wp=cap;v.team=1;
            b.mission=ROLE_ATTACKER;b.bot_has_flag=carrying;b.f_think_time=35;
            v.flags=FL_ONGROUND;b.f_max_speed=400;
            v.maxspeed=cls==TFC_CLASS_SCOUT?400:cls==TFC_CLASS_MEDIC?320:
                cls==TFC_CLASS_SOLDIER?240:cls==TFC_CLASS_DEMOMAN?280:300;
            v.health=cls==TFC_CLASS_SCOUT?75:cls==TFC_CLASS_MEDIC?90:cls==TFC_CLASS_SOLDIER?100:90;
            v.armorvalue=cls==TFC_CLASS_SCOUT?50:cls==TFC_CLASS_MEDIC?100:cls==TFC_CLASS_SOLDIER?200:120;
            b.grenades[0]=b.grenades[1]=2;
            if(cls==TFC_CLASS_SOLDIER){b.current_weapon.iId=TF_WEAPON_RPG;b.current_weapon.iClip=3;}
            v.velocity=(wp(next)-wp(i)).Normalize()*v.maxspeed;
            Move m{};m.stage=stage;m.goal=usesDamLayout()?-1:cap;m.team=0;
            command.clear();
            if(!canBoost(&b))continue;
            bool taken=carrying?directCap(&b,m):routeLaunch(&b,m,cap);
            if(!taken)continue;
            ++planned;
            bool timed=m.boost!=Rocket,rocket=m.boost==Rocket || m.boost==Combo;
            const int type=m.boost;
            b.current_wp=m.from;v.origin=m.start;
            Vector ahead=launchAim(m,wp(m.land))-v.origin;ahead.z=0;
            v.velocity=ahead.Normalize()*v.maxspeed;
            if(timed)b.f_think_time=m.prime+concTime(wp(m.land)-v.origin)+.01f;
            if(!jumpRun(&b,m) || !(v.button&IN_JUMP) || m.mode!=Air)continue;
            v.flags=0;v.origin.z+=6;b.f_think_time+=.06f;
            if(!jumpRun(&b,m) || (rocket && !(m.shot && (v.button&IN_ATTACK))))continue;
            if(timed){b.f_think_time=m.prime+4.10f;jumpRun(&b,m);if(m.held)continue;}
            ++count[type];
        }
        std::cout<<"BOOST "<<STRING(world.mapname)<<" "<<stage+1<<" "<<carrying<<" "<<cls
                 <<" "<<sample<<" "<<planned;
        for(int n:count)std::cout<<" "<<n;
        std::cout<<std::endl;
    }
    bot_use_grenades=use;botdontshoot=quiet;world.maxClients=clients;command.clear();
}
