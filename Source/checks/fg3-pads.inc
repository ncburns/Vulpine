// Modified for FoXBot FG5.7 Universal on 2026-12-19. See the accompanying change notes.
// Modified for FoXBot FG5.6 Universal on 2026-12-19. See the accompanying change notes.
// Modified for FoXBot FG5.4 Universal on 2026-12-19. See the accompanying change notes.
// FG3, 2026-12-19. Pad logic with the B3 geometry and simulated entities.
        {
            world.pStringBase="floodgate_b3\0models/sentry3.mdl";
            setup(TFC_CLASS_ENGINEER,room,1);
            b.m_rgAmmo[3]=200;pads[0]=PadWatch{};
            check(!queuePad(&b),"opening sentry before dispenser");
            b.has_sentry=true;b.sentry_edict=&gun;b.sentryWaypoint=room;
            auto oldHistory=recentBuilds[0];rememberBuild(&b,room);
            gun.v.health=gun.v.max_health=170;
#include "upgrades52.inc"
            gun.v.absmin=gun.v.origin-Vector(12,12,24);
            gun.v.absmax=gun.v.origin+Vector(12,12,24);
            v.origin=gun.v.origin+rearOfGun(&b,gun.v.origin)*42;
            b.current_weapon.iId=TF_WEAPON_SPANNER;
            job_struct service{};service.object=&gun;
            for(int duck=0;duck<2;duck++){
                if(duck){v.flags|=FL_DUCKING;v.origin.z-=18;v.view_ofs.z=12;}
                v.button=0;forwardDir=(gun.v.origin+Vector(0,0,9)-v.origin-v.view_ofs).Normalize();
                check(wrench(&b,service)==JOB_UNDERWAY && (v.button&IN_DUCK) && (v.button&IN_ATTACK),
                      "take and keep low wrench cover behind gun");
            }
            v.flags=FL_ONGROUND;v.view_ofs.z=28;v.origin=wp(room);
            observeWave(&b);b.f_think_time+=3;
            gun.v.health=150;
            check(!queuePad(&b),"do not leave a damaged gun for dispenser");
            gun.v.health=170;observeWave(&b);
            b.f_think_time+=3;
            int capID=stage+3;
            {
                check(guardGun(&b) && !queuePad(&b) && !afterLoss(&b),"live gate gun holds pad job");
                noteLoss(&b);b.has_sentry=false;b.sentry_edict=nullptr;
                if(stage){redShift=3;scriptState();}
                check(afterLoss(&b) && (!stage || !WaypointAvailable(room,1)),"released after loss with deactivated gate");
            }
            check(!WaypointAvailable(capID,1) && queuePad(&b),"take common approach to Blue-only cap");
            job_struct& j=b.job[0];
            check(j.waypoint==approachPad(capID) && j.waypointTwo==capID &&
                  route(room,j.waypoint,1) && (stage || route(j.waypoint,room,1)),"pad service round trip");
            check(assess_JobBuildDispenser(&b,j)>servicePriority(&b,service),"pad above elective wrench");
            check(placePad(&b,j)==JOB_UNDERWAY && b.goto_wp==j.waypoint && command.empty(),
                  "no command on distant approach");
            b.current_wp=j.waypoint;v.origin=wp(j.waypoint);
            check(placePad(&b,j)==JOB_UNDERWAY && std::hypot(b.f_move_speed,b.f_side_speed)>0,
                  "finish using local movement");
            v.v_angle.y=0;
            int padTicks=0;
            while((v.origin-pads[0].stand).Length2D()>5 && ++padTicks<95){
                Vector step=v.origin+Vector(b.f_move_speed,-b.f_side_speed,0)*.04f;
                Vector foot,norm;
                check(terrain(&b,step,foot,norm) && std::fabs(foot.z-step.z)<18.1f,"B3 pad supported last steps");
                v.origin=foot;b.f_think_time+=.04f;v.button=0;
                forwardDir=(v.origin-j.origin).Normalize();
                check(placePad(&b,j)==JOB_UNDERWAY && !j.phase && command.empty(),"get to rear of B3 pad");
            }
            check(padTicks<=std::array<int,3>{7,4,20}[stage],"bounded B3 final approach time");
            std::cout<<"Floodgate pad "<<stage+1<<" local frames "<<padTicks<<std::endl;
            forwardDir=(v.origin-j.origin).Normalize();
            check(placePad(&b,j)==JOB_UNDERWAY && command.empty(),"do not build backwards");
            forwardDir=j.origin-pads[0].stand;forwardDir.z=0;forwardDir=forwardDir.Normalize();
            check(placePad(&b,j)==JOB_UNDERWAY && command=="build" && cmdArg=="1","request dispenser on pad");
            const Vector firstStand=pads[0].stand;
            command.clear();b.f_think_time+=.72f;
            check(placePad(&b,j)==JOB_UNDERWAY && command=="build" && pads[0].repeated,
                  "one prompt retry after an unacknowledged dispenser command");
            command.clear();b.f_think_time+=.04f;
            constructionReply("#Build_noroom",1);
            check(buildReply(&b,1,pads[0].sent)==Reply::Waiting,"no cross-player feedback");
            constructionReply("#Build_noroom");
            check(buildReply(&b,1,pads[0].sent)==Reply::Rejected,"server rejection reaches issuing job");
            check(placePad(&b,j)==JOB_UNDERWAY && j.phase==0 && (firstStand-pads[0].stand).Length2D()>12 &&
                  command.empty(),"shift to a different pad spot after a rejection");
            v.origin=pads[0].stand;forwardDir=(j.origin-v.origin).Normalize();
            check(placePad(&b,j)==JOB_UNDERWAY && command=="build" && cmdArg=="1","build at adjusted position");
            command.clear();b.m_rgAmmo[3]=90;
            check(assess_JobBuildDispenser(&b,j)==INT_MAX,"wait after spending metal");
            const char strings[]="floodgate_b3\0building_dispenser";
            world.pStringBase=strings;gun.v.model=0;
            edict_t obj{};obj.v.health=120;obj.v.classname=13;obj.serialnumber=24;
            obj.v.owner=b.pEdict;obj.v.origin=j.origin-Vector(0,0,20);dispEnt=&obj;
            b.f_think_time+=.4f;
            check(placePad(&b,j)==JOB_UNDERWAY && !b.has_dispenser && command.empty(),"single build, do not claim unfinished job");
            watchPad(&b);b.f_think_time+=3.72f;
            check(placePad(&b,j)==JOB_TERMINATED && b.has_dispenser && watchingPad(&b),"confirm live building");
            b.jobType[0]=JOB_MAINTAIN_OBJECT;
            {
                auto save=b;auto savedPlayer=v;auto savedPost=waves[0];
                auto saveMotion=state[0];
                const char repairStrings[]="floodgate_b3\0building_dispenser\0models/sentry3.mdl";
                world.pStringBase=repairStrings;
                gun.v.model=sizeof("floodgate_b3\0building_dispenser");
                gun.v.health=gun.v.max_health=170;
                serviceTrips[0]={};waves[0]={};b.current_wp=approachPad(capID);
                b.jobType[1]=JOB_GET_AMMO;b.job[1].phase=0;
                v.origin=pads[0].stand+(j.origin-pads[0].stand)*.40f;
                v.flags=FL_ONGROUND|FL_DUCKING;v.origin.z-=18;v.view_ofs.z=12;
                obj.v.health=49;obj.v.max_health=150;obj.v.team=2;v.button=0;
                forwardDir=(obj.v.origin+Vector(0,0,6)-v.origin-v.view_ofs).Normalize();
                b.current_weapon.iId=TF_WEAPON_SPANNER;b.f_think_time+=.3f;
                check(drive(&b) && serviceTrips[0].slot==0 && v.button&IN_ATTACK && watchingPad(&b),
                      "damaged live cap dispenser gets priority over routine top-up on B3");
                edict_t nearby{};nearby.v.impulse=300+stage;nearby.v.solid=SOLID_TRIGGER;
                nearby.v.origin=obj.v.origin+Vector(70,0,0);shootFlag=&nearby;
                b.f_think_time+=.1f;v.button=0;
                check(!fieldRepair(&b) && serviceTrips[0].slot<0,"leave trap alone for nearby dropped flag");
                nearby.v.origin.x+=620;b.f_think_time+=.5f;
                check(fieldRepair(&b) && (v.button&IN_ATTACK),"resume dispenser repair after flag moves away");
                shootFlag=nullptr;
                v.button=0;obj.v.health=150;b.f_think_time+=.08f;
                check(!fieldRepair(&b) && !(v.button&IN_ATTACK) && watchingPad(&b),
                      "repair ends at full health without dropping remote control");
                b=save;v=savedPlayer;world.pStringBase=strings;gun.v.model=0;
                waves[0]=savedPost;serviceTrips[0]={};state[0]=saveMotion;
            }
            v.origin=wp(room);
            b.f_dispenserDetTime=1;
            edict_t item{};item.v.impulse=300+stage;shootFlag=&item;
            other.v.team=1;other.v.solid=SOLID_SLIDEBOX;other.v.health=100;
            Vector inbound=(j.origin-pads[0].stand).Normalize();
            other.v.origin=wp(capID)-inbound*122;other.v.velocity=inbound*300;
            auto tick=[&](){b.f_think_time+=.04f;watchPad(&b);};
            tick();check(command.empty() && !b.f_dispenserDetTime,"ignore noncarrier use");
            item.v.owner=&other;other.v.team=2;tick();check(command.empty(),"don't detonate on teammate");
            other.v.team=1;other.v.origin=other.v.origin-inbound*140;tick();check(command.empty(),"hold if carrier too far");
            other.v.origin=other.v.origin+inbound*140;shut=true;tick();check(command.empty(),"hold through obstruction");
            shut=false;item.v.impulse=300+(stage+1)%3;tick();check(command.empty(),"ignore old flag");
            item.v.impulse=300+stage;tick();
            check(command=="detdispenser" && b.jobType[0]==JOB_MAINTAIN_OBJECT,
                 "detonate ahead of capture while tending distant SG");
            command.clear();tick();check(command.empty(),"no double tap");
            {
                auto oldClients=gpGlobals->maxClients;auto saved=other;
                auto center54=padCenter(padIndex(capID));
                auto& pad=pads[0];
                Vector toward=pad.unit->v.origin-center54;toward.z=0;
                if(toward.Length2D()<1)toward=Vector(0,1,0);
                else toward=toward.Normalize();
                Vector along=std::fabs(toward.x)>std::fabs(toward.y)?
                    Vector(toward.x<0?-1:1,0,0):Vector(0,toward.y<0?-1:1,0);
                auto runWatch=[&](){command.clear();b.f_think_time+=.4f;watchPad(&b);};
                auto& runner=other.v;
                runner.origin=center54+along*(enabled()?145:129)+Vector(0,0,20);
                runner.velocity=-along*285;
                runWatch();check(command=="detdispenser","intercept runner 49 units before capture");
                gpGlobals->maxClients=1;
                other.v=runner;item.v.owner=nullptr;item.v.solid=SOLID_TRIGGER;
                item.v.origin=center54+Vector(0,0,2);
                other.v.origin=center54+along*91+Vector(0,0,22);
                other.v.velocity=along*285;
                runWatch();check(command.empty(),"Blue moving away from dropped flag");
                other.v.velocity=-along*285;other.v.team=2;
                runWatch();check(command.empty(),"Red moving to dropped flag");
                other.v.team=1;item.v.effects=EF_NODRAW;
                runWatch();check(command.empty(),"inactive flag");
                item.v.effects=0;item.v.origin=item.v.origin+along*112;
                runWatch();check(command.empty(),"drop off pad");
                item.v.origin=center54+Vector(0,0,2);
                runWatch();check(command=="detdispenser","Blue reaching flag before pickup on live cap");
                gpGlobals->maxClients=oldClients;other=saved;command.clear();
            }
            obj.serialnumber++;b.f_think_time+=1;tick();
            check(!b.has_dispenser && !b.dispenser_edict && command.empty(),"stop for recycled edict");
            dispEnt=shootFlag=nullptr;b.jobType[0]=JOB_NONE;
            world.pStringBase="floodgate_b3\0models/sentry3.mdl";gun.v.model=13;
            b.current_wp=approachPad(capID);
            v.origin=wp(b.current_wp);b.f_think_time+=.55f;
            b.m_rgAmmo[3]=25;
            check(replacePad(&b) && savingForPad(&b) && !queuePad(&b),"lost B3 pad saves metal");
            b.m_rgAmmo[3]=180;
            check(queuePad(&b) && padPriority(&b,j)==797 && j.waypointTwo==capID,"B3 pad replacement ordered");
            check(!queuePad(&b),"B3 replacement is unique");
            b.jobType[0]=JOB_NONE;pads[0]={};
            recentBuilds[0]=oldHistory;redShift=0;scriptState();
            dispEnt=shootFlag=nullptr;world.pStringBase="floodgate_b3";
            std::cout<<"Cap "<<stage+1<<" rear crouch, build, wait and remote carrier trigger passed.\n";
        }
