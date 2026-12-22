// SPDX-License-Identifier: GPL-2.0-or-later
// Exercise the production steering and waypoint advancement in relay tests.
// Other fixtures inject their own movement results, so keep their symbols.
#define BotNavigateWaypoints NavigateRelay
#define BotFindCurrentWaypoint FindRelayWaypoint
#define BotNavigateWaypointless NavigateRelayWithoutGraph
#define BotChangeYaw ChangeRelayYaw
#define BotChangePitch ChangeRelayPitch
#define BotSetFacing FaceRelay
#define spawnAreaWP relaySpawns
#include "../plugin/bot_navigate.cpp"
bool bot_can_use_teleporter=false;
edict_t* BotContactThink(bot_t*){return nullptr;}
int BotInFieldOfView(const bot_t*,const Vector&){return 0;}
short BotTeammatesNearWaypoint(const bot_t*,int){return 0;}
bool BufferContainsJobType(const bot_t* b,int what){return BufferedJobIndex(b,what)>=0;}
Vector UTIL_VecToAngles(const Vector& d){
    constexpr float degrees=57.2957795f;
    return Vector(std::atan2(d.z,d.Length2D())*degrees,std::atan2(d.y,d.x)*degrees,0);
}
