// SPDX-License-Identifier: GPL-2.0-or-later
// Included by vulpine_launch.h. History only influences ranking. A saved
// record may never supply coordinates, bypass a trace, or issue an input.
namespace launchMemory {
struct Record {
    unsigned key=0;
    int good=0,miss=0,early=0,late=0,blocked=0;
    float retry=-1;
};
struct Book {
    unsigned graph=0,level=0,signature=0;
    // Keep the requested mode separate from a failed save. Otherwise sync()
    // would clear learned rows and retry the same failed write each launch.
    bool initialized=false,persistent=false,writeFailed=false;
    char path[768]{};
    Record rows[96]{};
};
inline Book table{};
inline unsigned fold(unsigned h,const void* p,size_t n){
    auto a=static_cast<const unsigned char*>(p);
    for(size_t i=0;i<n;++i)h=(h^a[i])*16777619u;
    return h;
}
inline unsigned graphKey(){
    unsigned h=2166136261u;
    for(int i=0;i<num_waypoints;++i){
        const auto& w=waypoints[i];
        h=fold(h,&w.origin,sizeof(w.origin));
        h=fold(h,&w.flags,sizeof(w.flags));
        h=fold(h,&w.script_flags,sizeof(w.script_flags));
        for(auto p=paths[i];p;p=p->next)h=fold(h,p->index,sizeof(p->index));
        h=fold(h,&i,sizeof(i));
    }
    return h;
}
inline unsigned key(int cap,int node,int count){
    int fields[]={cap,node,count};
    return fold(2166136261u,fields,sizeof(fields))|1u;
}
inline Record* find(unsigned id,bool create=false){
    Record* freeRow=nullptr;
    for(auto& r:table.rows){
        if(r.key==id)return &r;
        if(!r.key && !freeRow)freeRow=&r;
    }
    if(!create)return nullptr;
    if(!freeRow)freeRow=&table.rows[(id>>1)%96];
    *freeRow=Record{};freeRow->key=id;return freeRow;
}
inline void load(){
    FILE* f=fopen(table.path,"r");
    if(!f)return;
    unsigned tag;
    if(fscanf(f,"VL6 %x",&tag)==1 && tag==table.signature){
        for(int i=0;i<96;++i){
            Record r;
            if(fscanf(f,"%x %d %d %d %d %d",&r.key,&r.good,&r.miss,&r.early,&r.late,&r.blocked)!=6)break;
            if(!r.key || r.good<1 || r.good>64 || r.miss<0 || r.miss>64 ||
               r.early<0 || r.late<0 || r.blocked<0 || r.early>r.miss || r.late>r.miss ||
               r.blocked>r.miss || r.early+r.late+r.blocked>r.miss)continue;
            *find(r.key,true)=r;
        }
    }
    fclose(f);
}
inline bool writeHistory(){
    // Each validated row has one eight-digit key and five bounded counters.
    char data[4096];
    int used=snprintf(data,sizeof data,"VL6 %08x\n",table.signature);
    if(used<=0 || size_t(used)>=sizeof data)return false;
    for(const auto& r:table.rows)if(r.key && r.good>0){
        const size_t left=sizeof data-used;
        const int n=snprintf(data+used,left,"%08x %d %d %d %d %d\n",
                             r.key,r.good,r.miss,r.early,r.late,r.blocked);
        if(n<=0 || size_t(n)>=left)return false;
        used+=n;
    }
    return vulpine::writeLaunchCache(table.path,data,used);
}
inline void save(){
    if(!table.persistent || table.writeFailed || !table.path[0] || !g_engfuncs.pfnCVarGetFloat ||
       CVAR_GET_FLOAT("vulpine_launch_memory")<1)return;
    if(writeHistory())return;
    table.writeFailed=true;
    if(g_engfuncs.pfnServerPrint)
        g_engfuncs.pfnServerPrint("[Vulpine] Could not save launch history. New results will stay in memory for this map.\n");
}
inline void sync(){
    bool enabled=g_engfuncs.pfnCVarGetFloat && CVAR_GET_FLOAT("vulpine_launch_memory")>=1;
    if(table.initialized && table.graph==vulpineGraphRevision && table.level==gateTime::level &&
       table.persistent==enabled)return;
    table=Book{};table.graph=vulpineGraphRevision;table.level=gateTime::level;
    table.initialized=true;table.persistent=enabled;
    if(!enabled || !gpGlobals || !gpGlobals->pStringBase || !g_engfuncs.pfnGetGameDir)return;
    const char* name=STRING(gpGlobals->mapname);
    if(!name || !*name || strlen(name)>63 || strspn(name,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=strlen(name))return;
    char directory[512]={},bsp[768]={};g_engfuncs.pfnGetGameDir(directory);
    if(!*directory)return;
    snprintf(bsp,sizeof bsp,"%s/maps/%s.bsp",directory,name);
    FILE* f=fopen(bsp,"rb");
    if(!f)return;
    unsigned h=graphKey();char buffer[16384];size_t n;
    while((n=fread(buffer,1,sizeof buffer,f)))h=fold(h,buffer,n);
    bool ok=feof(f) && !ferror(f) && ftell(f)>124;fclose(f);if(!ok)return;
    table.signature=h;
    snprintf(table.path,sizeof table.path,"%s/addons/vulpine/%s.launch",directory,name);
    load();
}
struct Trip {
    unsigned id=0,graph=0,level=0;
    Vector from{},to{};
};
inline Trip trips[32]{};
inline void start(bot_t* b,const Launch& x){
    trips[b-bots]={key(x.cap,x.node,x.count),vulpineGraphRevision,gateTime::level,x.center,x.goal};
}
inline void outcome(bot_t* b,const char* event,float high){
    auto trip=trips[b-bots];trips[b-bots]={};
    if(!trip.id || trip.graph!=vulpineGraphRevision || trip.level!=gateTime::level ||
       table.graph!=trip.graph || table.level!=trip.level)return;
    const auto& v=b->pEdict->v;
    Vector delta=trip.to-v.origin,axis=trip.to-trip.from;axis.z=0;
    const bool down=!strcmp(event,"touchdown") && !v.waterlevel && v.health>0;
    const bool good=down && high>360 && fabsf(delta.x)<=64 && fabsf(delta.y)<=64 && fabsf(delta.z)<=38;
    auto& r=*find(trip.id,true);
    if(r.good>=64 || r.miss>=64){
        r.good/=2;r.miss/=2;r.early/=2;r.late/=2;r.blocked/=2;
    }
    if(good){++r.good;r.retry=-1;}
    else {
        ++r.miss;
        float left=DotProduct(axis.Normalize(),delta);
        if(!down || high<360 || std::fabs(delta.z)>95 || std::fabs(left)<65)++r.blocked;
        else if(left>0)++r.early;
        else ++r.late;
        r.retry=gpGlobals->time+std::min(120.f,15.f+15.f*r.miss);
    }
    if(r.good)save();
}
inline float penalty(const Record* r,float t){
    if(!r)return 0;
    if(r->retry>t)return 100000;
    return (460.f*r->miss+390.f*r->blocked-320.f*r->good)/(2+r->good+r->miss);
}
}
