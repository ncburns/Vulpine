// SPDX-License-Identifier: GPL-2.0-or-later
// The BSP harness includes the solid walls. Supply the nonsolid ladder
// entities and simulate attachment, water level, and client input at 25 Hz.
static void shoreChecks(){
    using namespace vulpine::ai;
    for(int id:{3,57,58,68,72,73,7,128,129,209,210})pathProbe(0,id);
    edict_t brushes[7]{};
    bankLadders=brushes;bankCount=0;
    for(float x:{-2932.f,-1868.f,-412.f,-248.f})for(float y:{-190.f,-954.f,1462.f}){
        if((x==-248)!=(y==1462))continue;
        auto& l=brushes[bankCount++].v;
        l.absmin=Vector(x-26,y-2,-2156);l.absmax=Vector(x+26,y+2,-1980);
    }
    const auto save=bots[0];const auto saved=people[0];auto& b=bots[0];auto& v=people[0].v;
    const auto before=state[0];auto oldLook=look;
    int total=0,safe=0,rungs=0,ramps=0,joined=0;
    auto trial=[&](float x,float y,int team,int cls,int kind){
        ++total;reset(0,cls,team?57:58);b.current_team=team;v.team=team+1;
        b.f_max_speed=400;b.goto_wp=y< -572?57:58;b.branch_waypoint=-1;
        v.origin=Vector(x,y,-2119.875f);v.movetype=MOVETYPE_WALK;v.flags=FL_ONGROUND;
        v.watertype=CONTENTS_WATER;v.waterlevel=2;b.currentJob=0;
        banks[0]={};state[0]=Move{};auto& s=banks[0];
        int tick=0;bool attached=false,climbed=false,usedRamp=false;int exit=-1;
        if(kind==3){v.movetype=MOVETYPE_FLY;v.flags=0;attached=true;}
        if(kind==4){
            v.watertype=CONTENTS_SLIME;check(!shoreAim(&b),"keep hazard recovery in control");
            v.watertype=CONTENTS_WATER;
            auto& m=state[0];m.player=b.pEdict;m.spawn=b.last_spawn_time;m.mode=Plant;
            check(!shoreAim(&b),"do not pull a Demoman off the underwater grate");
            m={};
        }
        for(;tick<345;tick++){
            b.f_think_time+=.04f;v.button=IN_JUMP;
            if(!shoreAim(&b))break;
            if(s.step==Bank::Join){exit=s.join;break;}
            Vector line=look-v.origin-v.view_ofs;
            v.v_angle.y=std::atan2(line.y,line.x)*57.29578f;
            shoreInput(&b);
            const float yaw=v.v_angle.y*.01745329252f;
            Vector dir(std::cos(yaw),std::sin(yaw),0);
            Vector cmd=dir*b.f_move_speed+Vector(dir.y,-dir.x,0)*b.f_side_speed;
            Vector next=v.origin+cmd*.04f;
            if(s.step==Bank::Climb && !attached){
                for(auto& l:brushes){
                    auto mid=(l.v.absmin+l.v.absmax)*.5f;
                    if(std::fabs(next.x-mid.x)<37 && std::fabs(next.y-mid.y)<19)attached=true;
                }
            }
            if(attached){
                climbed=true;
                if(v.movetype==MOVETYPE_FLY)check((v.button&IN_FORWARD) && !(v.button&IN_JUMP),"hold ladder without detaching");
                v.origin.z+=7.2f;v.flags=0;v.movetype=MOVETYPE_FLY;
                if(v.origin.z>=-1943.875f){v.origin.z=-1943.875f;attached=false;v.movetype=MOVETYPE_WALK;}
            }else{
                if(s.step==Bank::Walk && !s.ladder)usedRamp=true;
                Vector dz(0,0,18);
                if(!hullFree(b.pEdict,v.origin+dz,next+dz))break;
                TraceResult tr{};trace(next+dz,next-dz,1,1,b.pEdict,&tr);
                if(tr.flFraction<1){next.z+=18.125f-tr.flFraction*36;v.flags=FL_ONGROUND;}
                else if(!climbed)break;
                v.origin=next;
            }
            v.waterlevel=v.origin.z< -2100?2:v.origin.z< -2064?1:0;
        }
        if(exit>=0)joined++;else std::cerr<<"no link "<<x<<","<<y<<" to "<<v.origin.x<<","<<v.origin.y<<"\n";
        if(!v.waterlevel && (v.flags&FL_ONGROUND) && v.origin.z> -1945 && ((kind!=1 && kind!=3)||climbed) && (kind!=2||usedRamp)){
            ++safe;rungs+=climbed;ramps+=usedRamp;
        }else std::cerr<<"Bank miss "<<x<<","<<y<<" tick "<<tick<<" phase "<<s.step<<" ended "<<v.origin.x<<","<<v.origin.y<<","<<v.origin.z<<" entry "<<s.entry.x<<","<<s.entry.y<<" ledge "<<s.land.x<<","<<s.land.y<<"\n";
    };
    for(auto& brush:brushes){
        auto c=(brush.v.absmin+brush.v.absmax)*.5f;
        for(int tm:{0,1})trial(c.x+(tm?34:-28),c.y+(c.y< -572?85:-85),tm,tm?TFC_CLASS_ENGINEER:TFC_CLASS_SPY,1);
    }
    for(float y:{-534.f,-610.f})for(float x:{-1600.f,-1532.f,-1430.f})trial(x,y,0,TFC_CLASS_SPY,2);
    for(float x:{-3308.f,-3190.f,-2640.f,-2310.f,-1990.f,-1180.f,-812.f,-538.f})
        for(float y:{-225.f,-572.f,-918.f})trial(x,y,0,TFC_CLASS_SPY,0);
    for(float y:{-208.f,-936.f})trial(-1868,y,0,TFC_CLASS_SPY,3);
    trial(-1532,-572,0,TFC_CLASS_DEMOMAN,4);
    std::cout<<"Exit trials "<<safe<<"/"<<total<<" ladders "<<rungs<<" ramps "<<ramps<<" joins "<<joined<<std::endl;
    check(safe==total && joined==total && ramps>=6 && rungs>=16,"swim, climb, and rejoin the dry graph");
    bankLadders=nullptr;bankCount=0;b=save;people[0]=saved;state[0]=before;
    walks[0]={};autoClimbs[0]={};turns[0]={};banks[0]={};look=oldLook;
}
