// SPDX-License-Identifier: GPL-2.0-or-later
// A short team history of interrupted carries, separate from route variety.
// A pickup itself, a spawn, or a successful capture is not a failed run.
struct CarrySample {
    edict_t* owner=nullptr;
    unsigned graph=0;
    int team=-1,cap=-1,stage=-1;
    float spawn=0,time=-1;
    Vector at{0,0,0};
};
inline CarrySample samples[32]{},losses[2][5]{};
inline void traceCarry(bot_t* b){
    const int tm=b->current_team;
    auto& sample=samples[b-bots];const auto& v=b->pEdict->v;
    float now=b->f_think_time;
    if(sample.owner && (sample.owner!=b->pEdict || tm!=sample.team || sample.graph!=vulpineGraphRevision ||
       sample.spawn!=b->last_spawn_time || sample.stage!=VulpineRelayStage() || now<sample.time ||
       now-sample.time>1.2f))sample={};
    if(tm<0 || tm>1)return;
    if(v.health<=0 || v.deadflag!=DEAD_NO || !b->bot_has_flag){
        if(sample.owner && indexOK(sample.cap) && (sample.at-wp(sample.cap)).Length()>140 &&
           (v.health<=0 || v.deadflag==DEAD_DYING || v.deadflag==DEAD_DEAD ||
            (b->f_injured_time>0 && now-b->f_injured_time<.65f))){
            auto& history=losses[tm];
            for(int k=4;k>0;--k)history[k]=history[k-1];
            history[0]=sample;
        }
        sample={};return;
    }
    int cap=-1;
    if(usesDamLayout()){
        const int s=stageIndex();if(!tm && s>=0 && s<3)cap=s+3;
    }else if(vulpine::profiles::runner(b))cap=vulpine::profiles::map.destination(tm);
    if(indexOK(cap))sample={b->pEdict,vulpineGraphRevision,tm,cap,VulpineRelayStage(),b->last_spawn_time,now,v.origin};
    else sample={};
}
struct LaneRisk {
    Vector failures[21]{},threats[4]{};
    float weight[21]{},danger[4]{};
    int n=0,sights=0;
    explicit LaneRisk(const bot_t* b,int cap,bool gunsOnly=false){
        int tm=b->current_team;if(tm<0 || tm>1)return;
        const float t=b->f_think_time;
        if(!gunsOnly)for(auto& s:losses[tm]){
            float age=t-s.time;
            if(s.owner && s.cap==cap && s.graph==vulpineGraphRevision && s.stage==VulpineRelayStage() &&
               age>=0 && age<100.f){
                failures[n]=s.at;weight[n++]=1440.f*(1-age/100.f);
            }
        }
        // Eight recent ground losses, five interrupted carries and at
        // most eight confirmed guns. Unseen enemies add no sightlines.
        if(!gunsOnly){
            const ApproachHistory recent(b,cap);
            for(int i=0;i<recent.n;++i){
                failures[n]=recent.point[i];weight[n++]=recent.weight[i];
            }
        }
        auto add=[&](Vector p,float w){
            if(sights>=4 || (b->pEdict->v.origin-p).Length()>2380)return;
            for(int k=0;k<sights;++k)if((p-threats[k]).Length()<80)return;
            threats[sights]=p;danger[sights++]=w;
        };
        for(const auto& r:contacts[tm])if(r.lethal && r.current(b)){
            failures[n]=r.loss;weight[n++]=4200.f;
            add(r.point,2650.f);
        }
        for(const auto& report:contacts[tm])if(!report.lethal && report.current(b))
            add(report.point,report.entrenched()?2180.f:840.f+65.f*report.contacts);
        if(gunsOnly)return;
        if(b->enemy.ptr && t>=b->enemy.f_lastSeen && t-b->enemy.f_lastSeen<1.6f)
            add(b->enemy.lastLocation+Vector(0,0,18),310);
    }
    float cost(const CarryPath& path)const{
        if(!n && !sights)return 0;
        float total=0,dist=0,step=85;
        float nearby[21]{};
        for(int i=1;i<path.n;i++){
            Vector a=wp(path.id[i-1]),d=wp(path.id[i])-a;
            const float len=d.Length();
            for(int j=0;j<n;++j){
                const Vector rel=failures[j]-a;
                float f=std::clamp(DotProduct(rel,d)/std::max(1.f,len*len),0.f,1.f);
                float range=(rel-d*f).Length();
                if(range<245 && dist+len*f>=55)
                    nearby[j]=std::max(nearby[j],weight[j]*(1-range/245.f));
            }
            for(;sights && dist+len>=step && step<1800;step+=185){
                Vector p=a+d*((step-dist)/std::max(1.f,len));
                for(int j=0;j<sights;++j)
                    if((threats[j]-p).Length()<1280 && clear(threats[j],p+Vector(0,0,12)))
                        total+=danger[j];
            }
            dist+=len;
            if(!n && step>=1800)break;
        }
        for(int j=0;j<n;++j)total+=nearby[j];
        return total;
    }
};
