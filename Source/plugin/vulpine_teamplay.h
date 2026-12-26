// SPDX-License-Identifier: GPL-2.0-or-later
// Countdown staging and short-lived observations of runners, buildings and warnings.
inline bool turbineClosed(){
 if(blueStand()!=1||!intakeGraph()||assembly.home!=1||assembly.graph!=vulpineGraphRevision)return false;
 int flags=0;
 for(int i=0;i<assembly.count;i++){
  const auto &d=assembly.doors[i];const auto mid=(d.low+d.high)*.5f;
  if(!d.blocked()||std::fabs(mid.x)>12)continue;
  if(std::fabs(mid.y-2560)<16)flags|=1;
  if(std::fabs(mid.y-3056)<16)flags|=2;
 }
 return flags==3;
}
inline bool assemblyLine(bot_t* b){
 auto& v=b->pEdict->v;
 if((!b->current_team && v.playerclass==TFC_CLASS_SNIPER && rifleAmmo(b)) ||
    (b->current_team!=0 && b->current_team!=1) || !turbineClosed() || !indexOK(b->current_wp) || b->nadePrimed || v.waterlevel || !grounded(b) ||
    (b->current_team && (v.playerclass==TFC_CLASS_DEMOMAN || workshopRole(v.playerclass))))return false;
 const int order=b->current_team?groupOrder(b):blueQueueOrder(b);
 int id=stagingPost(b->current_team,order);
 if(!WaypointAvailable(id,b->current_team))return false;
 Vector p=wp(id);
 if(!b->current_team){
   // Preserve the two ramp assignments while keeping their center lines clear.
   float offset=(order/2%2?-1.f:1.f)*(order/8%2?164.f:94.f);
   Vector side=p+Vector(0,offset,0);
   if(walkway(b,p,side))p=side;
   else if(walkway(b,p,p+Vector(0,offset*.7f,0)))p.y+=offset*.7f;
 }
 else {
   Vector dest=p+Vector(order%8<4?80.f:0.f,order/2%2?-66.f:66.f,0);
   if(walkway(b,p,dest))p=dest;
   for(int i=0;i<assembly.count;i++){
      auto& door=assembly.doors[i];
      Vector mid=(door.low+door.high)*.5f;
      if(std::fabs(mid.x)<12 && std::fabs(mid.y-(order%2?3056:2560))<16)
         checkIn(b,id,p,door);
   }
 }
 if(b->current_team && postRefill(b,p,384))return true;
 Vector d=p-standing(v);
 b->f_pause_time=0;b->branch_waypoint=-1;b->f_bunnyHopTime=b->f_think_time+.6f;
 v.button&=~IN_JUMP;
 if((d.Length2D()>(b->current_team?144:100) && (b->current_team || (wp(id)-standing(v)).Length2D()>80)) || std::fabs(d.z)>62){
   if(!route(b->current_wp,id,b->current_team))return false;
   return go(b,id);
 }
 b->f_current_wp_deadline=b->f_think_time+BOT_WP_DEADLINE;
 b->f_move_speed=b->f_side_speed=0;
 if(d.Length2D()>19 && firingWalk(b,standing(v),p))
   steer(b,p,std::min(160.f,d.Length2D()*2.85f),false);
 if(!b->enemy.ptr)BotSetFacing(b,Vector(0,order%2?3056:2560,-1870));
 return true;
}
inline bool clearWorkshop(bot_t* b){
 if(b->bot_has_flag||b->nadePrimed||!intakeGraph()||bluePad()!=5||workshopRole(b->pEdict->v.playerclass))return false;
 int id=b->current_wp;
 auto at=standing(b->pEdict->v);
 if(at.x>2460 && at.x<3072 && at.y>-3470 && at.y< -2630 && std::fabs(at.z+1624)<50){
   Vector out=wp(570);
   if(!firingWalk(b,at,out))out=wp(571);
   if(!firingWalk(b,at,out))out=wp(578);
   if(firingWalk(b,at,out) && (out-at).Length2D()>18){
      b->f_pause_time=0;b->branch_waypoint=-1;steer(b,out,b->f_max_speed);return true;
   }
 }
 bool goal=workshopPoint(b->goto_wp)||workshopPoint(b->branch_waypoint);
 if(!goal && !workshopPoint(id))return false;
 if(goal){b->goto_wp=-1;b->branch_waypoint=-1;b->f_pause_time=0;}
 if(!indexOK(id) || b->current_team<0 || b->current_team>1)return false;
 int exit=workshopPoint(id)?570:484;
 if(!route(id,exit,b->current_team))return false;
 return go(b,exit);
}
struct TraceRunner{
 edict_t *guard=nullptr,*who=nullptr;
 unsigned level=0;int serial=0;
 float life=0,seen=-100;
 Vector at{},motion{};
};
inline TraceRunner lastRunner[32]{};
inline bool chaseValid(bot_t* b,const TraceRunner& c,float now){
 return c.guard==b->pEdict && c.level==gateTime::level && c.life==b->last_spawn_time &&
   b->current_team==1 && !b->bot_has_flag && c.who && !c.who->free && c.who->serialnumber==c.serial &&
   c.who->v.team==1 && c.who->v.health>0 && !c.who->v.deadflag &&
   now>c.seen+.065f && now<c.seen+2.6f && (c.at-b->pEdict->v.origin).Length()<1000;
}
inline bool chaseCorner(bot_t* b){
 auto& c=lastRunner[b-bots];const auto& e=b->enemy;float now=b->f_think_time;
 if(b->current_team!=1 || b->bot_has_flag)return false;
 if(e.ptr && !e.ptr->free && e.f_lastSeen>now-.06f && e.f_lastSeen<=now+.001f){
  if(e.seenWithFlag && e.ptr->v.team==1 && e.ptr->v.health>0){
   if(e.f_lastSeen!=c.seen || c.who!=e.ptr || c.life!=b->last_spawn_time || c.level!=gateTime::level){
     auto vel=e.ptr->v.velocity;vel.z=0;
     if(vel.Length2D()>350)vel=vel.Normalize()*350;
     c={b->pEdict,e.ptr,gateTime::level,e.ptr->serialnumber,b->last_spawn_time,e.f_lastSeen,e.lastLocation,vel};
   }
  }else c=TraceRunner{};
  return false;
 }
 if(!chaseValid(b,c,now) || b->nadePrimed || !indexOK(b->current_wp) || gateDuty(b) ||
    (engineer(b)&&liveGun(b)) || (blueObjective(b) && duty.item && !duty.item->free && duty.item->v.owner!=c.who))return false;
 const auto here=standing(b->pEdict->v);
 // Only extrapolate the observed turn. Never read an unseen runner's position.
 Vector target=c.at+c.motion*std::clamp(now-c.seen,.15f,.55f);
 int via=-1;float best=315;
 for(int i=0;i<num_waypoints;i++){
  if((!normal(i) && (waypoints[i].flags&~(W_FL_TEAM_SPECIFIC|W_FL_TEAM|W_FL_PATHCHECK))) || !WaypointAvailable(i,1) ||
     (intakeGraph() && workshopPoint(i) && !workshopRole(b->pEdict->v.playerclass)))continue;
  float d=(wp(i)-target).Length();
  if(d>=best||VulpineHazard(wp(i)-Vector(0,0,36))||!route(b->current_wp,i,1))continue;
  if(WaypointDistanceFromTo(b->current_wp,i,1)>1320)continue;
  best=d;via=i;
 }
 if(via<0)return false;
 if((wp(via)-here).Length()<45){c=TraceRunner{};return false;}
 b->f_pause_time=0;b->branch_waypoint=-1;
 return go(b,via);
}
// Bind a field dispenser to the actual opening gun. Both buildings
// can outlive their builder. Never infer ownership from proximity.
struct DepotTrail {
    const edict_t *eng=nullptr,*unit=nullptr,*gun=nullptr;
    int client=0,serial=0,gunSerial=0;
    unsigned level=0;
    float last=0,next=0;
    bool retiring=false;
};
inline DepotTrail trail[32]{};
inline void retireGateDepot(bot_t* b){
    auto& t=trail[b-bots];
    const float now=b->f_think_time;
    if(!b->pEdict || b->current_team!=1 || b->pEdict->v.playerclass!=TFC_CLASS_ENGINEER){
        t={};return;
    }
    if(t.eng!=b->pEdict || t.client!=b->pEdict->serialnumber || t.level!=gateTime::level || t.last>now)t={};
    t.last=now;
    auto* e=b->dispenser_edict;
    if(!b->has_dispenser && !e){
        // Only the server's removal notice frees the build slot. After
        // that, keep the normal repair, metal and safe placement rules.
        if(!t.retiring || now<t.next || !liveGun(b) || gateDuty(b) || upgrading(b) || damaged(b))return;
        t.next=now+.35f;
        if(BufferedJobIndex(b,JOB_BUILD_DISPENSER)>=0 || queuePad(b) || queueDevice(b,false))t={};
        return;
    }
    if(t.unit && (t.unit!=e || !e || t.serial!=e->serialnumber))t={};
    if(!b->has_dispenser || !e || e->free || e->v.health<=0 || (e->v.flags&FL_KILLME) ||
       !e->v.classname || std::strcmp(STRING(e->v.classname),"building_dispenser") ||
       (e->v.team && e->v.team!=2) || watchingPad(b))return;
    const auto* owner=e->v.owner;
    if(owner && owner!=b->pEdict && (owner->free || (owner->v.flags&(FL_CLIENT|FL_FAKECLIENT)) ||
       owner->v.owner!=b->pEdict))return;
    if(!t.unit){
        const auto* h=completedSites(b);
        if(!h || !h->gate || !h->gun || !indexOK(h->latest))return;
        // A build command can finish in the same tick the gun dies.
        // nextDepot ranges to 530 units plus the final build offset.
        const auto at=gateDuty(b)?h->gun->v.origin:wp(h->latest);
        if((e->v.origin-at).Length()>730)return;
        t={b->pEdict,e,h->gun,b->pEdict->serialnumber,e->serialnumber,h->gunSerial,gateTime::level,now};
    }
    const bool same=b->has_sentry && b->sentry_edict==t.gun && !t.gun->free &&
        t.gun->serialnumber==t.gunSerial && t.gun->v.health>0 && !(t.gun->v.flags&FL_KILLME);
    if(same && !t.retiring)return;
    t.retiring=true;
    if(botdontshoot || now<t.next || b->pEdict->v.health<=0 || b->pEdict->v.deadflag!=DEAD_NO)return;
    t.next=now+.25f;
    for(int i=1;i<=gpGlobals->maxClients;++i){
        auto* o=INDEXENT(i);
        if(o && !o->free && o->v.team==2 && o->v.health>0 && o->v.deadflag==DEAD_NO &&
           (o->v.origin-e->v.origin).Length()<370)return;
    }
    t.next=now+1.f;
    FakeClientCommand(b->pEdict,"detdispenser",nullptr,nullptr);
}
struct Alarm {
 edict_t *charge=nullptr,*listener=nullptr;int serial=0,post=-1;
 unsigned level=0;float time=-100,life=0;
 Vector src{};
};
// Two mouths can open together. The first explosion must not
// cancel the warning from a second, slightly later charge.
inline Alarm heard[32][4]{};
inline bool activeWarning(const Alarm& a,const bot_t* b,float now){
 return a.charge && a.level==gateTime::level && a.listener==b->pEdict &&
    a.life==b->last_spawn_time && now>=a.time && now-a.time<=5.22f &&
    !a.charge->free && a.charge->serialnumber==a.serial && !(a.charge->v.flags&FL_KILLME);
}
inline void rememberWarning(bot_t* b,edict_t* e,Vector src,float now){
 auto& list=heard[b-bots];Alarm* slot=nullptr;
 for(auto& old:list){
    if(activeWarning(old,b,now)){
       if(old.charge==e)return;
       if(!slot || (activeWarning(*slot,b,now) &&
          (old.src-b->pEdict->v.origin).Length()>(slot->src-b->pEdict->v.origin).Length()))slot=&old;
    }else slot=&old;
 }
 if(!slot || (activeWarning(*slot,b,now) &&
     (slot->src-b->pEdict->v.origin).Length()<(src-b->pEdict->v.origin).Length()))return;
 *slot={e,b->pEdict,e->serialnumber,-1,gateTime::level,now,b->last_spawn_time,src};
 for(auto& a:list)a.post=-1;
}
inline bool hears(int team,int owner,float vol,float distance){
 return team>=0 && team<MAX_TEAMS && owner>0 && owner<=MAX_TEAMS && team!=owner-1 &&
  !(team_allies[team]&(1<<(owner-1))) && distance<1050.f*std::clamp(vol,0.f,1.f);
}
// Let a teammate who heard the fuse warn a nearby runner. Keep the
// original set of listeners separate so that the message never cascades.
inline bool warnNearby(const bot_t& listener,const bot_t& runner){
 if(listener.current_team!=runner.current_team)return false;
 auto from=listener.pEdict->v.origin+listener.pEdict->v.view_ofs;
 auto to=runner.pEdict->v.origin+runner.pEdict->v.view_ofs;
 if((from-to).Length()>768)return false;
 TraceResult tr{};
 g_engfuncs.pfnTraceLine(from,to,1,listener.pEdict,&tr);
 return !tr.fStartSolid && !tr.fAllSolid && tr.flFraction>=1;
}
// Use the closed footprint even while a gate lifts. A human can set
// the charge too, so the owner's current bot job isn't required.
inline bool redGatePack(const edict_t* e){
 if(!e->v.owner || e->v.owner->v.team!=2)return false;
 for(const auto& q:packs)
    if(q.level==gateTime::level && q.gate && q.live==e && q.liveSerial==e->serialnumber)return true;
 if(assembly.level!=gateTime::level || assembly.home!=gateOrigin())return false;
 for(int j=0;j<assembly.count;j++){
    const auto& d=assembly.doors[j];
    const auto& p=e->v.origin;
    if(p.z<d.low.z-56 || p.z>d.high.z+32)continue;
    Vector gap(p.x-std::clamp(p.x,d.low.x,d.high.x),
               p.y-std::clamp(p.y,d.low.y,d.high.y),0);
    if(gap.Length2D()<=128.f)return true;
 }
 return false;
}
inline void detSound(edict_t* e,const char* s,float volume){
 if(!s||!e||!e->v.classname||!e->v.owner ||
   std::strcmp(s,"weapons/mine_charge.wav")||
   std::strcmp(STRING(e->v.classname),"detpack"))return;
 const auto src=e->v.origin+Vector(0,0,9);
 bot_t* listening[32]{};int count=0;
 for(auto& b:bots){
  if(!b.is_used||!b.pEdict||b.pEdict->free||b.pEdict->v.health<=0||b.pEdict->v.deadflag)continue;
  if(hears(b.current_team,e->v.owner->v.team,volume,(src-b.pEdict->v.origin).Length()))
     listening[count++]=&b;
 }
 if(!count)return;
 const bool atGate=redGatePack(e);
 for(auto& b:bots){
  // A Sniper can still be the only listener who alerts his teammates.
  if(atGate && b.current_team==0 && b.pEdict && b.pEdict->v.playerclass==TFC_CLASS_SNIPER)continue;
  if(!b.is_used||!b.pEdict||b.pEdict->free||b.pEdict->v.health<=0||b.pEdict->v.deadflag)continue;
  for(int j=0;j<count;++j){
    if(listening[j]!=&b && !warnNearby(*listening[j],b))continue;
    rememberWarning(&b,e,src,gpGlobals->time);break;
  }
 }
}
// Near the end of the five-second warning, keep the buffer already
// earned. A route to better cover can start with a turn toward the pack.
inline bool stayOutsideBlast(float distance,float elapsed){
 return distance>=752.f && elapsed>=2.8f;
}
inline bool evadeSound(bot_t* b){
 auto& v=b->pEdict->v;
 auto& list=heard[b-bots];float now=b->f_think_time;
 Alarm* first=nullptr;float nearest=1e6f;bool warned=false;
 auto at=standing(v);
 for(auto& w:list){
    if(!activeWarning(w,b,now))continue;
    float d=(at-w.src).Length();
    if(d>1100)continue;
    warned=true;
    if(d<nearest && d<990 && !hardShelter(w.src,at,w.charge)){first=&w;nearest=d;}
 }
 if(!warned || b->nadePrimed || state[b-bots].held || !grounded(b) ||
    v.waterlevel || v.movetype==MOVETYPE_FLY)return false;
 b->f_pause_time=0;b->branch_waypoint=-1;v.button&=~IN_JUMP;
 b->f_bunnyHopTime=now+.25f;
 // Do not sprint straight back into the blast as soon as the gate moves.
 if(!first){
   duckInCover(b);b->f_move_speed=b->f_side_speed=0;return true;
 }
 auto& a=*first;auto diff=at-a.src;
 // The safest point between overlapping blasts can be a dead end.
 // Never hand a bot back to the flag rush while the warning is live.
 auto hold=[&](){duckInCover(b);b->f_move_speed=b->f_side_speed=0;return true;};
 auto separation=[&](Vector point){
   float d=(point-a.src).Length();
   for(auto& w:list)if(&w!=first && activeWarning(w,b,now))
     d=std::min(d,(point-w.src).Length());
   return d;
 };
 if(stayOutsideBlast(separation(at),now-a.time))return hold();
 if(a.post==-1 && assembling(b)){
  // Stay behind the present gate until release. Reject refuge paths through it.
  float high=0;
  for(int j=0;j<num_waypoints;j++){
    if(!vulpine::profiles::usable(j,b->current_team)||VulpineHazard(wp(j)-Vector(0,0,36)))continue;
    float away=separation(wp(j));if(away<nearest+48)continue;
    bool inside=true;
    for(int k=0;k<assembly.count;k++)if(assembly.doors[k].blocked()){
      auto& d=assembly.doors[k];if(DotProduct(wp(j)-(d.low+d.high)*.5f,d.axis)>-80)inside=false;
    }
    if(!inside||!indexOK(b->current_wp))continue;
    int path=WaypointDistanceFromTo(b->current_wp,j,b->current_team);
    if(path<0||path>1100|| !route(b->current_wp,j,b->current_team))continue;
    float score=away-.42f*path+(hardShelter(a.src,wp(j),a.charge)?320.f:0.f);
    if(score>high){a.post=j;high=score;}
  }
  if(a.post==-1)a.post=-2;
 }
 if(a.post==-1){
  int i=b->current_wp;a.post=refuge(i,a.src,b->current_team,&at,a.charge,-1,true);
  if(!indexOK(a.post))a.post=refuge(i,a.src,b->current_team,&at,a.charge);
  if(!indexOK(a.post))a.post=-2;
 }
 if(indexOK(a.post) && (wp(a.post)-at).Length()<36 && nearest>=packSetback && separation(at)>=packSetback){
   b->f_move_speed=b->f_side_speed=0;v.button&=~IN_JUMP;return true;
 }
 if(indexOK(a.post) && indexOK(b->current_wp) && (wp(a.post)-at).Length()>35 &&
    separation(wp(a.post))>nearest-10 && go(b,a.post))return true;
 diff.z=0;if(diff.Length2D()<1)diff=Vector(1,0,0);
 auto dir=diff.Normalize();auto side=Vector(-dir.y,dir.x,0);
 for(float k:{0.f,1.f,-1.f,2.f,-2.f}){
  auto p=at+(dir+side*k).Normalize()*93.f;
  if(separation(p)<=separation(at)+10 || !walkway(b,at,p))continue;
  steer(b,p,b->f_max_speed,false);return true;
 }
 return hold();
}
