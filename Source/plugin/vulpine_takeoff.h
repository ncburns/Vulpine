// Modified for Vulpine on 2026-12-24.
// SPDX-License-Identifier: GPL-2.0-or-later
// Shared by the waypoint job and the live handheld jump planner.
// f_max_speed is the server command
// ceiling. The player's actual speed cap may be much lower.
inline float runningSpeed(const bot_t* b){
    auto& v=b->pEdict->v;
    float pace=b->f_max_speed;
    if(v.maxspeed>0)pace=std::min(pace,v.maxspeed);
    // Some servers report the common ceiling even after class selection.
    // These are readiness references only. Never change player physics.
    switch(v.playerclass){
        case TFC_CLASS_HWGUY:return std::min(pace,230.f);
        case TFC_CLASS_SOLDIER:return std::min(pace,250.f);
        case TFC_CLASS_SCOUT:return std::min(pace,400.f);
        case TFC_CLASS_MEDIC:return std::min(pace,330.f);
        default:return std::min(pace,300.f);
    }
}

// Begin the jump near one ordinary ascent time before the impulse.
// Budget a little for input sampling. Higher pads still need some lift.
inline float concTime(const Vector& delta){
    float gravity=g_engfuncs.pfnCVarGetFloat?CVAR_GET_FLOAT("sv_gravity"):800.f;
    if(gravity<=0)gravity=800.f;
    float grade=delta.z/std::max(120.f,delta.Length2D());
    float lead=.350f*std::sqrt(800.f/std::clamp(gravity,300.f,1400.f));
    // A steep nearby rise needs the later, higher arc. A long,
    // low approach can afford more lead. Retain a margin for the tick.
    float correction=std::clamp(grade*.25f,-.025f,.068f);
    return 4.f-std::clamp(lead-correction,.28f,.42f);
}
inline bool forwardConc(const bot_t* b,Vector delta){
    delta.z=0;
    const Vector velocity=b->pEdict->v.velocity;
    const float speed=DotProduct(velocity,delta.Normalize());
    return delta.Length2D()>86 && speed>=std::max(152.f,runningSpeed(b)*.75f)
        && speed>=velocity.Length2D()*.93f;
}
inline bool takeoffWindow(float age,float planned){
    // Waiting for speed is useful only while a forward jump is possible.
    return age>=planned && age<=std::min(3.77f,planned+.072f);
}
