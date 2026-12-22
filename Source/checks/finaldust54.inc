// SPDX-License-Identifier: GPL-2.0-or-later
// Real flat pad, rim, slope and bridge coordinates.
if(stage==2){
    for(auto where:{Vector(544,768,12),Vector(470,810,12),Vector(611,820,12),Vector(544,850,12),
                    Vector(552,609,12),Vector(544,440,12),Vector(760,761,38),Vector(320,765,38),
                    Vector(544,360,12),Vector(544,250,12)}){
        reset(0,TFC_CLASS_DEMOMAN,237);b.current_team=1;b.mission=ROLE_DEFENDER;
        b.f_max_speed=280;b.current_weapon.iId=TF_WEAPON_PL;b.current_weapon.iClip=6;
        b.m_rgAmmo[2]=24;weapon_defs[TF_WEAPON_PL].iAmmo1=2;
        auto& v=b.pEdict->v;v.team=2;v.flags=FL_ONGROUND;
        watch[0]={};traps[0]={};vulpine::profiles::carried[0]={};state[0]={};packs[0]={};
        series=nullptr;pipes=seriesN=0;command.clear();
        edict_t drop{};drop.v.origin=where;drop.v.solid=SOLID_TRIGGER;
        vulpine::profiles::remember(&drop,0);check(vulpine::profiles::defenseItem(&b,&drop),"refresh Dustbowl flag");
        auto& u=watch[0];auto& p=u.place;auto& r=traps[0];
        bool started=guardOther(&b);
        bool path=p.picked && indexOK(p.via) && route(b.current_wp,p.via,1) && firingWalk(&b,wp(p.via),p.pose);
        std::cout<<"Dust 3 drop "<<where.x<<","<<where.y<<" start "<<started<<" via "<<p.via<<" final walk "<<path
                 <<" stand "<<p.pose.x<<","<<p.pose.y<<","<<p.pose.z<<" range "<<(p.pose-where).Length2D()<<std::flush;
        check(path && started && p.local && u.flag==&drop,"route from final Dustbowl pad to verified post");
        check((p.pose-where).Length2D()>=flagMinimum && (p.pose-where).Length2D()<=maximumSetback,
              "keeps actual setback");
        check(p.pose.y>=350 && std::fabs(p.pose.x-544)>95,"stay off the central inbound lane");
        b.current_wp=p.via;v.origin=p.pose-Vector(0,0,18);v.view_ofs.z=12;v.flags|=FL_DUCKING;
        auto tick=[&](float dt){
            b.f_think_time+=dt;v.button=0;
            return guardOther(&b);
        };
        auto fire=[&](){
            forwardDir=Vector(0,0,1);tick(.025f);
            forwardDir=(look-v.origin-v.view_ofs).Normalize();tick(.025f);
            return (v.button&IN_ATTACK) && r.shotAt>=0;
        };
        bool shot=fire();std::cout<<" shot "<<shot<<" angle "<<r.shot.pitch;
        check(shot && (r.desired-r.base).Length2D()<.1f,"first confirmed aim at the flag");
        if(shot){
            {
                const auto beforeItem=vulpine::profiles::carried[0];const auto beforeRoll=flagRoll(&b);
                auto before=u;auto was=r;auto snap=b;auto original=v;auto prior=forwardDir;
                const auto post=p.pose;
                edict_t volley[6]{};series=volley;seriesN=pipes=0;
                // Five close landings and one stray from an otherwise
                // good position. Advance only game time and real entities.
                for(int k=0;k<6;k++){
                    auto& shot=volley[k];shot.v.owner=b.pEdict;shot.serialnumber=40+k;
                    shot.v.origin=r.base+Vector(k==1?85:3*k,0,0);shot.v.flags=FL_ONGROUND;
                    seriesN=pipes=k+1;
                    forwardDir=Vector(0,0,1);
                    tick(.29f);
                    check(command.empty(),"no cleanup detonation during the volley");
                    if(k==5)break;
                    check(!p.retreat && p.picked && !p.tries && (p.pose-post).Length()<1,
                          "keep the same accurate Dustbowl post across a single miss");
                    tick(.42f);
                    check(fire() && b.f_move_speed==0 && b.f_side_speed==0,
                          "resume crouched fire on the next launcher cycle");
                }
                check(p.count==5 && p.retreat && indexOK(p.cover) && !(v.button&IN_ATTACK),
                      "break for cover on the fifth close landing");
                auto hide=p.hide;
                b.current_wp=p.cover;v.origin=p.hide-Vector(0,0,18);
                for(int frame=0;frame<28;frame++){
                    check(tick(.25f) && command.empty() && p.retreat && (p.hide-hide).Length()<1 &&
                          !(v.button&IN_ATTACK) && b.f_move_speed==0 && b.f_side_speed==0,
                          "hold the trap in cover past the normal sighting timeout");
                }
                u=before;r=was;b=snap;v=original;forwardDir=prior;
                vulpine::profiles::carried[0]=beforeItem;flagRoll(&b)=beforeRoll;
                series=nullptr;seriesN=pipes=0;
            }
            Vector old=p.pose;
            edict_t miss{};miss.v.owner=b.pEdict;miss.v.origin=r.base+r.shot.line*63;
            miss.v.flags=FL_ONGROUND;miss.serialnumber=10;series=&miss;seriesN=pipes=1;
            tick(.59f);tick(.12f);
            std::cout<<" next "<<(p.pose-old).Length2D()<<" via "<<p.via<<" shot2 ";
            check(p.picked && indexOK(p.via) && (p.pose-old).Length2D()>32 &&
                  route(b.current_wp,p.via,1) && firingWalk(&b,wp(p.via),p.pose),
                  "move to a different routed stance after a long shot");
            if(p.picked && indexOK(p.via)){
                b.current_wp=p.via;v.origin=p.pose-Vector(0,0,18);bool again=fire();std::cout<<again;
                check(again,"issue a corrected shot");
            }
            series=nullptr;pipes=seriesN=0;
        }
        std::cout<<std::endl;
        // All eight slots occupied, but four are still out on the old
        // apron. The four on the flag still protect the pickup.
        edict_t oldSet[8]{};
        for(int k=0;k<8;++k){
            auto& m=oldSet[k];m.serialnumber=55+k;m.v.owner=b.pEdict;
            m.v.origin=r.base+Vector(0,k<4?0:-90,0);m.v.flags=FL_ONGROUND;
        }
        series=oldSet;seriesN=pipes=8;r.shotAt=-1;r.nextShot=0;
        r.nextDet=0;command.clear();v.origin=p.pose-Vector(0,0,18);
        if((v.origin-oldSet[7].v.origin).Length()>195){
            tick(.5f);check(command.empty() && p.retreat && p.count==4,"save the useful half-set and take cover");
        }
        series=nullptr;seriesN=pipes=0;
        watch[0]={};traps[0]={};vulpine::profiles::carried[0]={};
    }
}
