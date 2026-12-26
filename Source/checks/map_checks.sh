#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Run with local BSP/FWP files. No writes to the game installation.
set -euo pipefail
if [[ $# != 4 ]]; then
  echo "Usage: bash map_checks.sh dustbowl.bsp dustbowl.fwp floodgate_b4.bsp floodgate_b4.fwp" >&2
  exit 2
fi
base="$(cd "$(dirname "$0")" && pwd)"
src=$base/../plugin
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
flags=(-std=gnu++17 -O2 -ffunction-sections -fdata-sections -fno-rtti -fno-exceptions -fno-threadsafe-statics -Wno-write-strings -Wno-attributes -Wno-unused-function -I"$src" -I"$src/metamod-p" -I"$src/hlsdk/common" -I"$src/hlsdk/dlls" -I"$src/hlsdk/engine" -I"$src/hlsdk/pm_shared")
if [[ ${SANITIZE:-0} == 1 ]]; then flags+=(-O0 -g1 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie); fi
mkdir -p "$tmp/maps" "$tmp/addons/vulpine"
for name in dustbowl floodgate_b4; do
  python3 "$base/map_input.py" "$1" "$tmp/$name.bin" "$2"
  cp "$1" "$tmp/maps/$name.bsp"
  shift 2
done
g++ "${flags[@]}" "$base/map_checks.cpp" "$base/relay_driver.cpp" "$src/vulpine_nav.cpp" "$src/bot_job_assessors.cpp" "$src/bot_combat.cpp" "$src/bot_client.cpp" "$base/jobs55.cpp" -Wl,--gc-sections -o "$tmp/test"
cd "$tmp"
for name in dustbowl floodgate_b4; do
  ./test "$name.bin" "$name" --cache
done
echo 'Map and decision checks passed.'
