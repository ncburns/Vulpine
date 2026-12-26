// Modified for Vulpine on 2026-12-19.
// Fixed-map hull queries. Positions, doors, entities,
// inventory, clocks and server input results below are controlled fixtures.
static void check(bool,const char*);
static bool hole=false, shutHull=false;
static int curveWall=0;
static edict_t *shootFlag=nullptr,*grateEnt=nullptr,*packEnt=nullptr;
static edict_t door{},car{},other{};
static std::string command,cmdArg;
static edict_t *dispEnt=nullptr,*sgBase=nullptr,*spyFragEnt=nullptr;
long random_long(long lo,long hi){return seed(lo,hi);}
int bot_use_grenades=2;
bool botdontshoot=false,botdontmove=false;
static bool sweep(int k,Vector a,Vector b) {
    while(k>=0) {
        auto& n=clips.at(k);
        auto& p=planes.at(n.plane);
        const float da=planeD(p,a),db=planeD(p,b);
        if((da<0)==(db<0)){k=n.side[da<0]; continue;}
        const Vector mid=a+(b-a)*(da/(da-db));
        return sweep(n.side[da<0],a,mid) && sweep(n.side[db<0],mid,b);
    }
    return k!=CONTENTS_SOLID;
}
static void trace(const float* x,const float* y,int,int size,edict_t*,TraceResult* tr) {
    assert(size==1);
    *tr=TraceResult{};
    Vector a(x[0],x[1],x[2]), b(y[0],y[1],y[2]);
    tr->flFraction=1;
    if(hole && b.z<a.z) return;
    if(flat){
        if(shutHull || a.z<36.f){tr->fStartSolid=1;tr->flFraction=0;return;}
        // A tall wall ends just across the straight flight. These are
        // collision hull coordinates, including the player's half-width.
        if(curveWall && std::max(a.x,b.x)>=683 && std::min(a.x,b.x)<=758 &&
           (curveWall==2 || std::min(a.y*curveWall,b.y*curveWall)<47)){
            tr->flFraction=.25f;return;
        }
        if(b.z<36.f){tr->flFraction=(a.z-36)/(a.z-b.z);tr->vecPlaneNormal.z=1;}
        return;
    }
    for(int k:hulls) if(shutHull || !sweep(k,a,b)){
        if(!sweep(k,a,a) || shutHull){tr->fStartSolid=1;tr->flFraction=0;return;}
        tr->flFraction=.2f;tr->vecPlaneNormal.z=1;
        if(a.x==b.x && a.y==b.y && b.z<a.z){
            float lo=0,hi=1;
            for(int n=0;n<12;++n){
                float f=(lo+hi)*.5f;
                if(sweep(k,a,a+(b-a)*f))lo=f;else hi=f;
            }
            tr->flFraction=lo;tr->vecEndPos=a+(b-a)*lo;
        }
        return;
    }
}
void BotFindCurrentWaypoint(bot_t*) {}
float BotChangeYaw(edict_t* e,float){e->v.v_angle.y=e->v.ideal_yaw;return 0;}
float BotChangePitch(edict_t* e,float){ e->v.v_angle.x=-e->v.idealpitch;return 0; }
int PlayerHealthPercent(const edict_t* e){return int(e->v.health);}
void FakeClientCommand(edict_t*,const char* c,const char* arg,const char*){command=c;cmdArg=arg?arg:"";}
static edict_t *testBags=nullptr,*hurtEnt=nullptr;
static int testBagCount=0;
static edict_t* toggles=nullptr;
static int toggleCount=0;
static edict_t* testDoors=nullptr;
static edict_t* testLadder=nullptr;
static edict_t* bankLadders=nullptr;
static int bankCount=0;
static int exitCount=0;
static edict_t* entity(edict_t* e,const char*,const char* cls) {
    if(bankLadders && !std::strcmp(cls,"func_ladder")){
        for(int i=0;i<bankCount;i++)if(!e || (i>0 && e==bankLadders+i-1))return bankLadders+i;
        return nullptr;
    }
    if(testBags && !std::strcmp(cls,"info_tfgoal")){
        for(int i=0;i<testBagCount;i++)if(!e || (i>0 && e==testBags+i-1))return testBags+i;
        return nullptr;
    }
    if(!std::strcmp(cls,"trigger_hurt"))return e?e->v.chain:hurtEnt;
    if(testDoors && !std::strcmp(cls,"func_door")){
        for(int i=0;i<exitCount;i++)if(!e || (i>0 && e==testDoors+i-1))return testDoors+i;
        return nullptr;
    }
    if(toggles && !std::strcmp(cls,"func_wall_toggle")){
        for(int i=0;i<toggleCount;i++)if(!e || (i>0 && e==toggles+i-1))return toggles+i;
        return nullptr;
    }
    if(series && !std::strcmp(cls,"tf_gl_pipebomb")){
        for(int i=0;i<seriesN;i++)if(!e || (i>0 && e==series+i-1))return series+i;
        return nullptr;
    }
    if(e) return nullptr;
    if(!std::strcmp(cls,"func_ladder"))return testLadder;
    if(!std::strcmp(cls,"tf_weapon_normalgrenade"))return spyFragEnt;
    if(!std::strcmp(cls,"building_dispenser"))return dispEnt;
    if(!std::strcmp(cls,"building_teleporter"))return teleEnt;
    if(!std::strcmp(cls,"item_tfgoal"))return shootFlag;
    if(!std::strcmp(cls,"func_breakable"))return grateEnt;
    if(!std::strcmp(cls,"detpack"))return packEnt;
    if(!std::strcmp(cls,"tf_gl_pipebomb"))return pipeEnt;
    if(!std::strcmp(cls,"building_sentrygun_base"))return sgBase;
    if(!std::strcmp(cls,"building_sentrygun"))return gunEnt;
    if(!std::strcmp(cls,"tf_rpg_rocket"))return rocketEnt;
    if(std::strcmp(cls,"func_door")&&std::strcmp(cls,"func_train"))return nullptr;
    return std::strcmp(cls,"func_door")==0?&door:&car;
}
static edict_t* secondEnemy=nullptr;
static edict_t* indexEntity(int i){return i==2 && secondEnemy?secondEnemy:&other;}
static void movementTests() {
    using namespace vulpine::ai;
    redShift=0;
    g_engfuncs.pfnTraceHull=trace;
    g_engfuncs.pfnFindEntityByString=entity;
    g_engfuncs.pfnPEntityOfEntIndex=indexEntity;
    offsetSeed=0;
    auto& b=bots[0];
    auto& m=state[0];
    auto setup=[&](int cls,int point,int team=0) {
        reset(0,cls,point);
        b.current_team=team;b.f_max_speed=310;
        b.pEdict->v.flags=FL_ONGROUND;
        b.pEdict->v.armorvalue=195;
        b.pEdict->v.weapons=1<<TF_WEAPON_RPG;
        b.current_weapon.iId=TF_WEAPON_RPG;b.current_weapon.iClip=4;
        b.grenades[0]=b.grenades[1]=2;
        m=Move{};
        m.team=team;m.stage=stage;m.player=b.pEdict;
        for(int i=1;i<5;i++) bots[i].is_used=false;
    };
    auto position=[](Vector p) {car.v.absmin=p-Vector(44,44,6);car.v.absmax=p+Vector(44,44,6);};
    for(stage=0;stage<3;++stage){
        scriptState();
        const int spawn=std::array<int,3>{134,379,663}[stage];
        setup(TFC_CLASS_DEMOMAN,spawn,1);
        check(pressure(&b) && b.jobType[0]==JOB_PIPETRAP,"first Red Demo assigned to active pad");
        reset(1,TFC_CLASS_DEMOMAN,spawn);
        check(pressure(&bots[1]) && bots[1].jobType[0]==JOB_GUARD_WAYPOINT,"other Demo pushes");
        reset(2,TFC_CLASS_SOLDIER,spawn);
        check(pressure(&bots[2]) && bots[2].job[0].waypoint!=bots[1].job[0].waypoint,"separate lanes");
        setup(TFC_CLASS_ENGINEER,spawn,1);
        weapon_defs[TF_WEAPON_SPANNER].iAmmo1=3;
        b.m_rgAmmo[3]=83;
        check(upkeep(&b) && b.jobType[0]==JOB_GET_AMMO && bag(&b)!=14 && bag(&b)!=6,"restock metal");
        check(assess_JobGetAmmo(&b,b.job[0])>0,"resource job persists");
        for(int tm=0;tm<=1;tm++) {
            for(int i=0;i<num_waypoints;++i) {
                if(!(waypoints[i].flags&W_FL_TFC_SENTRY)||!WaypointAvailable(i,tm))continue;
                setup(TFC_CLASS_ENGINEER,i,tm);
                job_struct offerGun{};offerGun.waypoint=i;offerGun.phase=0;
                b.m_rgAmmo[3]=200;
                check(assess_JobBuildSentry(&b,offerGun)!=PRIORITY_NONE,"build job at its destination");
                int nearBag=bag(&b);
                check(nearBag>=0&&route(i,nearBag,tm),"supply path from SG");
                b.m_rgAmmo[3]=200;b.has_sentry=true;b.sentryWaypoint=i;
                edict_t gun{};
                b.sentry_edict=&gun;gun.v.health=145;
                job_struct serviceJob{};serviceJob.object=&gun;
                Vector face=(wp(WaypointFindNearestAiming(wp(i)))-wp(i)).Normalize();
                gun.v.origin=wp(i)+face*64;
                gun.v.absmin=gun.v.origin-Vector(16,16,20);gun.v.absmax=gun.v.origin+Vector(16,16,20);
                b.pEdict->v.origin=wp(i)+face*30;
                b.current_weapon.iId=TF_WEAPON_SPANNER;
                forwardDir=(gun.v.origin+Vector(0,0,9)-b.pEdict->v.origin-b.pEdict->v.view_ofs).Normalize();
                check(wrench(&b,serviceJob)==JOB_UNDERWAY && (b.pEdict->v.button&IN_ATTACK),"peace time spanner");
            }
        }
        setup(TFC_CLASS_ENGINEER,stage,0);
        check(sentry(&b).id>=0,"Blue active gun site");
        setup(TFC_CLASS_SNIPER,899+stage*2);
        b.jobType[0]=JOB_SNIPE;b.job[0].waypoint=b.current_wp;b.job[0].phase=3;
        b.current_weapon.iId=TF_WEAPON_SNIPERRIFLE;
        forwardDir=(wp(b.current_wp+1)-wp(b.current_wp)).Normalize();
        b.f_think_time=1.3f;strafe(&b);
        check(b.f_side_speed>0 && b.f_side_speed<=38,"long view sidestep");
        b.f_think_time=3.9f;strafe(&b);
        check(b.f_side_speed<0 && b.f_side_speed>=-38,"return sidestep");
        b.f_side_speed=0;hole=true;strafe(&b);hole=false;
        check(!b.f_side_speed,"no blind step off ledge");
        int takeoff=std::array<int,3>{130,246,479}[stage];
        setup(TFC_CLASS_SOLDIER,takeoff);
        b.bot_has_flag=true;b.pEdict->v.health=52;planJump(&b,m);
        check(m.mode==Free,"low health carrier stays down");
        b.pEdict->v.health=100;b.f_think_time+=.2f;shutHull=true;planJump(&b,m);shutHull=false;
        check(m.mode==Free,"blocked jump veto");
        b.f_think_time+=.2f;gpGlobals->maxClients=1;other.v.health=100;
        other.v.origin=b.pEdict->v.origin;planJump(&b,m);gpGlobals->maxClients=0;
        check(m.mode==Free,"ally near takeoff veto");
        b.f_think_time+=.2f;planJump(&b,m);
        check(m.mode==RunUp && m.boost==Rocket,"healthy carrier rocket choice");
        check(jumpRun(&b,m)&&(b.pEdict->v.button&IN_JUMP)&&!(b.pEdict->v.button&IN_ATTACK),"jump first");
        b.pEdict->v.flags=0;b.pEdict->v.button=0;b.f_think_time+=.02f;
        check(jumpRun(&b,m)&&(b.pEdict->v.button&IN_ATTACK),"RPG on next flying frame");
        b.pEdict->v.button=0;b.f_think_time+=.02f;
        check(jumpRun(&b,m)&&!(b.pEdict->v.button&IN_ATTACK),"one rocket");
        b.pEdict->v.flags=FL_ONGROUND;b.f_think_time+=.6f;b.pEdict->v.origin=wp(m.land);
        check(!jumpRun(&b,m)&&m.mode==Free,"walk on landing");
        observeRocket(&b);
        check(lastRocket[0].player==b.pEdict && lastRocket[0].landed>0 &&
              !rocketAllowed(&b,takeoff),"carrier remembers its actual jump through landing");
        for(int type:{TFC_CLASS_MEDIC,TFC_CLASS_DEMOMAN}){
            bool primed=false;
            for(int i=stage;i!=stage+3 && i>=0;i=WaypointRouteFromTo(i,stage+3,0)) {
                setup(type,i);b.bot_has_flag=true;
                command.clear();planJump(&b,m);
                if(m.mode!=RunUp) continue;
                check(command==(type==TFC_CLASS_MEDIC?"+gren2":"+gren1"),"prime correct slot on approach");
                auto& v=b.pEdict->v;v.origin=wp(m.from);b.f_think_time=m.prime+3.55f;
                check(jumpRun(&b,m)&&!(v.button&IN_JUMP),"fuse timing");
                Vector run=launchAim(m,wp(m.land))-v.origin;run.z=0;
                v.velocity=run.Normalize()*runningSpeed(&b);
                b.f_think_time=m.prime+concTime(wp(m.land)-v.origin)+.01f;
                check(jumpRun(&b,m)&&(v.button&IN_JUMP),"handheld jump");
                v.flags=0;b.f_think_time=m.prime+4.12f;
                check(jumpRun(&b,m)&&!m.held && command[0]=='-',"release after fuse");
                primed=true;break;
            }
            if(!primed){
                setup(type,takeoff);b.bot_has_flag=true;
                check(directCap(&b,m) && m.land==stage+3,"safe direct handheld alternate");
                release(&b,m);
            }else check(m.land==stage+3,"only prime for the active cap");
        }
        if(stage==2) {
            setup(TFC_CLASS_MEDIC,475);b.bot_has_flag=true;
            offsetSeed=2;branch(&b,m);
            check(m.mode==Free && m.chosen,"normal cap route remains");
            for(int side=0;side<2;side++){
                setup(TFC_CLASS_MEDIC,475);b.bot_has_flag=true;offsetSeed=0;
                check(drive(&b) && m.mode==Tunnel && b.goto_wp==785,"choose service ladder");
                m.lane=side;
                int prev=475;
                for(int node:{785,819,side?841:828}){
                    check(route(prev,node,0),"connected tunnel leg");
                    b.pEdict->v.origin=wp(node);b.f_think_time+=.1f;drive(&b);prev=node;
                }
                check(m.mode==Free && b.current_wp==prev && route(prev,5,0),"pit rejoin");
            }
            for(int start:{525,697}) {
                setup(TFC_CLASS_SOLDIER,start,1);b.goto_wp=893;planJump(&b,m);
                check(m.mode==RunUp && m.land==(start==525?856:859),"Red lower ramp return");
            }
            setup(TFC_CLASS_SOLDIER,828);b.bot_has_flag=true;planJump(&b,m);
            check(m.mode==Free && !m.held,"skip left non-cap pit flank");
            setup(TFC_CLASS_SOLDIER,841);b.bot_has_flag=true;planJump(&b,m);
            check(m.mode==Free && !m.held,"skip right non-cap pit flank");
            setup(TFC_CLASS_SOLDIER,513);
            check(!take(&b,m,513,479,Combo) && !take(&b,m,513,479,HandFrag) && !m.held,
                  "Blue Soldier never spends a grenade on an intermediate jump");
            b.bot_has_flag=true;check(!take(&b,m,513,479,Combo),"no combo short of cap");
            continue;
        }
        setup(TFC_CLASS_SOLDIER,stage?379:849,1);b.goto_wp=stage?887:883;
        planJump(&b,m);
        check(m.mode==RunUp && m.boost==Rocket,"healthy red exit");
        setup(TFC_CLASS_SCOUT,stage?307:67);
        const auto& tr=tracks[stage];
        const std::string names=std::string(VULPINE_DAM_MAP,damEntityOffset)+"func_train"+char(0)+tr.cart+char(0)+tr.door;
        world.pStringBase=names.c_str();
        car=door=edict_t{};car.v.classname=damEntityOffset;car.v.targetname=damEntityOffset+sizeof("func_train");
        door.v.targetname=car.v.targetname+1+std::strlen(tr.cart);
        door.v.absmin.z=tr.openZ-50;
        position(tr.p[tr.station]);branch(&b,m);
        check(!m.chosen && m.mode==Free,"closed bypass");
        door.v.absmin.z=tr.openZ+10;b.f_think_time+=.5f;branch(&b,m);
        check(m.mode==Approach && m.cart==&car,"open cart assignment");
        auto& v=b.pEdict->v;
        v.origin=wp(tr.start);
        for(int i=0;i<tr.station;i++) {
            check(ride(&b,m),"heading to station");
            v.origin=tr.p[i];ride(&b,m);
        }
        v.origin=tr.p[tr.station]+Vector(0,0,42);
        check(ride(&b,m)&&!(v.button&IN_USE),"no dispatch off cart");
        v.groundentity=&car;ride(&b,m);
        forwardDir=(tr.lever-v.origin-v.view_ofs).Normalize();
        b.f_think_time+=.2f;ride(&b,m);
        check((v.button&IN_USE)&&m.useCount==1,"lever use");
        car.v.velocity=Vector(0,340,0);ride(&b,m);
        check(m.mode==Riding&&!(v.button&IN_USE),"no held use");
        for(int i=tr.station+1;i<tr.terminal;i++){
            position(tr.p[i]);v.origin=tr.p[i]+Vector(0,0,42);
            check(ride(&b,m)&&!b.f_move_speed&&!b.f_side_speed && !(v.button&IN_JUMP),"stay aboard");
        }
        position(tr.p[tr.terminal]);v.origin=tr.p[tr.terminal]+Vector(0,0,42);
        check(ride(&b,m)&&m.mode==Leaving,"disembark");
        v.groundentity=nullptr;
        for(int i=tr.terminal+1;i<=tr.last;i++) {
            v.origin=tr.p[i];ride(&b,m);
        }
        check(m.mode==Free&&b.current_wp==tr.end,"resume at train exit");
        m.mode=Boarding;m.cart=nullptr;m.step=tr.station;v.origin=tr.p[tr.station];
        check(ride(&b,m)&&m.mode==Walking,"missing cart walk");
        b.f_think_time=m.limit+1;
        check(!ride(&b,m)&&m.mode==Free,"hard timeout");
        car=door=edict_t{}; // Their string offsets belong to this train scene.
        world.pStringBase=VULPINE_DAM_MAP;
    }
    std::cout<<"Movement, class roles, supplies, coordination and input checks passed.\n";
}
