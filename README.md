# Vulpine 1.0.1

Team Fortress Classic · Windows and Linux (x86) · Metamod server plugin<br>
December 21, 2026

Vulpine enhances FoXBot for Team Fortress Classic. It builds on FoXBot’s bot system, adding smarter movement, class tactics, and team coordination while keeping your existing bot names, skill settings, and other FoXBot configuration intact.

Vulpine uses existing FoXBot waypoints when available. On maps without waypoint files, it can generate routes from the map geometry, identify objectives, and save navigation data for future matches.

## HOW IT WORKS

Vulpine combines spatial analysis, predictive calculations, situational awareness, and shared team intelligence to make decisions in real time. Each bot independently evaluates its surroundings while contributing information that can influence the decisions of its teammates.

### Map Awareness

Vulpine analyzes the map’s geometry, terrain, hazards, and objective logic to understand how a match is intended to progress. On maps without existing waypoints, it can generate its own navigation network, identify strategic positions, and preserve that information for future matches.

### Adaptive Navigation

Bots continuously evaluate their routes based on distance, exposure, known threats, and previous attempts. Teams maintain a short-term memory of unsuccessful flag runs, allowing subsequent carriers to favor alternative approaches when a particular route becomes heavily defended.

### Shared Team Intelligence

Bots communicate enemy sentry sightings internally, allowing teammates to anticipate threats before encountering them directly. They can coordinate attacks from multiple angles, avoid wasting grenades on the same target, and adjust their routes around established defenses.

### Predictive Movement

Vulpine calculates jump trajectories using velocity, gravity, available clearance, and anticipated landing positions. Bots can perform rocket jumps, concussion jumps, handheld grenade jumps, air strafing, and bunnyhopping while accounting for their health, equipment, and surroundings.

### Dynamic Combat

Bots evaluate firing angles, projectile trajectories, enemy movement, and environmental cover. A Spy can calculate a grenade arc over an obstruction, while a Demoman can observe where his pipebombs come to rest and adjust subsequent shots to improve accuracy.

### Tactical Adaptation

Engineers remember previous sentry placements, evaluate alternative firing positions, and adjust their defenses as the battle develops. Demomen seek concealment while maintaining awareness of their traps. Flag carriers balance speed, survival, and the opportunity to make a decisive push.

### Coordinated Teamplay

Under favorable conditions, bots can coordinate advanced maneuvers such as a Demoman preparing a three-pipe launch for a flag carrier, calculating the approach, timing the detonation, and helping propel the carrier toward the capture point.

All movement, aiming, weapon usage, and special maneuvers are executed through normal player inputs and governed by the game’s physics.

## Play

[Download Vulpine-1.0.1.zip](./Vulpine-1.0.1.zip?raw=true) · [Setup and rollback guide](./README.txt) · [SHA-256 checksums](./SHA256SUMS.txt)

The ZIP includes native **Windows** and **Linux** plugins. Both use the same bot logic, configuration, and waypoint formats. Only the server host needs Vulpine. Players can join from either platform.

For a new installation, set up Metamod and the data files from the [latest FoXBot release on GitHub](https://github.com/APGRoboCop/foxbot/releases). Keep your existing FoXBot data if you already have it.

Stop the server. Copy the file for your server into `tfc/addons/vulpine/`, then replace the FoXBot entry in `tfc/addons/metamod/plugins.ini` with the matching line.

| Server | Plugin | Metamod entry |
| --- | --- | --- |
| Windows x86 | [vulpine.dll](./Install/addons/vulpine/vulpine.dll) | `win32 addons/vulpine/vulpine.dll` |
| Linux x86 | [vulpine.so](./Install/addons/vulpine/vulpine.so) | `linux addons/vulpine/vulpine.so` |

Both plugins target 32-bit GoldSrc with SSE2. Linux hosts need the 32-bit glibc runtime (2.27 or newer), including on x86-64. See the [setup guide](./README.txt) for file permissions, checksums, and first-time setup.

Start the server, load a map, and run `meta list` in the server console. Look for **Vulpine**, **v1.0.1**, and **RUN**. Enable only one bot plugin.

## FAQ

<details>
<summary><strong>Does Vulpine replace FoXBot?</strong></summary>

Only the plugin that Metamod loads. Vulpine includes the FoXBot code it builds on and reads your existing `foxbot.cfg`, bot names, chat files, and waypoints. Keep your FoXBot data folder and switch the FoXBot entry in `plugins.ini` to Vulpine. Run only Vulpine. There’s no need to set up your bots again.

</details>

<details>
<summary><strong>Does Vulpine support every map?</strong></summary>

Vulpine is designed to extend bot compatibility across TFC's extensive library of stock and custom maps, including those that have never received dedicated waypoint support. Highly specialized objectives and unconventional map mechanics may still benefit from handmade waypoints and scripts.

</details>

<details>
<summary><strong>Do the bots actually learn?</strong></summary>

Yes. Vulpine builds upon FoXBot's neural network, genetic algorithm, and experience systems with additional layers of tactical adaptation. Bots evaluate combat performance, remember dangerous locations, and reconsider unsuccessful strategies. Certain learned information can persist between matches, allowing experience to influence future decisions.

</details>

<details>
<summary><strong>Can I customize the difficulty?</strong></summary>

Yes. Vulpine preserves FoXBot's extensive configuration capabilities, giving server administrators control over skill levels, aiming accuracy, movement preferences, bot population, and more. This allows for experiences ranging from casual practice to challenging, competitive-style matches.

</details>

<details>
<summary><strong>Does Vulpine require an external AI service?</strong></summary>

No. Everything from neural network calculations and predictive physics to automatic navigation generation and coordinated team tactics runs entirely on the host computer. No external AI services, API keys, subscriptions, or dedicated AI hardware are required.

</details>

<details>
<summary><strong>How extensively has Vulpine been tested?</strong></summary>

Vulpine includes a dedicated regression testing framework that evaluates thousands of gameplay conditions using real map geometry, waypoint networks, and simulated combat scenarios. Version 1.0.1 passed **119,383 automated regression checks**, with testing spanning **611 waypoint snapshots**, all nine standard player classes, and advanced movement and tactical behaviors.

</details>

## Source

[Build guide](./Source/BUILD.txt) · [Plugin source](./Source/plugin/) · [Tests](./Source/checks/)

## Credits

Project direction, gameplay design, and playtesting by **Nick Burns (c99)**. Based on FoXBot by Tom Simpson and the [FoXBot contributors](./Source/CREDITS.txt).

Vulpine and FoXBot are licensed under the [GNU GPL v2 or later](./Source/COPYING). Bundled components retain their original notices.
