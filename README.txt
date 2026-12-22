VULPINE 1.0.1
Team Fortress Classic | Windows and Linux (x86) | Metamod server plugin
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


HOW IT WORKS

Vulpine combines spatial analysis, predictive calculations,
situational awareness, and shared team intelligence to make decisions
in real time. Each bot independently evaluates its surroundings while
contributing information that can influence the decisions of its
teammates.

Map Awareness

Vulpine analyzes the map's geometry, terrain, hazards, and objective
logic to understand how a match is intended to progress. On maps
without existing waypoints, it can generate its own navigation
network, identify strategic positions, and preserve that information
for future matches.

Adaptive Navigation

Bots continuously evaluate their routes based on distance, exposure,
known threats, and previous attempts. Teams maintain a short-term
memory of unsuccessful flag runs, allowing subsequent carriers to
favor alternative approaches when a particular route becomes heavily
defended.

Shared Team Intelligence

Bots communicate enemy sentry sightings internally, allowing teammates
to anticipate threats before encountering them directly. They can
coordinate attacks from multiple angles, avoid wasting grenades on the
same target, and adjust their routes around established defenses.

Predictive Movement

Vulpine calculates jump trajectories using velocity, gravity,
available clearance, and anticipated landing positions. Bots can
perform rocket jumps, concussion jumps, handheld grenade jumps, air
strafing, and bunnyhopping while accounting for their health,
equipment, and surroundings.

Dynamic Combat

Bots evaluate firing angles, projectile trajectories, enemy movement,
and environmental cover. A Spy can calculate a grenade arc over an
obstruction, while a Demoman can observe where his pipebombs come to
rest and adjust subsequent shots to improve accuracy.

Tactical Adaptation

Engineers remember previous sentry placements, evaluate alternative
firing positions, and adjust their defenses as the battle develops.
Demomen seek concealment while maintaining awareness of their traps.
Flag carriers balance speed, survival, and the opportunity to make a
decisive push.

Coordinated Teamplay

Under favorable conditions, bots can coordinate advanced maneuvers
such as a Demoman preparing a three-pipe launch for a flag carrier,
calculating the approach, timing the detonation, and helping propel
the carrier toward the capture point.

All movement, aiming, weapon usage, and special maneuvers are executed
through normal player inputs and governed by the game's physics.


CHOOSE YOUR SERVER

The ZIP includes native plugins for Windows and Linux. Both use the
same bot logic, configuration, and waypoint formats. Choose the file
for the computer hosting the game. Players joining a server need
nothing extra.

   Windows    Install/addons/vulpine/vulpine.dll
   Linux      Install/addons/vulpine/vulpine.so

Both plugins run inside 32-bit GoldSrc with SSE2. On Linux, use the
32-bit x86 version of Metamod and a 32-bit glibc runtime, version 2.27
or newer. This also applies to x86-64 hosts. On Debian or Ubuntu amd64,
the libc6-i386 package supplies the runtime. The server may already
have it installed.


VERIFY THE DOWNLOAD

Extract the entire ZIP first. SHA256SUMS.txt lists both plugin hashes.
Run these commands from the folder that contains SHA256SUMS.txt.

On Linux, check both files. Each line should end in OK.

   sha256sum -c SHA256SUMS.txt

On Windows, run this in PowerShell and compare the DLL hash to the
vulpine.dll line in SHA256SUMS.txt. Letter case does not matter.

   (Get-FileHash .\Install\addons\vulpine\vulpine.dll -Algorithm SHA256).Hash

If a hash differs, download a fresh copy before installing.


FIRST-TIME SETUP

If FoXBot already works on your server, go to INSTALL OR UPDATE.
Otherwise, install Metamod for your server and the FoXBot data files
from the latest FoXBot release on GitHub.

   https://github.com/APGRoboCop/foxbot/releases

Keep the FoXBot data under tfc/addons/foxbot/tfc/. Check that this
folder contains foxbot.cfg, the bot names, and the chat files. Keep
any existing scripts, custom settings, and waypoints. For quiet bot
chat, set bot_chat 0 in foxbot.cfg.

In tfc/liblist.gam, the active game library for the host platform
must point to Metamod. Common paths are shown below. Match the actual
name of your installed Metamod file. If Metamod already works, keep
that configuration.

   Windows    gamedll "addons\metamod\dlls\metamod.dll"
   Linux      gamedll_linux "addons/metamod/dlls/metamod.so"

Metamod loads Vulpine through plugins.ini. You can skip the Source
folder during installation. For build instructions, see Source/BUILD.txt.


INSTALL OR UPDATE

1. Exit the local game or stop the server. Back up your current bot
   plugin and tfc/addons/metamod/plugins.ini. Keep the rest of your
   installation in place.

2. Create tfc/addons/vulpine/ if needed. Copy just the plugin for your
   server from the ZIP's Install/addons/vulpine/ folder.

   Windows
       tfc\addons\vulpine\vulpine.dll

   Linux
       tfc/addons/vulpine/vulpine.so

   On Linux, you can copy the file and create the folder in one step.
   Set HLDS to the directory containing tfc, then run these commands
   from the extracted ZIP folder.

       HLDS=/path/to/hlds
       install -D -m 755 Install/addons/vulpine/vulpine.so \
           "$HLDS/tfc/addons/vulpine/vulpine.so"

   Linux paths are case-sensitive. Keep the directory names lowercase.
   The server account needs read access to the plugin and data, plus
   write access to the waypoints folder to save navigation caches.

3. Open tfc/addons/metamod/plugins.ini. Replace the active FoXBot
   entry for your server with the matching line below. If this is a
   new installation, add the line. Leave unrelated plugins intact.

   Windows
       win32 addons/vulpine/vulpine.dll

   Linux
       linux addons/vulpine/vulpine.so

   Enable only one bot plugin. If Vulpine is already listed with the
   correct path, keep that single entry. For example, on Linux remove
   or comment out the old linux addons/foxbot/foxbot.so line.

4. Start the server from the directory containing tfc so Vulpine can
   find its data. Load a map and run meta list in the server console.
   Check for Vulpine, version 1.0.1, with status RUN. The original
   FoXBot plugin should be absent from the running list.

   If the status is badf, run meta info followed by the plugin number.
   Check the pathname against the installed file, including its case.
   On Linux, check that the 32-bit runtime is installed. Restart the
   server after changing the plugin or its entry.


MAP SUPPORT

Vulpine checks the active FoXBot waypoints folder on each map load.
The usual location is tfc/addons/foxbot/tfc/waypoints.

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
handmade waypoint file and reload the map to switch to it. You can
leave the cache in place. To force a fresh scan on a map without
waypoints, close the game, remove only that map's .vnav file, and
reload the map.

On maps with linked objectives, Vulpine follows the active flag, capture
events, and team spawns to identify the next point for both teams.
It uses these cues with handmade routes and automatic navigation.

Keep handmade routes and scripts when available. They can specify
special jumps, moving platforms, timed gates, alternate routes, and
custom objectives that geometry alone cannot explain. On unfamiliar
rulesets, bots may navigate and fight without completing the objective.


ROLLBACK

Stop the server. Restore the saved plugins.ini and the previous bot
plugin if needed. Restart and verify the active plugin with meta list.
The old plugin ignores Vulpine's separate navigation cache.


CREDITS AND LICENSE

Vulpine is an unofficial Team Fortress Classic project based on FoXBot.
See Source/CREDITS.txt for the original contributors and Source/COPYING
for the GNU General Public License.
