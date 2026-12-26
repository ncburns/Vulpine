// Modified for Vulpine on 2026-12-24.
// SPDX-License-Identifier: GPL-2.0-or-later
// A horizontal quadratic follows a single bank around a corner. The
// measured height curve still comes from the takeoff and landing floors.
inline bool cornerPath(bot_t* b,Vector a,Vector z,float peak,Vector& bow){
    if(heavyClass(b))return false;
    Vector d=z-a;
    float dz=d.z;d.z=0;
    float run=d.Length2D();
    if(run<205 || run>902 || peak<dz+18 || peak<=0)return false;
    float g=g_engfuncs.pfnCVarGetFloat?CVAR_GET_FLOAT("sv_gravity"):800.f;
    if(g<100 || g>2000)g=800;
    if(b->pEdict->v.gravity>0)g*=b->pEdict->v.gravity;
    float sec=std::sqrt(2*peak/g)+std::sqrt(2*(peak-dz)/g);
    if(run>sec*493.f || !dryStep(b,z) || POINT_CONTENTS(z-Vector(0,0,30))!=CONTENTS_EMPTY)return false;
    const Vector axis=d.Normalize(),lateral(-axis.y,axis.x,0);
    const auto& v=b->pEdict->v;
    Vector move=v.velocity;move.z=0;
    const bool live=(standing(v)-a).Length2D()<72 && move.Length2D()>120;
    const float first=DotProduct(move,lateral)>=0?1.f:-1.f;
    const float pace=std::max(160.f,runningSpeed(b));
    float gain=g_engfuncs.pfnCVarGetFloat?CVAR_GET_FLOAT("sv_airaccelerate"):10.f;
    if(gain<=0)return false;
    // Do not round a corner into a gap or depend on an instant yaw change.
    if(!dryStep(b,z+lateral*16) || !dryStep(b,z-lateral*16))return false;
    for(float fraction:{.105f,.16f,.225f,.28f}){
        const float offset=run*fraction;
        if(8*offset/(sec*sec)>.55f*pace*std::min(gain,10.f) ||
           run*std::sqrt(1+5.34f*fraction*fraction)>sec*510.f)continue;
        for(float sign:{first,-first}){
            Vector candidate=lateral*(offset*sign);
            if(live && DotProduct(move.Normalize(),(d+candidate*4).Normalize())<.59f)continue;
            // Test the full standing hull and a little extra on the inside
            // of the curve, where steering lag would otherwise clip trim.
            if(!arcClear(b,a,z,peak,candidate) ||
               !arcClear(b,a,z,peak,candidate-lateral*(sign*12)))continue;
            bow=candidate;return true;
        }
    }
    return false;
}
inline bool flightPath(bot_t* b,Vector a,Vector z,float peak,Vector& bow){
    bow=Vector(0,0,0);
    return arcClear(b,a,z,peak) || cornerPath(b,a,z,peak,bow);
}
inline Vector launchAim(const Move& m,Vector target){
    return target+m.bow*4;
}
// In sustained human turns the view generally follows the tangent,
// a few degrees from the travel heading. Turning straight toward a
// distant point can turn the camera across the whole arc in one tick.
inline Vector bankHeading(Vector heading,Vector goal){
    Vector left(-heading.y,heading.x,0);
    goal.z=0;
    float lateral=DotProduct(left,goal.Normalize());
    return (heading+left*std::clamp(lateral,-.085f,.085f)).Normalize();
}
// Follow the tangent using actual horizontal progress. The flight can
// vary with the impulse and server settings. Never assign game velocity.
inline bool followBend(bot_t* b,const Move& m,Vector target){
    if(m.bow.Length2D()<1)return false;
    auto& v=b->pEdict->v;
    Vector delta=target-m.start;delta.z=0;
    Vector motion=v.velocity;motion.z=0;
    const float run=delta.Length2D(),speed=motion.Length2D();
    if(run<100 || speed<65)return false;
    const Vector axis=delta.Normalize(),side=m.bow.Normalize();
    const float along=DotProduct(v.origin-m.start,axis);
    float u=std::clamp(along/run,0.f,1.f);
    if(u>.84f || run-along<67.f)return false;
    const float off=DotProduct(v.origin-m.start,side);
    const float desired=4*m.bow.Length2D()*u*(1-u);
    const float speedAlong=std::max(60.f,DotProduct(motion,axis));
    float ahead=std::min(.98f,u+std::clamp(speedAlong*.042f/run,.015f,.09f));
    float slope=4*m.bow.Length2D()*(1-2*ahead)/run;
    Vector want=axis*speedAlong+side*(speedAlong*slope+std::clamp((desired-off)*6.f,-165.f,165.f));
    Vector heading=motion.Normalize(),cross(-heading.y,heading.x,0);
    float error=DotProduct(want.Normalize(),cross)*speed;
    float gain=g_engfuncs.pfnCVarGetFloat?CVAR_GET_FLOAT("sv_airaccelerate"):10.f;
    if(gain<=0)return false;
    const float input=std::clamp(error/(.055f*gain),-b->f_max_speed,b->f_max_speed);
    // Keep a small positive projection onto the real velocity. A hard
    // forward command here would saturate air acceleration.
    const Vector wish=cross*input+heading*(std::fabs(input)*8.f/speed);
    v.button&=~(IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT);
    if(v.velocity.z>0)v.button|=IN_DUCK;
    BotSetFacing(b,v.origin+v.view_ofs+bankHeading(heading,want)*200);
    steer(b,v.origin+wish,std::min(b->f_max_speed,wish.Length2D()),false);
    return true;
}
