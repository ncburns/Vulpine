// Modified for Vulpine on 2026-12-19.
// Injected player/weapon states. Query the actual map except for an explicit
// mathematical wall fixture, used to exercise reflection and flight timing.
        setup(TFC_CLASS_ENGINEER,spawn,1);
        weapon_defs[TF_WEAPON_SPANNER].iAmmo1=3;b.m_rgAmmo[3]=140;
        job_struct build{};build.waypoint=room;
        check(gateClaim(&b)&&assess_JobBuildSentry(&b,build)==798,"window build wins over combat and transport");
        b.m_rgAmmo[3]=128;
        build.waypoint=bagID;
        check(assess_JobGetAmmo(&b,build)==797,"metal first if short of the opening build");
        setup(TFC_CLASS_MEDIC,stage,0);
        lastLane[stage]=LaneHistory{};
        int first=chooseLane(&b,stage),second=chooseLane(&b,stage);
        std::cout<<"Carrier split "<<first<<" then "<<second<<".\n";
        check(first>=0 && second>=0 && first!=second,"alternate valid carrier approaches");
        check(route(stage,first,0)&&route(first,stage+3,0)&&route(stage,second,0)&&route(second,stage+3,0),"lane links active");
        int launch=std::array<int,3>{130,246,479}[stage];
        for(int cls:{TFC_CLASS_MEDIC,TFC_CLASS_SCOUT,TFC_CLASS_DEMOMAN,TFC_CLASS_SPY,TFC_CLASS_HWGUY}){
            setup(cls,launch,0);
            b.bot_has_flag=true;m.cooldown=90;
            b.grenades[0]=b.grenades[1]=1;
            if(cls==TFC_CLASS_HWGUY){
                check(!directCap(&b,m) && !m.held && command.empty(),"no stationary or lofted Heavy frag at a cap");
                continue;
            }
            bool conc=cls==TFC_CLASS_SCOUT || cls==TFC_CLASS_MEDIC;
            if(conc){v.health=19;v.armorvalue=0;}
            if(cls==TFC_CLASS_SPY){v.health=90;v.armorvalue=100;}
            check(drive(&b)&&m.mode==RunUp&&m.direct&&m.land==stage+3,"use an available direct jump despite route cooldown");
            check(command==(conc?"+gren2":"+gren1"),"choose concussion or frag slot");
            v.velocity=(launchAim(m,wp(m.land))-v.origin).Normalize()*runningSpeed(&b);
            b.f_think_time=m.prime+concTime(wp(m.land)-v.origin)+.01f;
            check(jumpRun(&b,m)&&m.mode==Air&&(v.button&IN_JUMP),"handheld jump before fuse");
            b.f_think_time=m.prime+4.13f;
            v.flags=0;v.v_angle.y=0;
            v.origin=wp(stage+3)-Vector(290,0,-90);v.velocity=Vector(350,125,0);
            check(jumpRun(&b,m)&&!m.held&&b.f_side_speed>0,"counter left drift");
            v.velocity.y=-125;
            check(jumpRun(&b,m)&&b.f_side_speed<0,"counter right drift");
            v.origin=wp(stage+3)-Vector(45,0,-90);v.velocity=Vector(320,0,0);
            check(jumpRun(&b,m)&&b.f_move_speed<0,"check predicted overshoot at pad");
            v.origin=wp(stage+3);v.flags=FL_ONGROUND;
            check(!jumpRun(&b,m)&&m.rolledUntil==0,"do not bounce off cap");
        }
        setup(TFC_CLASS_SOLDIER,launch,0);
        b.bot_has_flag=true;b.current_weapon.iId=TF_WEAPON_RPG;b.current_weapon.iClip=0;
        v.armorvalue=200;v.health=100;b.grenades[0]=1;
        check(!directCap(&b,m) && !m.held && command.empty(),"Blue Soldier does not replace empty RPG with solo frag");
        b.current_weapon.iClip=3;
        m.cooldown=95;
        check(drive(&b)&&m.mode==Air&&m.boost==Rocket&&m.land==stage+3,"rocket overrides jump cooldown");
        setup(TFC_CLASS_DEMOMAN,launch,0);b.bot_has_flag=true;v.armorvalue=20;b.grenades[0]=2;
        check(!directCap(&b,m),"unsafe frag jump declined");
        int early=0;
        for(int i=stage;i!=stage+3&&indexOK(i);i=WaypointRouteFromTo(i,stage+3,0)){
            setup(TFC_CLASS_MEDIC,i,0);b.bot_has_flag=true;b.grenades[1]=1;
            if(directCap(&b,m) && !m.direct){++early;break;}
        }
        check(early>0,"a usable runup for a timed handheld on each stage");
        std::cout<<"Early approach prime found "<<early<<".\n";
        setup(TFC_CLASS_DEMOMAN,post,1);
        v.flags=FL_ONGROUND|FL_DUCKING;
        b.current_weapon.iId=TF_WEAPON_PL;b.current_weapon.iClip=4;
        flag.v.origin=wp(stage+3)-Vector(0,0,24);flag.v.owner=nullptr;
        flag.v.impulse=300+stage;
        edict_t mines[8]{};series=mines;seriesN=8;pipes=8;
        for(int i=0;i<8;i++){
            float a=i*6.2831853f/8;
            mines[i].v.origin=flag.v.origin+Vector(std::cos(a)*24,std::sin(a)*24,0);
            mines[i].v.owner=b.pEdict;
        }
        int mask=0;
        PipeRange openerShot{};openerShot.flagAim=true;
        auto firstPitch=openerShot.requested(firstFlagRange);
        for(float miss:{64.f,80.f,96.f})
            check(std::fabs(miss-(firstPitch-81.f)*18.f)<=16.1f,"opening flag shot compensates for the reported overshoot");
        check(pipeLayout(&b,flag.v.origin,Vector(1,0,0),8,mask)==8&&mask==255,"eight settled sectors");
        mines[3].v.origin=mines[2].v.origin;
        check(pipeLayout(&b,flag.v.origin,Vector(1,0,0),8,mask)==8 && mask!=255,"prefer close pipes to perfect spacing");
        mines[3].v.origin=flag.v.origin+(flag.v.origin-v.origin).Normalize()*95;
        check(pipeLayout(&b,flag.v.origin,Vector(1,0,0),8,mask)==7,"overshoot is not flag coverage");
        auto& ring=traps[0];ring.base=flag.v.origin;
        for(int i=0;i<3;i++)mines[i].v.origin=mines[3].v.origin;
        check(pipeLayout(&b,flag.v.origin,Vector(1,0,0),8,mask)==4,"four close and four wide still cover the drop");
        mines[3].v.velocity.x=120;
        check(!retireOld(&b,ring,true),"wait for last bounce before reassessment");
        mines[3].v.velocity.x=0;command.clear();
        check(!lay(&b,flag.v.origin,flag.v.origin+Vector(90,0,0),8,&flag)&&command.empty(),"never sacrifice four confirmed close landings for a better spread");
        series=nullptr;seriesN=0;pipes=0;
        Vector eye=v.origin+v.view_ofs;
        check((dropAim(eye,eye+Vector(25,0,-42))-eye).Normalize().z<-.99f,"short shot into ground");
        setup(TFC_CLASS_DEMOMAN,postID,1);
        other.v.team=1;other.v.flags=FL_ONGROUND;other.v.origin=wp(drop);
        b.enemy.ptr=&other;b.enemy.f_lastSeen=b.f_think_time;b.enemy.f_seenDistance=(other.v.origin-v.origin).Length();
        cuts[0]=Cutoff{};b.current_weapon.iId=TF_WEAPON_PL;b.current_weapon.iClip=3;
        updateCutoff(&b,&other,stage);
        check(intercept(&b)&&(v.button&IN_DUCK),"roaming Demo crouches on carrier intercept");
        for(int tm:{0,1}){
            const char names[]=VULPINE_DAM_MAP "\0building_teleporter";
            world.pStringBase=names;
            setup(TFC_CLASS_SNIPER,launch,tm);
            sightings[0]=ExitWatch{};
            edict_t pad{};teleEnt=&pad;
            pad.v.classname=damEntityOffset;pad.v.health=105;pad.v.iuser1=W_FL_TFC_TELEPORTER_EXIT;
            pad.v.origin=v.origin+Vector(48,0,-25);
            pad.v.colormap=tm?0xA096:0x04FA;
            b.current_weapon.iId=TF_WEAPON_AUTORIFLE;
            weapon_defs[TF_WEAPON_AUTORIFLE].iAmmo1=0;b.m_rgAmmo[0]=38;
            forwardDir=(pad.v.origin+Vector(0,0,5)-v.origin-v.view_ofs).Normalize();
            hit=&pad;
            check(destroyExit(&b)&&(v.button&IN_ATTACK),"both sides shoot known hostile exit");
            hit=nullptr;shut=true;
            check(!destroyExit(&b),"wall conceals pad");
            shut=false;pad.v.colormap=tm?0x04FA:0xA096;b.f_think_time+=.3f;
            check(!destroyExit(&b),"never shoot allied pad");
            pad.v.colormap=tm?0xA096:0x04FA;b.bot_has_flag=true;
            check(!destroyExit(&b),"carrier leaves pad to teammates");
            teleEnt=nullptr;world.pStringBase=VULPINE_DAM_MAP;
        }
        setup(TFC_CLASS_MEDIC,launch,0);
        b.bot_has_flag=true;b.current_weapon.iId=TF_WEAPON_SUPERSHOTGUN;b.current_weapon.iClip=6;
        gpGlobals->maxClients=1;other.v.team=2;other.v.health=100;other.v.solid=SOLID_SLIDEBOX;
        other.v.origin=v.origin+Vector(86,45,0);
        forwardDir=(other.v.origin-v.origin-v.view_ofs).Normalize();
        check(closeShot(&b,Vector(1,0,0)) && (v.button&IN_ATTACK),"allow nearby flanker without pursuit");
        v.button=0;other.v.origin.x=v.origin.x-50;
        check(!closeShot(&b,Vector(1,0,0)),"ignore enemy behind runner");other.v.origin.x=v.origin.x+86;
        other.v.origin.y=v.origin.y;hit=&other;
        forwardDir=(other.v.origin-v.origin-v.view_ofs).Normalize();
        check(closeShot(&b,Vector(1,0,0))&&(v.button&IN_ATTACK),"direct blocker");
        hit=nullptr;gpGlobals->maxClients=0;
        const char sentryName[]=VULPINE_DAM_MAP "\0building_sentrygun";
        world.pStringBase=sentryName;
        edict_t obstacle{};obstacle.v.classname=damEntityOffset;obstacle.v.colormap=0x04FA;obstacle.v.health=150;
        obstacle.v.origin=v.origin+Vector(390,3,0);gunEnt=hit=&obstacle;
        v.button=0;v.v_angle.y=0;b.f_move_speed=260;b.f_side_speed=0;
        forwardDir=(obstacle.v.origin-v.origin-v.view_ofs).Normalize();
        check(fireOnWay(&b,stage+3)&&(v.button&IN_ATTACK)&&b.f_move_speed==260,"shoot visible gun without stopping");
        b.bot_has_flag=false;b.enemy.ptr=&obstacle;b.nadePrimed=true;b.nadeType=GRENADE_FRAGMENTATION;
        Toss shot{};
        check(timeThrow(&b,shot)&&shot.release>.52f && shot.release<.87f && shot.aim.z>obstacle.v.origin.z,"time throw on SG");
        float close=shot.release;obstacle.v.origin.x+=202;
        check(timeThrow(&b,shot)&&shot.release>close,"distant target gets more flight time");
        hit=gunEnt=nullptr;shut=true;
        check(!timeThrow(&b,shot),"blocked arc drops predictive timing");
        shut=false;world.pStringBase=VULPINE_DAM_MAP;
        testWall=true;
        Vector aim;
        check(rebound(&b,Vector(0,0,30),Vector(280,0,0),aim)&&aim.y>70,"one bounce off solid wall");
        testWall=false;
        setup(TFC_CLASS_SOLDIER,launch,0);
        b.f_move_speed=290;b.f_side_speed=0;v.v_angle.y=90;
        reproject(&b,0);
        check(std::fabs(b.f_move_speed)<.1f && b.f_side_speed>289,"keep launch momentum through yaw turn");
        for(auto type:{HandConc,HandFrag,Rocket,Combo}){
            m.mode=Air;m.land=launch;m.start=wp(launch)-Vector(280,0,0);m.leftGround=true;
            m.jump=b.f_think_time-.78f;m.limit=b.f_think_time+1;m.boost=type;m.shot=type==Rocket;
            v.flags=FL_ONGROUND;v.velocity=Vector(303,0,0);
            check(!jumpRun(&b,m) && m.rolledUntil>b.f_think_time,"all special jumps offer landing hop");
            m.rolledUntil=0;
        }
        // Hidden throw over a low screen, and a disguised throw in the open.
        for(int tm:{0,1}){
            setup(TFC_CLASS_SPY,launch,tm);world.pStringBase=sentryName;
            v.origin=Vector(0,0,0);v.flags=FL_ONGROUND;
            edict_t tower{};tower.v.classname=damEntityOffset;tower.v.health=150;
            tower.v.colormap=tm?0xA096:0x04FA;tower.v.origin=Vector(416,0,10);
            gunEnt=&tower;b.grenades[PrimaryGrenade]=2;b.enemy.ptr=&other;
            forwardDir=(tower.v.origin-v.origin-v.view_ofs).Normalize();
            Ambush q{};spyScene=1;
            check(!planAmbush(&b,m,q),"no exposed priming without disguise");
            q=Ambush{};b.disguise_state=DISGUISE_COMPLETE;costume=1-tm;
            check(planAmbush(&b,m,q)&&q.target==&tower,"visible gun over nearby opponent");
            check(spyRun(&b,m,q)&&m.mode==SpyApproach&&command.empty(),"aim before priming");
            forwardDir=(look-v.origin-v.view_ofs).Normalize();
            check(spyRun(&b,m,q)&&m.mode==SpyThrow&&command=="+gren1","disguised primary frag");
            b.f_think_time=q.release-.12f;check(spyRun(&b,m,q)&&m.held==1,"hold for flight time");
            b.f_think_time=q.release+.01f;
            check(spyRun(&b,m,q)&&m.mode==SpyEscape&&command=="-gren1"&&!m.held,"release and leave");
#include "frag57.inc"
            m.mode=Free;q=Ambush{};costume=-1;b.disguise_state=DISGUISE_NONE;
            spyScene=2;
            for(auto& report:contacts[tm])report={}; // No teammate has seen this gun.
            b.lastEnemySentryGun=nullptr;
            check(!planAmbush(&b,m,q),"no knowledge through solid cover");
            q=Ambush{};reportGun(&b,&tower,tower.v.origin);
            check(planAmbush(&b,m,q)&&q.target==&tower,"lob from hard cover with sighting");
            forwardDir=(tower.v.origin+Vector(0,0,136)-v.origin-v.view_ofs).Normalize();
            check(spyRun(&b,m,q),"track arc over screen");
            forwardDir=(look-v.origin-v.view_ofs).Normalize();
            check(spyRun(&b,m,q)&&m.held==1,"covered lob primed");
            tower.v.health=0;command.clear();
            check(spyRun(&b,m,q) && m.held,"aim for a safe lane when the gun is lost");
            forwardDir=(look-v.origin-v.view_ofs).Normalize();
            check(spyRun(&b,m,q)&&!m.held&&command=="-gren1"&&m.mode==SpyEscape,"release live fuse and retreat if target lost");
            ++tower.serialnumber;tower.v.health=150;m.mode=Free;q=Ambush{};b.lastEnemySentryGun=&tower;
            check(!gunReport(&b,&tower) && !pendingThrow(&b,&tower),"replacement cannot inherit the old contact or its grenade");
            reportGun(&b,&tower,tower.v.origin);
            check(planAmbush(&b,m,q),"reacquire confirmed new gun");
            tower.v.health=0;command.clear();
            check(!spyRun(&b,m,q)&&!b.lastEnemySentryGun&&command.empty(),"forget destroyed gun before priming");
            q=Ambush{};tower.v.health=150;tower.v.colormap=tm?0x04FA:0xA096;spyScene=1;
            b.disguise_state=DISGUISE_COMPLETE;costume=1-tm;
            check(!planAmbush(&b,m,q),"disguise never changes real allegiance");
            q=Ambush{};tower.v.colormap=tm?0xA096:0x04FA;b.bot_has_flag=true;
            check(!planAmbush(&b,m,q),"flag delivery outranks spy attack");
            gunEnt=nullptr;spyScene=0;costume=-1;
            world.pStringBase=VULPINE_DAM_MAP;
        }
