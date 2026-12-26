// SPDX-License-Identifier: GPL-2.0-or-later
// Keep the builder's 64-unit projection distinct from the gun's final
// direction. The half turn is needed only when building toward the lane.
inline int redLane(const bot_t* b,int id){
 return b->current_team==1?VulpineInbound(id):0;
}
inline bool turnSentry(const bot_t* b,int id){
 // Stock Dustbowl's shared upper corner. Leave the pedestal where it
 // was projected, but keep Blue looking out toward Red's final approach.
 if(!b->current_team && id==392 && num_waypoints==713 &&
    (waypoints[id].origin-Vector(-217,-558,164)).Length()<3 &&
    (waypoints[393].origin-Vector(-230,-579,164)).Length()<3 &&
    !std::strcmp(STRING(gpGlobals->mapname),"dustbowl"))return false;
 const int lane=redLane(b,id);
 return lane?lane>0:(waypoints[id].flags&W_FL_TFC_SENTRY_180)!=0;
}
// Use the same vector for sightline scoring, clearance and construction.
inline Vector sentryLine(const bot_t* b,int id,Vector d){
 const int lane=redLane(b,id);
 if(lane){
    Vector axis=waypoints[std::abs(lane)-1].origin-waypoints[id].origin;
    axis.z=0;
    return axis.Normalize()*(lane>0?48.f:-48.f);
 }
 if(id==426 && b->current_team==1 && intakeGraph() &&
    (waypoints[id].origin-Vector(304,160,-1604)).Length()<3)return Vector(-d.y,d.x,0);
 return d;
}
inline bool workshopPoint(int i){return i==23||i==24||(i>=577&&i<=596);}
inline bool workshopRole(int cls){return cls==TFC_CLASS_ENGINEER||cls==TFC_CLASS_SNIPER;}
inline bool reserveWest(int team,int id){
 return team==1 && id==682 && intakeGraph();
}
inline int stagingPost(int tm,int rank){
 static const int p[][8]={{231,235,237,238,232,234,231,235},{239,297,239,297,250,298,250,298}};
 return p[tm][rank%8];
}
inline int groupOrder(bot_t* b){
 int r=0;
 for(auto* o=bots;o<b;++o){
  if(!o->is_used || !o->pEdict || o->current_team!=b->current_team || o->pEdict->free)continue;
  if(o->current_team==1 && (o->pEdict->v.playerclass==TFC_CLASS_DEMOMAN || workshopRole(o->pEdict->v.playerclass)))continue;
  ++r;
 }
 return r;
}
