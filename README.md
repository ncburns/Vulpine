# Vulpine 1.0.2

**Team Fortress Classic** &nbsp;·&nbsp; Metamod server plugin &nbsp;·&nbsp; `Windows x86` `Linux x86`<br>
<sub>December 26, 2026</sub>

**Vulpine enhances FoXBot for Team Fortress Classic.** It builds on FoXBot’s bot system, adding smarter movement, class tactics, and team coordination while keeping your existing bot names, skill settings, and other FoXBot configuration intact.

> **Automatic waypoint generation**<br>
> Vulpine can play maps that have no waypoint files. It reads the map geometry, finds walkable routes and objectives, and can save the routes for future matches. Existing FoXBot waypoints always take priority.

[**Download Vulpine 1.0.2**](./Vulpine_1.0.2.zip?raw=true) &nbsp;·&nbsp; [Release notes](https://github.com/ncburns/Vulpine/releases/tag/v1.0.2) &nbsp;·&nbsp; [Full changelog](./CHANGELOG.txt) &nbsp;·&nbsp; [Setup and rollback](./README.txt)

## What's new in 1.0.2

**Bots learn from experience**<br>
Teams remember failed attacks, share enemy sentry locations, and adapt their strategies as the match progresses. Bots can remember which pipe launches worked even after a server restart.

**Advanced movement and trick jumps**<br>
Bots use bunnyhopping, air strafing, rocket jumps, concussion jumps, handheld grenade jumps, and combined rocket-grenade jumps. They check terrain, timing, and landing space before committing.

**Human and bot coordination**<br>
Demomen can prepare two- or three-pipe launches for teammates and evaluate launch sites on unfamiliar maps. With friendly fire off, a nearby human flag carrier gets priority.

**Smarter, class-specific combat**<br>
Soldiers anticipate movement and aim for splash damage. Spies disguise as classes on the opposing team and calculate grenade trajectories. Snipers coordinate charged shots against separate sentry targets.

**Adaptive team strategies**<br>
Attackers exploit alternate routes, coordinate timed pushes, and respond to established defenses. Defenders divide responsibilities, protect objectives, and fall back as positions are lost.

**Improved environmental awareness**<br>
Bots anticipate hazards, evade grenades and detpacks, navigate around players and buildings, and account for moving obstacles when planning their movement.

## How it works

### Map awareness and navigation

Vulpine uses existing FoXBot waypoints first. On maps without waypoint files, it can find walkable surfaces, stairs, ramps, ladders, spawns, and objectives in the map geometry. It can cache these routes for later matches. Handmade routes and scripts remain useful for special objectives and moving platforms.

### Shared team intelligence

A bot that spots a sentry can warn teammates before they turn the same corner. Carriers weigh the risk of another attempt against alternate routes, a timed tunnel, or a jump. Reports expire as the fight moves on. A destroyed sentry or a new objective clears the old threat.

### Movement and combat

Bots check speed, headroom, hazards, and landing space before trying rocket, concussion, or frag jumps. On open ground they can bunnyhop, steer in the air, and pass slower teammates. In tight spaces they slow down to line up a shot or reach a ladder.

### Class tactics

Engineers give their own sentry priority and can repair a teammate's equipment within wrench reach. One Heavy watches the likely approach to the flag while additional Heavies can hold chokepoints. Spies choose disguises from the opposing team's current classes. Snipers can split sentry targets and hold a charged shot until the gate clears.

### Getting a pipe launch

With friendly fire off, carry the Blue flag toward a friendly Demoman's settled pipes. **Run toward the capture point and tap jump as you cross the pipes.** Keep steering toward the landing. The Demoman checks your direction, waits for you to rise, and can hold fire if someone is too close or the path is unsafe.

## Play

Only the server host needs Vulpine. The ZIP includes both native plugins, the setup guide, the changelog, and the source.

**Already using Vulpine?** Stop the server, replace the plugin in `tfc/addons/vulpine/` for your platform, and restart. Keep your current Metamod entry, FoXBot data, and settings.

**Using FoXBot or starting fresh?** Keep your existing FoXBot data or install Metamod and the [FoXBot data files](https://github.com/APGRoboCop/foxbot/releases). Copy the matching plugin to `tfc/addons/vulpine/` and replace the FoXBot entry in `tfc/addons/metamod/plugins.ini` with one line from the table.

| Server | Plugin | Metamod entry |
| --- | --- | --- |
| Windows x86 | [vulpine.dll](./Install/addons/vulpine/vulpine.dll) | `win32 addons/vulpine/vulpine.dll` |
| Linux x86 | [vulpine.so](./Install/addons/vulpine/vulpine.so) | `linux addons/vulpine/vulpine.so` |

Both plugins target 32-bit GoldSrc with SSE2. Linux hosts need the 32-bit glibc runtime (2.27 or newer), including on x86-64. See the [setup guide](./README.txt) for file permissions, checksums, and first-time setup.

Start the server, load a map, and run `meta list` in the server console. Look for **Vulpine**, **v1.0.2**, and **RUN**. Enable only one bot plugin. [Verify the extracted files](./SHA256SUMS.txt).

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

Yes. If a sentry shuts down a route, the next flag carrier can try another approach. Reports fade as the situation changes. Vulpine also remembers which pipe launches worked on each map. When it can write to the plugin folder, it saves successful setups across server restarts. On a read-only server it keeps learning for the current map.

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

**AI-controlled bots and analysis.** In addition to extensive hands-on playtesting throughout development, Vulpine was tested in 12 fully automated matches on dedicated Linux servers, with AI-controlled bots playing both sides. Teams ranged from 5v5 to 12v12, with nearly five hours of game time across the series. AI-assisted analysis of server logs examined route selection, flag progression, defensive positioning, class-specific behavior, and how teams adapted as each match progressed.

**Movement analysis.** Video replays and HLTV demo data from real players were analyzed to study jump timing, air strafing, and landing accuracy. Comparing where players looked with the direction they traveled showed how they carried speed through a turn.

**Controlled jump trials.** Extensive timing trials were conducted for handheld grenade jumps, frag jumps, concussion jumps, rocket jumps, and combined rocket-grenade jumps. Takeoff speed, jump timing, detonation timing, firing sequences, and air strafing were evaluated to determine their effects on trajectory, distance, and landing accuracy. In one trial, a timing adjustment of just 70 milliseconds turned a missed landing into a successful capture.

Two and three-pipe launches were also compared across multiple classes, approach angles, and server update rates. A successful landing required the flag carrier to survive and land directly on the capture point.

**Automated checks.** Repeatable tests covered automatic waypoint generation, route selection, class assignments, resupply decisions, and hazard avoidance. The Linux plugin was also checked for clean startup and shutdown.

</details>

## Source

[Build guide](./Source/BUILD.txt) · [Plugin source](./Source/plugin/) · [Tests](./Source/checks/)

## Credits

Project direction, gameplay design, and playtesting by **Nick Burns (c99)**. Based on FoXBot by Tom Simpson and the [FoXBot contributors](./Source/CREDITS.txt).

Vulpine and FoXBot are licensed under the [GNU GPL v2 or later](./Source/COPYING). Bundled components retain their original notices.
