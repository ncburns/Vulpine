// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
namespace vulpine::ai {
inline bool soldierOpponent(const bot_t* b,const edict_t* e){
    return b->pEdict->v.playerclass==TFC_CLASS_SOLDIER && e && !e->free &&
        (e->v.flags&(FL_CLIENT|FL_FAKECLIENT)) && e->v.health>0 && e!=b->pEdict;
}
struct RocketShot {
    Vector aim{},impact{};
    bool clear=false,splash=false;
};
constexpr float rocketBuffer=200.f;
// Offsets in the firing frame. Aim from the muzzle, especially when a
// low wall is just below eye level or the floor is on a ramp.
inline Vector launcherOffset(Vector line){
    line=line.Normalize();
    const Vector right=Vector(line.y,-line.x,0).Normalize();
    const Vector up=CrossProduct(right,line);
    return right*8.f-up*8.f;
}
inline bool rocketLane(const bot_t* b,const edict_t* e,Vector point,bool floor,RocketShot& shot){
    const Vector eye=b->pEdict->v.origin+b->pEdict->v.view_ofs;
    if((point-eye).Length()<rocketBuffer)return false;
    Vector offset=launcherOffset(point-eye);
    Vector from=eye+offset;
    TraceResult tr{};
    g_engfuncs.pfnTraceLine(from,point,0,b->pEdict,&tr);
    if(tr.fAllSolid || tr.fStartSolid || (tr.flFraction<1 && tr.pHit!=e))return false;
    shot={point-offset,point,true,floor};return true;
}
inline RocketShot soldierShot(const bot_t* b,const edict_t* e,Vector drift){
    const auto& v=e->v;
    const Vector eye=b->pEdict->v.origin+b->pEdict->v.view_ofs;
    RocketShot shot{v.origin,v.origin,false,false};
    if((v.origin-eye).Length2D()<rocketBuffer)return shot;

    // Match the TFC RPG's measured speed. Iterate to account for the
    // runner moving toward or away from us during the rocket's flight.
    const Vector motion(v.velocity.x,v.velocity.y,0);
    const float bottom=v.mins.z<0?v.mins.z:((v.flags&FL_DUCKING)?-18.f:-36.f);
    const Vector feet=v.origin+Vector(0,0,bottom);
    float t=0;
    for(int i=0;i<4;++i)
        t=std::clamp(((feet+motion*t-eye).Length()-16.f)/900.f,0.f,1.45f);
    Vector lead=motion*t;
    if(lead.Length2D()>8){
        TraceResult walk{};
        g_engfuncs.pfnTraceLine(v.origin,v.origin+lead,1,b->pEdict,&walk);
        if(walk.fAllSolid || walk.fStartSolid)lead=Vector(0,0,0);
        else if(walk.flFraction<1)lead=lead*std::max(0.f,walk.flFraction-16.f/lead.Length2D());
    }

    // Keep configured skill error on the ground plane. Vertical drift
    // on shallow shots would send the rocket over the enemy's head.
    Vector projected=feet+lead+Vector(drift.x,drift.y,0);
    const bool airborne=!(v.flags&FL_ONGROUND);
    const bool swimming=v.waterlevel>=2 || v.movetype==MOVETYPE_FLY;
    float dz=0;
    if(airborne && !swimming){
        float g=g_engfuncs.pfnCVarGetFloat?CVAR_GET_FLOAT("sv_gravity"):800.f;
        if(g<100 || g>2000)g=800.f;
        const float gravity=(v.gravity>0?v.gravity:1.f)*g;
        dz=v.velocity.z*t-.5f*gravity*t*t;
    }
    if(!swimming){
        TraceResult ground{};
        g_engfuncs.pfnTraceLine(projected+Vector(0,0,44),projected-Vector(0,0,airborne?320:80),1,b->pEdict,&ground);
        if(!ground.fAllSolid && !ground.fStartSolid && ground.flFraction<1 && ground.vecPlaneNormal.z>=.68f){
            const auto floor=ground.vecEndPos;
            // Only target a jumper's landing if they will be close to
            // the surface by impact. Never aim through the lip of a ledge.
            if(!airborne || (feet.z+dz<=floor.z+28 && (v.velocity.z<=0 || dz<=0))){
                if(rocketLane(b,e,floor+Vector(0,0,1),true,shot))return shot;
                if(rocketLane(b,e,floor+Vector(0,0,10),true,shot))return shot;
            }else dz=std::max(dz,floor.z-feet.z);
        }
    }
    // No exposed floor. Prefer a visible predicted player hit to a
    // blind shot into the obstacle or into empty space below the player.
    Vector body=v.origin+lead+drift;
    if(airborne)body.z+=std::clamp(dz,-120.f,90.f);
    if(!rocketLane(b,e,body,false,shot))
        rocketLane(b,e,v.origin+v.view_ofs*.8f+drift,false,shot);
    return shot;
}
inline bool rocketAligned(const bot_t* b,Vector aim){
    const auto& v=b->pEdict->v;
    const float distance=(aim-v.origin-v.view_ofs).Length();
    const float tolerance=std::clamp(distance*.015f,6.f,22.f);
    return linedUp(b,aim,1.f-.5f*tolerance*tolerance/std::max(1.f,distance*distance));
}
// A sentry is stationary. Require the rocket line itself to hit the
// live bounding box. A clear eye ray can skim a parapet or door jamb.
inline bool hitsSentry(const bot_t* b,const edict_t* gun,Vector eye,Vector dir){
    if(!gun || (gun->v.origin-eye).Length2D()<rocketBuffer || dir.Length2D()<.02f)return false;
    dir=dir.Normalize();
    const Vector muzzle=eye+launcherOffset(dir);
    TraceResult tr{};
    g_engfuncs.pfnTraceLine(eye,muzzle+dir*16,0,b->pEdict,&tr);
    if(tr.fStartSolid || tr.fAllSolid || tr.flFraction<1)return false;
    g_engfuncs.pfnTraceLine(muzzle,muzzle+dir*((gun->v.origin-eye).Length()+96.f),0,b->pEdict,&tr);
    return !tr.fStartSolid && !tr.fAllSolid && tr.pHit==gun && tr.flFraction<1;
}
inline bool liveRpgHit(const bot_t* b,const edict_t* gun){
    const auto& v=b->pEdict->v;
    Vector dir;UTIL_MakeVectorsPrivate(v.v_angle,dir,nullptr,nullptr);
    return hitsSentry(b,gun,v.origin+v.view_ofs,dir);
}
inline bool gunRocketAim(const bot_t* b,const edict_t* gun,Vector eye,Vector& aim){
    const Vector size=gun->v.absmax-gun->v.absmin;
    const Vector center=size.z>0?(gun->v.absmin+gun->v.absmax)*.5f:gun->v.origin;
    Vector line=center-eye;
    if(line.Length2D()<rocketBuffer)return false;
    const Vector side=Vector(-line.y,line.x,0).Normalize()*(std::min(size.x,size.y)*.31f);
    for(float rise:{0.f,.36f,-.27f})for(float edge:{0.f,1.f,-1.f}){
        const Vector target=center+Vector(0,0,size.z*rise)+side*edge;
        const Vector point=target-launcherOffset(target-eye);
        if(hitsSentry(b,gun,eye,point-eye)){aim=point;return true;}
    }
    return false;
}
}
