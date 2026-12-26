VULPINE 1.0.2
Team Fortress Classic | Windows and Linux (x86) | Metamod server plugin
December 26, 2026

Project direction, gameplay design, and playtesting by Nick Burns (c99)
Based on FoXBot by Tom Simpson and the FoXBot contributors


Vulpine enhances FoXBot for Team Fortress Classic. It builds on
FoXBot’s bot system, adding smarter movement, class tactics, and
team coordination while keeping your existing bot names, skill
settings, and other FoXBot configuration intact.

AUTOMATIC WAYPOINT GENERATION

Vulpine can play maps that have no waypoint files. It reads the map
geometry, finds walkable routes and objectives, and can save the
routes for future matches. Existing FoXBot waypoints always take
priority.

DOES VULPINE REPLACE FOXBOT?

Only the plugin that Metamod loads. Vulpine includes the FoXBot code
it builds on and reads your existing foxbot.cfg, bot names, chat
files, and waypoints. Keep your FoXBot data folder and switch the
FoXBot entry in plugins.ini to Vulpine. Run only Vulpine. There’s no
need to set up your bots again.

WHAT'S NEW IN 1.0.2

- Bots learn from experience. Teams remember failed attacks, share
  enemy sentry locations, and adapt their strategies as the match
  progresses. Bots can remember which pipe launches worked even
  after a server restart.

- Advanced movement and trick jumps. Bots use bunnyhopping, air
  strafing, rocket jumps, concussion jumps, handheld grenade jumps,
  and combined rocket-grenade jumps. They check terrain, timing, and
  landing space before committing.

- Human and bot coordination. Demomen can prepare two- or three-pipe
  launches for teammates and evaluate launch sites on unfamiliar
  maps. With friendly fire off, a nearby human flag carrier gets
  priority.

- Smarter, class-specific combat. Soldiers anticipate movement and
  aim for splash damage. Spies disguise as classes on the opposing
  team and calculate grenade trajectories. Snipers coordinate
  charged shots against separate sentry targets.

- Adaptive team strategies. Attackers exploit alternate routes,
  coordinate timed pushes, and respond to established defenses.
  Defenders divide responsibilities, protect objectives, and fall
  back as positions are lost.

- Improved environmental awareness. Bots anticipate hazards, evade
  grenades and detpacks, navigate around players and buildings, and
  account for moving obstacles when planning their movement.

See CHANGELOG.txt for the full list of changes.

UPGRADING FROM 1.0.1

Stop the server and replace the Vulpine plugin for your platform.
Keep your existing Metamod entry, FoXBot configuration, and waypoints.
Restart the server, load a map, and run meta list. Check for Vulpine
1.0.2 with status RUN. Players joining the server need no extra files.

For a new installation, see FIRST-TIME SETUP below.


HOW IT WORKS

Routes and objectives

Vulpine uses authored FoXBot waypoints first. If a map has no waypoint
files, it can find walkable surfaces, ladders, spawns, and objectives
from the map itself and save those routes for the next match.

A sentry that stops a flag run can change the next attack. Teammates
share the sighting, flag carriers can try a different approach, and
Spies can move in to take the gun down. Reports expire as the fight
moves on. A destroyed gun or a new objective clears the old threat.

Movement and combat

Bots favor bunnyhopping on clear stretches when enabled. They check
headroom, speed, and landing space before a special jump. A Soldier
can aim for splash damage at an opponent's feet or jump to clear
an obstacle before firing at a sentry. A Spy can keep moving while
priming a grenade and adjust the throw to clear a ledge.

Team coordination

Before the gate opens, Blue gives Snipers room to aim at different
sentries. Red Demomen split gate assignments. Field defenders can
hold the opening through the first fight while Engineers prepare
to fall back if they lose their sentries.

On defense, one Heavy watches the likely approach to the flag while
additional Heavies can hold chokepoints. Engineers look after their
own gun first and can help with a teammate's equipment in reach.

Getting a pipe launch from a bot

