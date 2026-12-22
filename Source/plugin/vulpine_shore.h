// SPDX-License-Identifier: GPL-2.0-or-later
// Recover from a fall outside the graph. Route to the wet side of the
// brush, climb without jumping off, then walk clear before taking jobs.
struct Bank {
    enum Step { None, Bend, Swim, Climb, Walk, Join } step=None;
    edict_t* owner=nullptr;
    int team=-1,stage=-1,join=-1;
    unsigned graph=0;
    float life=0,last=-1,scan=0,progress=0,best=1e6f,avoidUntil=0,landed=0;
    Vector corner{0,0,0},entry{0,0,0},axis{0,0,0},land{0,0,0},old{0,0,0};
    bool ladder=false;
    void advance(Step s,float now){step=s;progress=now;best=1e6f;}
};
inline Bank banks[32]{};
inline bool bankClear(const bot_t* b,Vector a,Vector z){
    return hullFree(b->pEdict,a,z) && !VulpineHazard(z-Vector(0,0,32));
}
inline bool bankLeg(const bot_t* b,Vector from,Vector to){
    if(!bankClear(b,from,to))return false;
    const auto d=to-from;
    for(int k=1;k*40<d.Length2D();++k){
        const auto q=from+d*(k*40.f/d.Length2D())-Vector(0,0,30);
        auto c=POINT_CONTENTS(q);
        if(c==CONTENTS_SLIME || c==CONTENTS_LAVA || VulpineHazard(q))return false;
    }
    return true;
}
inline bool bankRamp(const bot_t* b,Vector from,Vector dir,Vector& end){
    const Vector up(0,0,18);
    Vector p=from;
    int level=0;
    for(int k=0;k<36;++k){
        Vector q=p+dir*16;
        if(!bankClear(b,p+up,q+up))return false;
        TraceResult t{};
        g_engfuncs.pfnTraceHull(q+up,q-up,1,1,b->pEdict,&t);
        if(t.fStartSolid || t.fAllSolid || t.flFraction>=1 || t.vecPlaneNormal.z<.71f)return false;
        q.z+=18.125f-36*t.flFraction;
        if(q.z<p.z-3 || VulpineHazard(q-Vector(0,0,36)))return false;
        level=(q.z>from.z+38 && std::fabs(p.z-q.z)<1.f)?level+1:0;
        if(level>=3){
            Vector n;
            return terrain(b,q,end,n) && std::fabs(end.z-q.z)<5 && n.z>.94f;
        }
        p=q;
    }
    return false;
}
inline bool findBank(bot_t* b,Bank& s){
    const auto& v=b->pEdict->v;
    const Vector here=standing(v),lift(0,0,3),from=here+lift;
    const float now=b->f_think_time;
    float best=1e6f;
    auto offer=[&](Vector corner,Vector entry,Vector land,Vector axis,bool ladder){
        const bool bend=(entry-corner).Length2D()>2;
        float cost=(corner-from).Length2D()+(entry-corner).Length2D()+
            (ladder?108.f:(land-entry).Length2D()*.57f)+(bend?55.f:0.f);
        if(indexOK(b->goto_wp))cost+=std::min(1800.f,(wp(b->goto_wp)-land).Length2D())*.14f;
        if(now<s.avoidUntil && (land-s.old).Length2D()<80)cost+=1800;
        if(cost>=best || !bankLeg(b,from,corner) || (bend && !bankLeg(b,corner,entry)))return;
        best=cost;s.corner=corner;s.entry=entry;s.axis=axis;s.land=land;s.ladder=ladder;
        s.advance(bend?Bank::Bend:Bank::Swim,now);
    };
    // A horizontal ray gives the uphill bearing, independent of texture,
    // brush orientation, or an authored pair of ramp markers.
    for(int k=0;k<12;k++){
        float a=k*.523598776f;
        Vector ray(std::cos(a),std::sin(a),0);
        TraceResult t{};
        UTIL_TraceLine(from,from+ray*565,ignore_monsters,b->pEdict,&t);
        auto n=t.vecPlaneNormal;
        if(t.fStartSolid || t.flFraction>=1 || n.z<.71f || n.z>.988f)continue;
        Vector axis=Vector(-n.x,-n.y,0).Normalize();
        if(DotProduct(ray,axis)<.49f)continue;
        // Intercept the submerged toe, not the upper face of the ramp.
        const float setback=22+(39*n.z/n.Length2D());
        Vector base=t.vecEndPos-axis*setback;
        base.z=from.z;
        if(DotProduct(base-from,axis)<0)base=from;
        Vector high;
        if(!bankClear(b,from,base) || !bankRamp(b,base-lift,axis,high))continue;
        offer(base,base,high,axis,false);
    }
    edict_t* e=nullptr;
    while((e=FIND_ENTITY_BY_CLASSNAME(e,"func_ladder")) && !FNullEnt(e)){
        if(e->free || (e->v.flags&FL_KILLME))continue;
        auto lo=e->v.absmin,hi=e->v.absmax,center=(lo+hi)*.5f;
        if(lo.z>here.z+30 || hi.z<here.z-28 || hi.z>here.z+580 ||
           (center-here).Length2D()>1450)continue;
        const Vector extent=hi-lo;
        const Vector across=extent.x<extent.y?Vector(1,0,0):Vector(0,1,0);
        center.z=from.z;
        for(float sign:{1.f,-1.f}){
            Vector axis=across*sign;
            const float radius=DotProduct(extent,across)*.5f;
            Vector contact=center-axis*(radius+20),entry=contact-axis*27;
            Vector upper=center+axis*48;
            upper.z=hi.z+36;
            Vector land,n;
            if(!terrain(b,upper,land,n) || std::fabs(land.z-upper.z)>25 || n.z<.86f)continue;
            Vector top=contact;top.z=land.z+4;
            if(!bankClear(b,entry,contact) || !bankClear(b,contact,top) ||
               !bankClear(b,top,land+Vector(0,0,4)))continue;
            if((here-contact).Length2D()<26 && std::fabs(DotProduct(from-contact,axis))<18)
                entry=from;
            if(bankClear(b,from,entry))offer(entry,entry,land,axis,true);
            else {
                // Back off the wall to get around bridge piers and trim.
                for(float back:{0.f,92.f,208.f,330.f}){
                    Vector q=entry-axis*back;
                    offer(from+axis*DotProduct(q-from,axis),entry,land,axis,true);
                    offer(q,entry,land,axis,true);
                }
            }
        }
    }
    return best<1e6f;
}
inline int bankNode(const bot_t* b,Vector from){
    float best=1200;int picked=-1;
    for(int j=0;j<num_waypoints;++j){
        if(!transit(j,b->current_team) || !vulpine::profiles::usable(j,b->current_team))continue;
        Vector d=wp(j)-from;
        float score=d.Length2D();
        if(score>975 || score>=best || std::fabs(d.z)>23)continue;
        if(indexOK(b->goto_wp) && !route(j,b->goto_wp,b->current_team))score+=180;
        if(score>=best)continue;
        Vector mid=from+d*.5f;
        if(!dryCorridor(b,from,mid) || !dryCorridor(b,mid,wp(j)))continue;
        best=score;picked=j;
    }
    return picked;
}
inline Vector bankWish(const Bank& s,Vector here){
    if(s.step==Bank::Climb)return s.axis*100;
    Vector q=s.step==Bank::Bend?s.corner:s.step==Bank::Swim?s.entry:
             s.step==Bank::Join?wp(s.join):s.land;
    Vector d=q-here;d.z=0;return d;
}
inline bool shoreAim(bot_t* b){
    auto& v=b->pEdict->v;auto& s=banks[b-bots];
    if(!v.waterlevel && s.step==Bank::None)return false;
    const auto& m=state[b-bots];const auto now=b->f_think_time;
    if(s.owner!=b->pEdict || s.life!=b->last_spawn_time || s.graph!=vulpineGraphRevision ||
       s.team!=b->current_team || s.stage!=VulpineRelayStage() || now<s.last || now>s.last+.65f){
        s={};s.owner=b->pEdict;s.life=b->last_spawn_time;s.team=b->current_team;
        s.stage=VulpineRelayStage();s.graph=vulpineGraphRevision;
    }
    s.last=now;
    if((v.waterlevel && v.watertype!=CONTENTS_WATER && v.watertype!=0) ||
       b->nadePrimed || b->sentryThrow.gun || (m.player==b->pEdict && m.spawn==b->last_spawn_time &&
        (m.held || m.mode==Plant || m.mode==Riding || m.mode==Tunnel))){
        s.step=Bank::None;return false;
    }
    const auto here=standing(v);
    if(s.step==Bank::None){
        if(!v.waterlevel || s.scan>now)return false;
        // Leave deliberate swimming and working ladder chains alone.
        int i=b->current_wp;
        if(indexOK(i) && (rung(i) || (std::fabs(here.z-wp(i).z)<48 &&
            ((wp(i)-here).Length2D()<310 || POINT_CONTENTS(wp(i))==CONTENTS_WATER))) &&
            !b->routeFailureTally && b->f_navProblemStartTime<=0 && b->f_current_wp_deadline>now)return false;
        s.scan=now+.52f;
        if(!findBank(b,s))return false;
        walks[b-bots]={};turns[b-bots]={};autoClimbs[b-bots]={};
    }
    const bool attached=v.movetype==MOVETYPE_FLY;
    const bool dry=!v.waterlevel && !attached && (v.flags&FL_ONGROUND);
    if(s.step==Bank::Bend && (here-s.corner).Length2D()<19 &&
       bankClear(b,here+Vector(0,0,3),s.entry))s.advance(Bank::Swim,now);
    if((s.step==Bank::Swim && (here-s.entry).Length2D()<13) ||
       (attached && s.ladder && s.step!=Bank::Climb && (here-s.entry).Length2D()<65 && here.z<s.land.z-2))
        s.advance(s.ladder?Bank::Climb:Bank::Walk,now);
    if(s.step==Bank::Climb && here.z>=s.land.z-1)s.advance(Bank::Walk,now);
    if(dry && s.step!=Bank::Join && here.z>=s.land.z-6 && (here-s.land).Length2D()<25){
        s.join=bankNode(b,here);
        b->current_wp=s.join;b->branch_waypoint=-1;b->curr_wp_diff=-1;
        b->f_navProblemStartTime=0;b->routeFailureTally=0;b->f_current_wp_deadline=now+BOT_WP_DEADLINE;
        if(s.join<0){s.step=Bank::None;return false;}
        s.landed=now;s.advance(Bank::Join,now);
    }
    if(s.step==Bank::Join && (!dry || now-s.landed>.32f || !transit(s.join,b->current_team) ||
       (here-wp(s.join)).Length2D()<45 || closeBuild(b))){s.step=Bank::None;return false;}
    Vector wish=bankWish(s,here);
    float left=s.step==Bank::Climb?s.land.z-here.z:wish.Length2D();
    if(left<s.best-4){s.best=left;s.progress=now;}
    else if(now>s.progress+1.15f){
        s.old=s.land;s.avoidUntil=now+3.5f;s.scan=now;s.step=Bank::None;return false;
    }
    b->branch_waypoint=-1;b->f_pause_time=b->f_duck_time=0;
    b->f_bunnyHopTime=b->f_dontEvadeTime=now+.25f;
    if(s.step==Bank::Climb)wish.z=155;
    BotSetFacing(b,v.origin+v.view_ofs+wish);
    return true;
}
inline void shoreInput(bot_t* b){
    const auto& s=banks[b-bots];auto& v=b->pEdict->v;
    v.button&=~(IN_DUCK|IN_JUMP|IN_ATTACK|IN_ATTACK2);
    b->f_vertical_speed=0;
    Vector d=bankWish(s,standing(v));
    if(s.step==Bank::Climb || (s.ladder && v.movetype==MOVETYPE_FLY)){
        pressRungs(b,s.axis);
        if(v.waterlevel && v.movetype!=MOVETYPE_FLY)b->f_vertical_speed=115;
        return;
    }
    const float pace=s.step==Bank::Join?230.f:s.step==Bank::Walk?188.f:
        std::clamp(d.Length2D()*5.f,53.f,210.f);
    directSpeed(b,d.Normalize()*std::min(pace,b->f_max_speed));
    if(v.waterlevel>1)b->f_vertical_speed=s.step==Bank::Walk?116.f:48.f;
}
