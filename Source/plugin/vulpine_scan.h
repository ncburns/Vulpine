// Modified for Vulpine on 2026-12-19.
// SPDX-License-Identifier: GPL-2.0-or-later
// Included in namespace vulpine::ai.
// Look at visible, authored fire lanes. These are possible positions,
// never a query for the location of an undiscovered building.
struct Scan {
    const edict_t* who=nullptr;
    unsigned graph=0;
    int stage=-1,slot=-1,next=0;
    Vector origin{0,0,0},aim{0,0,0};
    bool has=false;
    float hold=-1;
};
inline Scan scopes[32]{};
inline bool scopePost(const bot_t* b){
    const auto& s=scopes[b-bots];
    return s.who==b->pEdict && s.graph==vulpineGraphRevision && s.hold==b->f_think_time && b->current_team==0;
}
inline bool gunLane(bot_t* b,Vector& target){
    if(b->current_team!=0 || !indexOK(b->current_wp) || !tactics(b))return false;
    auto& s=scopes[b-bots];
    const int stage=usesDamLayout()?stageIndex():int(vulpine::profiles::map.serial);
    const auto& v=b->pEdict->v;
    const float clock=b->f_think_time+float(b-bots)*.73f;
    const int slot=int(clock/1.16f);
    const Vector eye=v.origin+v.view_ofs;
    if(s.who!=b->pEdict || s.graph!=vulpineGraphRevision || s.stage!=stage || slot!=s.slot || (eye-s.origin).Length()>125){
        s.who=b->pEdict;s.graph=vulpineGraphRevision;s.stage=stage;s.origin=eye;s.slot=slot;s.has=false;
        for(int j=0;j<num_waypoints;j++){
            int i=(s.next+j)%num_waypoints;
            if(!(waypoints[i].flags&W_FL_TFC_SENTRY) || !vulpine::profiles::usable(i,1))continue;
            Vector pt=wp(i);
            float d=(pt-eye).Length();
            if(d<475 || d>4100)continue;
            int a=WaypointFindNearestAiming(pt);
            if(indexOK(a)){
                Vector dir=wp(a)-pt;dir.z=0;
                if(dir.Length2D()>1){
                    dir=dir.Normalize();
                    pt=station(i,0,dir)+dir*64;
                }
            }
            if(!clear(eye,pt)){
                Vector line=pt-eye;
                Vector side=Vector(-line.y,line.x,0).Normalize()*13.f;
                bool visible=false;
                for(Vector delta:{Vector(0,0,19),side,-side,side+Vector(0,0,13),-side+Vector(0,0,13)}){
                    if(clear(eye,pt+delta)){pt=pt+delta;visible=true;break;}
                }
                if(!visible)continue;
            }
            s.next=i+1;s.has=true;s.aim=pt;
            break;
        }
    }
    // Leave a sweep interval for guns built away from the marked sites.
    if(!s.has || clock-slot*1.16f>.73f || !clear(eye,s.aim))return false;
    target=s.aim;return true;
}
// Red holds an actual lane from the opposing route. Rank only visible
// waypoints on a viable Blue path. No query for hidden players or objects.
struct ApproachLook {
    const edict_t* who=nullptr;
    int cap=-1,slot=-1;
    unsigned graph=0;
    Vector origin{0,0,0},aim{0,0,0},last{0,0,0};
    bool valid=false;
};
inline ApproachLook approaches[32]{};
inline bool redLane(bot_t* b,Vector& target){
    if(b->current_team!=1 || !tactics(b))return false;
    const int home=usesDamLayout()?stageIndex():vulpine::profiles::map.home[0];
    const int cap=usesDamLayout()?active(W_FL_TFC_FLAG_GOAL):vulpine::profiles::map.destination(0);
    if(!indexOK(home) || !indexOK(cap) || !route(home,cap,0))return false;
    const auto& v=b->pEdict->v;
    const Vector eye=v.origin+v.view_ofs;
    const float t=b->f_think_time+.49f*float(b-bots);
    const int slot=int(t/1.19f);
    auto& a=approaches[b-bots];
    if(a.who!=b->pEdict || a.cap!=cap || a.graph!=vulpineGraphRevision || (a.origin-eye).Length()>120){
        a={};a.who=b->pEdict;a.cap=cap;a.graph=vulpineGraphRevision;a.origin=eye;
    }
    if(a.slot!=slot){
        if(a.valid)a.last=a.aim;
        a.slot=slot;a.valid=false;
        float best=-1e8f;
        const int run=WaypointDistanceFromTo(home,cap,0);
        const float distance[]={1060,645,1390,470};
        const float desired=distance[slot&3];
        const Vector prior=a.last-eye;
        Vector axis(0,0,0);
        int job=BufferedJobIndex(b,JOB_SNIPE);
        int where=job>=0?b->job[job].waypoint:b->current_wp;
        if(indexOK(where) && (waypoints[where].flags&W_FL_SNIPER)){
            int aim=WaypointFindNearestAiming(wp(where));
            if(indexOK(aim)){axis=wp(aim)-wp(where);axis.z=0;
                if(axis.Length2D()>1)axis=axis.Normalize();}
        }
        for(int i=0;i<num_waypoints;++i){
            if(!vulpine::profiles::usable(i,0) || i==cap || !normal(i))continue;
            Vector point=wp(i)+Vector(0,0,13);
            Vector delta=point-eye;
            float d=delta.Length();
            if(axis.Length2D()>.9f && DotProduct(axis,delta)<.968f*delta.Length2D())continue;
            if(d<220 || d>3350 || std::fabs(delta.z)>d*.67f)continue;
            int h=WaypointDistanceFromTo(home,i,0),g=WaypointDistanceFromTo(i,cap,0);
            if(h<0 || g<0 || h+g>run+1450)continue;
            float value=-std::fabs(d-desired)*.37f-.45f*(h+g-run)-std::min(g,4000)*.06f;
            if(prior.Length()>1 && DotProduct(delta.Normalize(),prior.Normalize())>.971f)value-=355;
            if(value<=best || !clear(eye,point))continue;
            best=value;a.valid=true;a.aim=point;
        }
    }
    if(!a.valid || !clear(eye,a.aim))return false;
    target=a.aim;return true;
}
inline void sniperSpace(bot_t* b){
    auto& v=b->pEdict->v;auto* e=b->enemy.ptr;
    if(b->current_team!=0 || !e || e->free || b->bot_has_flag || b->nadePrimed ||
       v.playerclass!=TFC_CLASS_SNIPER || v.waterlevel || !grounded(b) ||
       v.movetype==MOVETYPE_FLY || b->enemy.f_lastSeen+.32f<b->f_think_time ||
       BufferedJobIndex(b,JOB_AVOID_AREA_DAMAGE)>=0 || BufferedJobIndex(b,JOB_GET_UNSTUCK)>=0)return;
    Vector away=v.origin-e->v.origin;away.z=0;
    if(away.Length2D()<1 || away.Length2D()>635 || !clear(v.origin+v.view_ofs,e->v.origin))return;
    away=away.Normalize();
    if(footing(b,away,64)<63.f)return;
    v.button&=~(IN_FORWARD|IN_JUMP);
    steer(b,v.origin+away*64,((v.button&IN_ATTACK) || snipingGun(b))?29.f:118.f,false);
}
