#!/bin/bash
# Vulpine 1.0.1 native navigation and loader checks
set -eu
base="$(cd "$(dirname "$0")" && pwd)"
src=$base/../plugin
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
flags=(-std=gnu++17 -O2 -ffunction-sections -fdata-sections -fno-rtti -fno-exceptions -fno-threadsafe-statics -Wno-write-strings -Wno-attributes -Wno-unused-function -I"$src" -I"$src/metamod-p" -I"$src/hlsdk/common" -I"$src/hlsdk/dlls" -I"$src/hlsdk/engine" -I"$src/hlsdk/pm_shared")
if [[ ${SANITIZE:-0} == 1 ]]; then flags+=(-O1 -g1 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie); fi
g++ "${flags[@]}" "$base/navigation.cpp" "$src/vulpine_nav.cpp" -Wl,--gc-sections -o "$tmp/test"
"$tmp/test" "$tmp" "$@"
