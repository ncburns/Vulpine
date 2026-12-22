// SPDX-License-Identifier: GPL-2.0-or-later
// FoXBot FG5.7 Universal, 2026-12-19. Included inside namespace fg.
// Estimate an actual frag from the first unobstructed part of flight.
// Only observe our own grenade. Nothing here moves or edits a projectile.
struct FragModel {
    unsigned graph=0;
    edict_t *player=nullptr;
    int serial=0;
    float speed=580,gravity=1,pitch=0,height=0;
    float time=-1,spawn=0,last=-1;
    int samples=0;
    Vector start{0,0,0},axis{0,0,0};
    float elevation=0;
};
inline FragModel spyFrags[32]{};
inline FragModel& fragModel(const bot_t* b){
    auto& r=spyFrags[b-bots];
    if(r.graph!=fgGraph || r.player!=b->pEdict || r.serial!=b->pEdict->serialnumber ||
       b->f_think_time<r.last){
        r={};r.graph=fgGraph;r.player=b->pEdict;r.serial=b->pEdict->serialnumber;
    }
    r.last=b->f_think_time;
    return r;
}
inline float fragGravity(){
    float g=g_engfuncs.pfnCVarGetFloat?CVAR_GET_FLOAT("sv_gravity"):800.f;
    return g>0?std::clamp(g,240.f,1400.f):800.f;
}
inline void expectFrag(bot_t* b){
    auto& a=fragModel(b);auto& v=b->pEdict->v;
    a.time=-1;
    if(v.velocity.Length()>32 || !(v.flags&FL_ONGROUND))return;
    Vector dir;
    UTIL_MakeVectorsPrivate(v.v_angle,dir,nullptr,nullptr);
    if(dir.Length2D()<.32f)return;
    a.elevation=std::atan2(dir.z,dir.Length2D());
    dir.z=0;a.axis=dir.Normalize();a.start=v.origin+v.view_ofs;
    a.time=b->f_think_time;a.spawn=b->last_spawn_time;
}
inline void sampleFrag(bot_t* b){
    if(spyFrags[b-bots].time<0)return;
    auto& a=fragModel(b);
    float elapsed=b->f_think_time-a.time;
    if(a.time<0 || elapsed<0 || elapsed>.34f || b->last_spawn_time!=a.spawn){a.time=-1;return;}
    edict_t* e=nullptr;
    while((e=FIND_ENTITY_BY_CLASSNAME(e,"tf_weapon_normalgrenade")) && !FNullEnt(e)){
        const auto& v=e->v;
        if(e->free || v.owner!=b->pEdict || (v.flags&(FL_KILLME|FL_ONGROUND)))continue;
        Vector d=v.origin-a.start;
        float speed=v.velocity.Length2D(),reach=DotProduct(d,a.axis);
        if(speed<170 || reach<8 || reach>122 || DotProduct(v.velocity,a.axis)<speed*.98f ||
           std::fabs(d.x*a.axis.y-d.y*a.axis.x)>24 || !clear(a.start,v.origin))continue;
        float dt=reach/speed;
        if(dt>.205f || dt>elapsed+.075f)continue;
        float scale=v.gravity>0?v.gravity:1.f;
        if(scale<.35f || scale>1.35f)continue;
        float g=fragGravity()*scale;
        float vertical=v.velocity.z+g*dt;
        float total=std::hypot(vertical,speed),bias=std::atan2(vertical,speed)-a.elevation;
        float height=d.z-(v.velocity.z+.5f*g*dt)*dt;
        if(total<330 || total>850 || std::fabs(bias)>.48f || std::fabs(height)>32)continue;
        const float blend=a.samples?.46f:1.f;
        a.speed+=blend*(total-a.speed);a.pitch+=blend*(bias-a.pitch);
        a.gravity+=blend*(scale-a.gravity);a.height+=blend*(height-a.height);
        a.samples++;a.time=-1;
        break;
    }
}
// Solve both arcs to the actual turret height. Leave a margin for slight
// motion and spread at the outer edge of the range. Prefer the low arc.
inline bool sentryArc(const bot_t* b,const edict_t* gun,Vector eye,Vector target,Toss& out){
    const auto& m=fragModel(b);
    const float g=fragGravity()*m.gravity,s=m.speed;
    Vector from=eye+Vector(0,0,m.height);
    Vector delta=target-from;
    const float d=delta.Length2D(),h=delta.z+4;
    if(d<208 || d>645 || std::fabs(h)>310)return false;
    const float u=s*s,disc=u*u-g*(g*d*d+2*h*u);
    if(disc<.037f*u*u)return false;
    delta.z=0;delta=delta.Normalize();
    const float root=std::sqrt(disc);
    for(float num:{u-root,u+root}){
        float arc=std::atan2(num,g*d),pitch=arc-m.pitch;
        if(pitch>1.19f || pitch<-.78f)continue;
        float seconds=d/(s*std::cos(arc));
        if(seconds<.30f || seconds>1.49f)continue;
        Vector previous=from;
        bool clearPath=true;
        const int steps=std::clamp(1+int(seconds*21),10,32);
        for(int i=1;i<=steps;++i){
            float t=seconds*i/steps;
            Vector p=from+delta*(d*i/steps)+Vector(0,0,t*(s*std::sin(arc)-.5f*g*t));
            TraceResult tr{};
            UTIL_TraceLine(previous,p,dont_ignore_monsters,b->pEdict,&tr);
            if(tr.fAllSolid || tr.fStartSolid){clearPath=false;break;}
            if(tr.pHit==gun && gun)break;
            if(tr.flFraction<1 || tr.pHit){clearPath=false;break;}
            previous=p;
        }
        if(!clearPath)continue;
        out.aim=eye+delta*d+Vector(0,0,d*std::tan(pitch));
        out.release=seconds+.105f;
        return true;
    }
    return false;
}

