// Modified for FoXBot FG5.4 Universal on 2026-12-19. See the accompanying change notes.
// Modified for FoXBot FG5.2 Universal on 2026-12-19. See the accompanying change notes.
// SPDX-License-Identifier: GPL-2.0-or-later
// FG5.1 Universal, 2026-12-19. A crouched defensive round is calibrated
// from its resting place, not the first point on the ground it crosses.
// Read-only observations. All steering and firing go through player input.
constexpr float minimumSetback=180.f;
constexpr float flagMinimum=254.f;
// Reserve more ground for the first bounce before the bot starts aiming.
// A constrained stair or ledge can require a shorter, verified lane.
constexpr float firstFlagRange=350.f;
constexpr float maximumSetback=405.f;
constexpr float padRadius=38.f;
// An opening round was carrying roughly 2-3 player widths past the drop.
// Start 80 units short in the range model. Keep the firing post and the
// intended point at the flag, and learn the actual roll from clean shots.
constexpr float openingRoll=80.f;
struct FlagRoll {
    const edict_t* owner=nullptr;
    unsigned graph=0;
    int serial=0;
    float last=0,extra=openingRoll;
};
inline FlagRoll rolls[32]{};
inline float& flagRoll(const bot_t* b){
    auto& sample=rolls[b-bots];
    if(sample.graph!=fgGraph || sample.owner!=b->pEdict ||
       sample.serial!=b->pEdict->serialnumber || sample.last>b->f_think_time)
        sample={b->pEdict,fgGraph,b->pEdict->serialnumber,0,openingRoll};
    sample.last=b->f_think_time;
    return sample.extra;
}
inline float openingDistance(const bot_t* b,bool slope){
    // Carry a long, clean landing into the next setup, even when the
    // flag has changed hands. Leave space to brake before the far limit.
    return firstFlagRange+(slope?0.f:std::clamp(flagRoll(b)-openingRoll,0.f,36.f));
}
inline float flagStandMin(Vector post,Vector target,bool measured){
    return measured?flagMinimum:std::max(flagMinimum,(post-target).Length2D()-4.f);
}
struct PipeRange {
    Vector from{0,0,0},line{0,0,0};
    const edict_t* tracked=nullptr;
    int serial=0;
    float peak=0,pitch=0,reach=0,atPitch=0,perDegree=11.f,drift=0;
    bool precise=false,slope=false,measured=false,flagAim=false;
    float opener=openingRoll;
    float requested(float distance)const{
        // Steep first round. Tune subsequent shots using the observed
        // flat-ground reach, including bounce, roll and muzzle offset.
        // Stand farther from a dropped flag without flattening the first
        // shot to compensate for the extra distance. Calibrate on the centre.
        const float nominal=slope?86.f:(flagAim?81.f:77.f);
        const float standard=flagAim?firstFlagRange+opener:226.f;
        const float angle=measured?atPitch+(reach-distance)/perDegree:
             nominal+(standard-distance)/(slope?32.f:(flagAim?18.f:11.f));
        return std::clamp(angle,slope?59.f:48.f,88.4f);
    }
    float setback()const{
        if(!measured)return flagAim?firstFlagRange:226.f;
        // If pitching any more steeply will not work, take another
        // step back. Retain room for small corrections in either direction.
        return std::clamp(reach+(atPitch-79.f)*perDegree,flagAim?268.f:208.f,flagAim?376.f:358.f);
    }
    void observe(float dist,float side,bool lowerBound){
        if(dist<20.f || !std::isfinite(dist) || !std::isfinite(side))return;
        if(lowerBound && dist<reach && measured && pitch>=atPitch)return;
        dist=std::min(dist,720.f);
        if(!lowerBound && measured && std::fabs(atPitch-pitch)>2.2f){
            float k=(dist-reach)/(atPitch-pitch);
            if(k>=3 && k<=25)perDegree=.4f*perDegree+.6f*k;
        }
        if(!lowerBound && std::fabs(side)<42.f)drift=std::clamp(.22f*drift+.78f*side,-21.f,21.f);
        atPitch=pitch;reach=dist;measured=true;
    }
};
inline bool restingPipe(const edict_t* e){
    if(e->v.waterlevel || e->v.velocity.Length()>16.f)return false;
    // Near the top of an arc a slowly moving round is not on the ground.
    // A zero velocity also covers engines that clear the ground flag.
    return (e->v.flags&FL_ONGROUND) || e->v.velocity.Length()<1.f;
}
inline bool floorLane(const bot_t* b,Vector from,Vector to,bool slope){
    // Reject a groove, an acid pool or a gap underneath a low bounce.
    // The endpoints can differ slightly in height across a raised pad.
    const int pieces=std::clamp(int(std::ceil((to-from).Length2D()/24.f)),2,24);
    for(int i=1;i<=pieces;i++){
        Vector q=from+(to-from)*(float(i)/pieces);
        TraceResult tr{};
        UTIL_TraceLine(q+Vector(0,0,48),q-Vector(0,0,64),ignore_monsters,b->pEdict,&tr);
        if(tr.fStartSolid || tr.fAllSolid || tr.flFraction>=1 || tr.vecPlaneNormal.z<.7f ||
           std::fabs(tr.vecEndPos.z-q.z)>(slope?28.f:15.f) ||
           POINT_CONTENTS(tr.vecEndPos+Vector(0,0,4))!=CONTENTS_EMPTY)return false;
    }
    return true;
}
inline Vector pitchAim(const PipeRange& shot,Vector eye,Vector desired){
    Vector ray=desired-eye;ray.z=0;
    float length=ray.Length2D();
    Vector unit=ray.Normalize();
    const float angle=shot.requested(length)*.01745329252f;
    unit=(ray-Vector(-unit.y,unit.x,0)*shot.drift).Normalize();
    return eye+(unit*std::cos(angle)-Vector(0,0,std::sin(angle)))*256.f;
}
inline bool onPitch(const bot_t* b,Vector aim){
    Vector f;auto& v=b->pEdict->v;
    UTIL_MakeVectorsPrivate(v.v_angle,f,nullptr,nullptr);
    Vector g=(aim-v.origin-v.view_ofs).Normalize();
    // A steep shot can pass a 3D dot test even while facing sideways.
    if(DotProduct(f,g)<.99977f)return false;
    f.z=g.z=0;
    return f.Length2D()>.01f && DotProduct(f.Normalize(),g.Normalize())>.9996f;
}
