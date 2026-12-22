# Vulpine 1.0.1

Team Fortress Classic · Windows x86 · Metamod server plugin  
December 21, 2026

Vulpine brings a new approach to bot intelligence in Team Fortress Classic. Built on the foundations of FoXBot, it combines map awareness, class strategy, and real-time decision-making to create more inventive, responsive opponents and teammates.

Vulpine uses existing FoXBot waypoints when available. On maps without waypoint files, it can generate routes from the map geometry, identify objectives, and save navigation data for future matches.

## Play

[Download Vulpine-1.0.1.zip](./Vulpine-1.0.1.zip?raw=true) · [Setup and rollback guide](./README.txt) · [DLL checksum](./SHA256SUMS.txt)

The plugin runs on the host. For a fresh installation, start with Metamod and the data files from the [latest FoXBot release on GitHub](https://github.com/APGRoboCop/foxbot/releases). If you already use Vulpine, stop the server before replacing [vulpine.dll](./Install/addons/vulpine/vulpine.dll).

## Build and test

The [build guide](./Source/BUILD.txt) covers the compiler, plugin architecture, and offline checks. Browse the [plugin source](./Source/plugin/) or the [test suite](./Source/checks/).

## Credits

Project direction, gameplay design, and playtesting by **Nick Burns (c99)**. Based on FoXBot by Tom Simpson and the [FoXBot contributors](./Source/plugin/Readme.txt).

Vulpine and FoXBot are licensed under the [GNU GPL v2 or later](./Source/COPYING). Bundled components retain their original notices.