// A grenade can clear a low screen or pass the exposed side of a pillar.
// For a near miss require an unobstructed blast path back to the housing.
inline bool lobAtGun(bot_t* b,edict_t* gun,Vector eye,Vector point,float margin,Toss& out,bool splash=false){
    const Vector ray=point-eye;
    if(ray.Length2D()<margin+32 || ray.Length2D()>690 || !cleanLaunch(b,point,margin))return false;
    if(sentryArc(b,gun,eye,point,out))return true;
    const auto side=Vector(-ray.y,ray.x,0).Normalize();
    for(Vector offset:{Vector(0,0,31),side*35,-side*35,side*51+Vector(0,0,15),-side*51+Vector(0,0,15)}){
        const Vector contact=point+offset;
        if((contact-eye).Length2D()<margin+32 || !clear(contact,point) ||
           !cleanLaunch(b,contact,margin))continue;
        if(sentryArc(b,gun,eye,contact,out))return true;
    }
    // At the edge of the throw, aim for solid ground on the near side.
    // Require both a clear arc and a short blast path back to the gun.
    if(!splash)return false;
    const Vector ahead=Vector(ray.x,ray.y,0).Normalize();
    for(float gap:{36.f,58.f,76.f}){
        Vector probe=point-ahead*gap;
        if((probe-eye).Length2D()<margin+32)break;
        TraceResult tr{};
        UTIL_TraceLine(probe+Vector(0,0,12),probe-Vector(0,0,84),dont_ignore_monsters,b->pEdict,&tr);
        if(tr.fStartSolid || tr.fAllSolid || tr.flFraction>=1 || tr.vecPlaneNormal.z<.76f ||
           (tr.pHit && (tr.pHit->v.flags&(FL_CLIENT|FL_MONSTER))))continue;
        const Vector contact=tr.vecEndPos+Vector(0,0,5);
        if(!clear(eye,eye+Vector(0,0,16)))continue;
        if((contact-point).Length()>94 || !clear(contact,point) ||
           !cleanLaunch(b,contact,margin) || !sentryArc(b,gun,eye,contact,out))continue;
        out.release-=.085f;
        return true;
    }
    return false;
}
