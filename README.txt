VULPINE 1.0.1
Team Fortress Classic | Windows x86 | Metamod server plugin
December 21, 2026

Project direction, gameplay design, and playtesting by Nick Burns (c99)
Based on FoXBot by Tom Simpson and the FoXBot contributors


WHAT IT DOES

Vulpine brings a new approach to bot intelligence in Team Fortress
Classic. Built on the foundations of FoXBot, it combines map awareness,
class strategy, and real-time decision-making to create more inventive,
responsive opponents and teammates.

Vulpine also supports maps with no existing waypoint files. It can
generate routes directly from the map, look for objectives, and save
the results for future matches. Existing FoXBot waypoints take priority.

An Engineer might start the round with a sentry covering the gate,
keep it repaired and upgraded, and fall back to a new position if it
goes down. Any class can spot the gun through a narrow opening. A
Sniper might wait for a fully charged shot while a Spy looks for a
way to land a grenade from cover.

On Attack and Defend maps, a dropped flag can change the fight in
seconds. A Demoman guarding the capture point may shift his pipe trap
to the flag, take cover, and wait for an attacker to move in. The next
carrier weighs the terrain, remaining health, and available equipment
when deciding whether to take a safer route or jump straight to the cap.


SETUP FOR AN EXISTING FOXBOT INSTALLATION

1. Exit TFC and stop the server. Back up your current bot DLL and
   tfc\addons\metamod\plugins.ini. Leave the other files in place.

2. Copy the vulpine folder from Install\addons into tfc\addons.
   Check that the file is here.

       tfc\addons\vulpine\vulpine.dll

3. Open tfc\addons\metamod\plugins.ini. Replace the active Windows
   FoXBot plugin line with the following line. Keep other plugins intact.

       win32 addons\vulpine\vulpine.dll

   Only one bot plugin should be enabled. If Vulpine is already listed,
   replace its DLL and keep the one existing entry.

4. Start TFC, load a map, and enter meta list in the server console.
   Look for Vulpine, version 1.0.1, with status RUN. Check that the old
   bot plugin is absent from the running list.

Metamod loads the DLL on the host. Keep your maps, liblist.gam, scripts,
waypoints, and FoXBot data folders as they are. Clients need no plugin.
The Source folder is for developers.


FIRST-TIME SETUP

Vulpine requires a 32-bit Windows TFC server or local game, Metamod,
and FoXBot data files. For the latest version of FoXBot, visit the
project's GitHub releases page.

   https://github.com/APGRoboCop/foxbot/releases

If you're starting fresh, install Metamod and the FoXBot data files
first. Then follow the setup steps above and enable only Vulpine.

The usual configuration file is tfc\addons\foxbot\tfc\foxbot.cfg.
Vulpine reads the configuration and supported waypoint files directly.
If you already use FoXBot, keep your working files. Custom settings
and scripts can vary. For quiet bot chat, set bot_chat 0 in that file.


MAP SUPPORT

Vulpine checks the active FoXBot waypoints folder on each map load.
The usual location is tfc\addons\foxbot\tfc\waypoints.

   <map>.fwp    FoXBot waypoint formats 4 and 5
   <map>.wpt    HPB_bot waypoint format 5
   <map>.vnav   Automatic navigation cache

If either waypoint file exists, it takes priority over automatic
navigation. An unreadable or invalid file still prevents generation.
Repair or restore that file if the bots have no routes.

With both files absent, Vulpine uses the map's collision data to look
for walkable floors, stairs, ramps, ladders, and short jumps.
It looks for team spawns, pickups, flags, and capture points. The first
load may take longer. When possible, it saves a separate .vnav cache.
It can still run from memory if the cache folder is read-only.

Vulpine checks the map contents and cache version before reuse. Add a
handmade waypoint file and reload the map to switch to it. You can leave the
cache alone. To force a fresh scan on a map without waypoints, close
the game, remove only that map's .vnav file, and reload the map.

On maps with linked objectives, Vulpine follows the active flag, capture
events, and team spawns to identify the next point for both teams.
It uses these cues with handmade routes and automatic navigation.

Keep handmade routes and scripts when available. They can specify
special jumps, moving platforms, timed gates, alternate routes, and
custom objectives that geometry alone cannot explain. On unfamiliar
rulesets, bots may navigate and fight without completing the objective.
A connected route still needs testing with players and moving obstacles.


ROLLBACK

Stop the server. Restore the saved plugins.ini and the previous bot DLL
if necessary, then restart. Verify the previous plugin with meta list.
The old plugin ignores Vulpine's separate navigation cache.


CREDITS AND LICENSE

Vulpine is an unofficial project for TFC. Original FoXBot credits are
in Source\plugin\Readme.txt. See Source\COPYING for the GPL and
Source\BUILD.txt for source details, prerequisites, and offline checks.