With friendly fire off, a Blue Demoman can prepare two or three
pipes for a flag carrier. A nearby human carrying the flag gets
first use. Run toward the capture point and tap jump as you cross
the settled pipes. Keep steering toward the landing.

The Demoman waits for you to rise on the launch line. He can hold
fire if someone else is too close, the pipes roll away, or the path
is unsafe. A ready launch gives a bot carrier a route to the pipes.

By default, Vulpine remembers successful setups across matches.
If the server cannot write to the plugin folder, learning continues
in memory for the current map. See SERVER CONFIGURATION below.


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
   Check for Vulpine, version 1.0.2, with status RUN. The original
   FoXBot plugin should be absent from the running list.

   If the status is badf, run meta info followed by the plugin number.
   Check the pathname against the installed file, including its case.
   On Linux, check that the 32-bit runtime is installed. Restart the
   server after changing the plugin or its entry.


SERVER CONFIGURATION

Keep your existing foxbot.cfg. Vulpine uses the same bot settings
and needs no separate configuration file. If you use a custom FoXBot
data directory, keep using that directory.

   FoXBot settings    tfc/addons/foxbot/tfc/foxbot.cfg
   Dedicated server   tfc/server.cfg
   Local game host    tfc/listenserver.cfg

Use one file per setting. If several files set the same option,
the last command executed wins. To check a setting after the map
and bot configuration load, enter its name in the server console.

Launch memory

Both Windows and Linux default to vulpine_launch_memory 1.
If an earlier configuration sets it to 0, remove that line or
change the value to 1 to save history across matches.

Vulpine remembers how well Demoman-assisted pipe launches worked
from each approach to a capture point. Only combinations with at
least one successful landing qualify for saving. The history includes
the pipe count and landing results. It contains no player names.
Bots still check for threats, obstacles, and a safe landing each time.

Vulpine saves history in tfc/addons/vulpine/<map>.launch and reuses
it when the same map returns, including after a server restart.
Changed map data or waypoint layouts invalidate earlier results.

If Vulpine cannot save a file, it prints one notice and keeps new
results in memory for the current map. Existing history stays intact.
Vulpine tries again on the next map load. No permission changes are
required to play. To save history across matches, the server account
must be able to create and replace launch files in the plugin folder.

Set vulpine_launch_memory 0 to use current-map learning only. Saved
files stay on disk and are ignored while the setting is off. To reset
a map's history, stop the server and remove only that map's .launch
file. Leave the FoXBot files in place.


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


TROUBLESHOOTING

Vulpine is missing from meta list

Check the plugin entry and spelling in tfc/addons/metamod/plugins.ini.
Make sure Metamod is active and the plugin matches the server OS.
Start the server again after correcting the path.

Bots are missing their names or settings

Check the FoXBot data path, the server working directory, and read
permissions. Keep your existing foxbot.cfg, name files, and chat files.

Checking a jump or pipe launch

Jump logging is off by default. It has no effect on launch memory.
To inspect a jump, enter vulpine_jump_log 1 in the server console.
When you finish, enter vulpine_jump_log 0 to stop the messages.

Look for [flight] plan to see the selected pipe count. A profile
of -1 means the bot chose the launch site automatically. Flight
messages include the player slot, target, horizontal distance,
and vertical speed.

   Kind 0    Rocket
   Kind 1    Handheld concussion grenade
   Kind 2    Frag grenade
   Kind 3    Rocket plus frag grenade
   Kind 4    Pipe assist

A pulse records a detonation request. A touchdown records where the
runner landed. Check the game log to confirm a capture.


ROLLBACK

Stop the server. Restore the saved plugins.ini and the previous bot
plugin if needed. Restart and verify the active plugin with meta list.
The old plugin ignores Vulpine's .vnav and .launch files. Remove any
Vulpine-only settings you added to your configuration.


CREDITS AND LICENSE

Vulpine is an unofficial Team Fortress Classic project based on FoXBot.
See Source/CREDITS.txt for the original contributors and Source/COPYING
for the GNU General Public License.
