// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
namespace vulpine::ai {
// Match the issued B4 graph before applying either of the two Blue routes.
inline bool intakeGraph(){
 return num_waypoints==976 && gpGlobals && gpGlobals->pStringBase &&
    std::strcmp(STRING(gpGlobals->mapname),"floodgate_b4")==0 &&
    (waypoints[7].origin-Vector(-2368,-1296,-1940)).Length()<3 &&
    (waypoints[577].origin-Vector(2624,-2718,-1624)).Length()<3 &&
    (waypoints[682].origin-Vector(-2128,-688,84)).Length()<3;
}
inline bool intakeLanes(){
 return intakeGraph() && waypoints[115].flags==(W_FL_TEAM_SPECIFIC|1|W_FL_TFC_PL_DEFEND) &&
    waypoints[115].script_flags==waypoints[114].script_flags &&
    (waypoints[114].origin-Vector(-768,2384,-1656)).Length()<2 &&
    (waypoints[115].origin-Vector(-784,2608,-1656)).Length()<2 &&
    (waypoints[97].origin-Vector(-880,2640,-1656)).Length()<2 &&
    (waypoints[60].origin-Vector(-2576,416,-1944)).Length()<2 &&
    (waypoints[175].origin-Vector(-2144,816,-1944)).Length()<2;
}
// 115 is a Red post at a corner. Blue can round the corner but cannot
// take the defense job. Honor the same script mask as the approach.
inline bool intakeTurn(int i,int team){
 return i==115 && team==0 && intakeLanes() && WaypointAvailable(114,team);
}
} // namespace vulpine::ai
