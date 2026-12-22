// FG3, 2026-12-19. Feed four whole airborne intervals through the input
// code while advancing synthetic player state along the Intake catwalk.
        if(!stage){
          for(int cls=1;cls<=9;cls++){
            setup(cls,86,0);
            b.bot_has_flag=true;b.goto_wp=3;b.branch_waypoint=-1;m.routePicked=true;m.laneVia=-1;
            b.f_max_speed=250;
            v.velocity=Vector(0,250,0);v.v_angle.y=v.ideal_yaw=90;
            int segment[]={86,101,102,103};
            for(int n=0;n<4;n++){
                b.current_wp=segment[n];v.flags=FL_ONGROUND;
                v.button=v.oldbuttons=0;
                b.f_move_speed=n?135:250;
                Vector base=wp(86)+Vector(0,168*n,0);v.origin=base;
                check(runFlag(&b,m) && b.goto_wp==3 && hop(&b,true,800,10) && (v.button&IN_JUMP),
                      "four consecutive carrier takeoffs");
                check(!(v.button&IN_DUCK),"no ground crouch during takeoff");
                float last=0;
                for(int tick=1;tick<=7;++tick){
                    float phase=tick*.125f;
                    v.origin=base+Vector(0,phase*168,180*phase*(1-phase));
                    b.f_think_time+=.084f;v.flags=0;v.oldbuttons=v.button;v.button=0;
                    v.velocity.z=268.f*(1-2*phase);
                    if(v.oldbuttons&IN_DUCK)v.flags|=FL_DUCKING;
                    b.f_move_speed=0;
                    const float before=v.v_angle.y;
                    check(hop(&b,true,800,10) && !(v.button&IN_JUMP) && !b.f_move_speed,
                          "release jump during flight without forward input");
                    const float turn=std::remainder(v.v_angle.y-before,360.f);
                    if(hops[0].wide)
                        check(std::fabs(turn)<=111.f*.084f && turn*b.f_side_speed<0,
                              "match key and camera direction through carrier turns");
                    else check(std::fabs(b.f_side_speed-last)<81,"taper in a narrow lane");
                    check(!(v.button&IN_DUCK) && v.velocity.y==250 && !(v.button&IN_JUMP),
                          "no routine tuck at sustained carrier speed");
                    last=b.f_side_speed;
                }
                b.f_think_time+=.084f;
            }
            v.flags=FL_ONGROUND;v.button=v.oldbuttons=0;b.f_move_speed=250;
            v.origin=wp(102);b.current_wp=102;v.button=IN_ATTACK;
            check(!hop(&b,true,800,10) && !(v.button&IN_JUMP),"yield to carrier combat");
            b.bot_has_flag=false;v.button=0;b.enemy.ptr=&other;b.enemy.f_lastSeen=b.f_think_time;b.enemy.f_seenDistance=300;
            check(!hop(&b,true,800,10),"let a noncarrier face immediate combat");
          }
          setup(TFC_CLASS_SOLDIER,117,0);b.goto_wp=3;b.branch_waypoint=-1;b.f_move_speed=250;
          v.velocity=Vector(0,250,0);v.v_angle.y=v.ideal_yaw=90;
          b.bot_has_flag=true;v.health=32;
          check((wp(3)-v.origin).Length2D()<900 && !directCap(&b,m) && hop(&b,true,800,10),
                "carrier can hop when rocket jump isn't available");
          v.origin=wp(132);v.button=0;b.current_wp=132;b.f_think_time+=1;
          check(!hop(&b,true,800,10),"do not hop past the cap");
          std::cout<<"Nine Blue carrier classes, four linked hops over 672 units each. Combat and landing vetoes passed.\n";
        }
