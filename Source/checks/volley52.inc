// Modified for FoXBot FG5.4 Universal on 2026-12-19. See the accompanying change notes.
// SPDX-License-Identifier: GPL-2.0-or-later
// FG5.2. Feed back physical entity lifetimes, including overlapping
// trajectories and a mid-volley reload. Ballistics are not emulated.
for(bool dropped:{false,true}){
    int at=std::array<int,3>{90,244,478}[stage];
    setup(TFC_CLASS_DEMOMAN,dropped?at:approachPad(stage+3),1);
    auto& p=places[0];p={};auto& r=traps[0];
    b.current_weapon.iId=TF_WEAPON_PL;b.current_weapon.iClip=5;
    weapon_defs[TF_WEAPON_PL].iAmmo1=2;b.m_rgAmmo[2]=16;
    job_struct pad{};pad.waypoint=post;
    if(dropped){
        flag=edict_t{};flag.v.impulse=300+stage;flag.v.origin=wp(at)-Vector(0,0,24);
        shootFlag=&flag;observe(&b,&flag);
    }
    auto tick=[&](float dt){
        b.f_think_time+=dt;v.button=0;
        if(dropped)guard(&b,b.job[0]);else holdCap(&b,pad);
    };
    tick(.02f);
    const float range=(p.pose-r.base).Length2D();
    check(p.picked && range>=(dropped?flagMinimum:minimumSetback) && !(v.button&IN_ATTACK),
          "pick a safe dry lane before first shot");
    v.flags=FL_ONGROUND|FL_DUCKING;v.view_ofs.z=12;
    v.origin=p.pose-Vector(0,0,18);
    auto fire=[&](){
        forwardDir=Vector(0,0,1);tick(.01f);
        forwardDir=(look-v.origin-v.view_ofs).Normalize();tick(.01f);
        if(!(v.button&IN_ATTACK))std::cerr<<"Volley failure on stage "<<stage+1
            <<" after "<<seriesN<<" rounds, "<<p.count<<" settled."<<std::endl;
        check((v.button&IN_ATTACK) && r.shotAt>=0,"emit a single aimed attack at launcher cadence");
        --b.current_weapon.iClip;
    };
    edict_t rounds[8]{};series=rounds;seriesN=pipes=0;
    fire();
    if(dropped)check((r.desired-r.base).Length()<.1f && r.shot.pitch>=77.f,
                     "open steeply at the center of the flag");
    const float firstAngle=r.shot.pitch;
    for(int k=0;k<8;k++){
        auto& e=rounds[k];
        e.serialnumber=33+k;e.v.owner=b.pEdict;e.v.origin=r.desired;
        e.v.velocity=Vector(43,3,0);pipes=seriesN=k+1;
        tick(.11f);
        check(!(v.button&IN_ATTACK),"no duplicate press while weapon cooling down");
        if(k==0){
            tick(.81f);
            check(r.shotAt>=0 && !r.volley && p.count==0 && !(v.button&IN_ATTACK),"no second shot on guesswork");
            e.v.velocity=Vector(0,0,0);tick(.04f);
            check(r.volley && p.count==1,"open volley only on a confirmed useful first landing");
        }else{
            check(r.volley && r.shotAt<0 && pendingMask(r) && !r.full,"reserve live moving pipe separately");
            // Keep the last four drop rounds in flight. The bot may use
            // all eight slots as long as fewer than five have settled.
            if(k>=2 && (!dropped || k<=4))rounds[k-1].v.velocity=Vector(0,0,0);
            forwardDir=Vector(0,0,1);tick(.63f);
            check(!(v.button&IN_ATTACK),"aim before next press");
        }
        if(k==7)break;
        if(!b.current_weapon.iClip){
            check((v.button&IN_RELOAD) && !r.full,"reload to fill remaining slots");
            b.current_weapon.iClip=3;
        }
        fire();
    }
    check(!r.full && p.count==(dropped?4:7) && pipes==8 && !(v.button&IN_ATTACK),
          "reserve all eight slots without counting moving rounds");
    if(dropped){
        rounds[4].v.velocity=Vector(0,0,0);tick(.08f);
        check(r.full && p.count==5 && p.retreat && pendingMask(r) && !(v.button&IN_ATTACK),
              "fifth close landing secures the drop while the last three are moving");
        for(int i=5;i<7;++i)rounds[i].v.velocity=Vector(0,0,0);
    }
    rounds[7].v.velocity=Vector(0,0,0);tick(.18f);
    check(r.full && p.count==8 && !pendingMask(r) && p.retreat && !(v.button&IN_ATTACK),
          "eight useful rounds followed by withdrawal");
    if(!dropped){
        int counts[2]={};
        for(auto& e:rounds){
            int zone=padBand(e.v.origin-r.base,frontOfCap(stage));
            check(zone>=0,"resting shot on pad or approach");++counts[zone];
        }
        check(counts[0]==4 && counts[1]==4,"four on cap and four out front");
        for(auto& e:rounds)e.v.origin=r.base;
        int used=0;
        check(pipeLayout(&b,r.base,frontOfCap(stage),8,used,true)==4 && used==15,
              "extra pad shots cannot fill approach quota");
    }
    shootFlag=series=nullptr;seriesN=pipes=0;
    std::cout<<"B3 "<<stage+1<<(dropped?" flag":" cap")<<" range "<<range<<" pitch "<<firstAngle
             <<" first landing confirmed, overlapping fire, reload and eight settled."<<std::endl;
}
