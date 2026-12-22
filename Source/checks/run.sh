#!/bin/bash
# Vulpine 1.0.1 native gameplay checks
set -eu
base="$(cd "$(dirname "$0")" && pwd)"
src=$base/../plugin
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
flags=(-std=gnu++17 -O2 -ffunction-sections -fdata-sections -fno-rtti -fno-exceptions -fno-threadsafe-statics -Wno-write-strings -Wno-attributes -Wno-unused-function -I"$src" -I"$src/metamod-p" -I"$src/hlsdk/common" -I"$src/hlsdk/dlls" -I"$src/hlsdk/engine" -I"$src/hlsdk/pm_shared")
if [[ ${SANITIZE:-0} == 1 ]]; then flags+=(-O0 -g1 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie); fi
python3 "$base/map_input.py" "$1" "$tmp/map.bin" "$2"
g++ "${flags[@]}" "$base/replay.cpp" "$base/relay_driver.cpp" "$src/vulpine_nav.cpp" "$src/bot_job_assessors.cpp" "$src/bot_combat.cpp" "$src/bot_client.cpp" "$base/jobs55.cpp" -Wl,--gc-sections -o "$tmp/test"
if [ -n "${3:-}" ]; then
  python3 "$base/stock_input.py" "$3" "$tmp/stock.bin"
  if [ -n "${4:-}" ]; then
    python3 "$base/map_input.py" "$4" "$tmp/dust.bin" "$5"
    extra=()
    if [ -n "${6:-}" ]; then
      python3 "$base/map_input.py" "$6" "$tmp/automatic.bin" -
      extra+=("$tmp/automatic.bin")
      if [ -n "${7:-}" ]; then
        python3 "$base/map_input.py" "$7" "$tmp/continuous.bin" -
        extra+=("$tmp/continuous.bin")
        if [ -n "${8:-}" ]; then
          python3 "$base/map_input.py" "$8" "$tmp/ostargh.bin" -
          extra+=("$tmp/ostargh.bin")
          if [ -n "${9:-}" ]; then
            python3 "$base/map_input.py" "$9" "$tmp/tiled.bin" "${10}"
            python3 "$base/map_input.py" "$9" "$tmp/raw.bin" -
            extra+=("$tmp/tiled.bin" "$tmp/raw.bin")
          fi
        fi
      fi
    fi
    "$tmp/test" "$tmp/map.bin" "$tmp/stock.bin" "$tmp/dust.bin" "${extra[@]}"
  else
    "$tmp/test" "$tmp/map.bin" "$tmp/stock.bin"
  fi
else
  "$tmp/test" "$tmp/map.bin"
fi
