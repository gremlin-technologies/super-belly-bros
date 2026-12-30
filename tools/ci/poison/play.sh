#!/usr/bin/env bash
# Plays the packaged game with real key presses on a machine without a graphics card, and fails
# when it stops by itself. The other checks run the game without its drawing code, so a crash in
# there got past them all (SUMO-106).
#   play.sh <the Linux folder of a packaged game> <log folder> <how many games>
# Needs Xvfb, xdotool, a C compiler, Vulkan's headers and Mesa's Vulkan drivers.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
game=$(cd "$1" && pwd)
mkdir -p "$2"
logs=$(cd "$2" && pwd)
games="$3"

# The driver, and the layer that keeps it from drawing. Unreal sets the folders for other kinds of
# layers itself, so this is one that the loader finds by its place.
data=$(mktemp -d)
layers="$data/vulkan/implicit_layer.d"
mkdir -p "$layers"
cc -O2 -Wall -Wextra -Werror -shared -fPIC -fvisibility=hidden "$here/no_draw_layer.c" -o "$layers/no_draw.so"
cat > "$layers/no_draw.json" <<JSON
{
  "file_format_version": "1.2.0",
  "layer": {
    "name": "VK_LAYER_SUMO_no_draw",
    "type": "GLOBAL",
    "library_path": "$layers/no_draw.so",
    "api_version": "1.3.0",
    "implementation_version": "1",
    "description": "Draws nothing",
    "enable_environment": { "SUMO_NO_DRAW": "1" },
    "disable_environment": { "SUMO_DRAW": "1" }
  }
}
JSON
drivers=(/usr/share/vulkan/icd.d/lvp_icd*.json)
export VK_DRIVER_FILES="${drivers[0]}" XDG_DATA_HOME="$data" SUMO_NO_DRAW=1

Xvfb :9 -screen 0 1280x720x24 > /dev/null 2>&1 &
screen=$!
trap 'kill "$screen" 2> /dev/null || true; rm -rf "$data"' EXIT
export DISPLAY=:9 SDL_VIDEODRIVER=x11
sleep 1

# press <key> [seconds down] [seconds after]
press() {
  xdotool keydown "$1"
  sleep "${2:-0.12}"
  xdotool keyup "$1"
  sleep "${3:-0.4}"
}

chmod +x "$game/Sumo.sh" "$game/Sumo/Binaries/Linux/Sumo"
stopped=0
for number in $(seq "$games"); do
  log="$logs/play-$number.log"
  fills=(0x80000001 0xc0000001 0xd4000001 0x94400001 0xfffffff0 0x00000040 0x00004000 0x7fffffff 0x3f800000 0xbf800000)
  export SUMO_FILL=${fills[$((number - 1))]}
  # Without what an earlier game saved, like the looks.
  rm -rf "$game/Sumo/Saved"
  # The older of the two ways Unreal draws, because the software driver can't do the newer one.
  "$game/Sumo/Binaries/Linux/Sumo" Sumo -sm5 -AllowCPUDevices -windowed -ResX=640 -ResY=360 -ForceRes \
    -nosound -unattended -stdout -FullStdOutLogOutput > "$log" 2>&1 &
  copy=$!
  for _ in $(seq 120); do
    if grep --quiet "Engine is initialized" "$log" || ! kill -0 "$copy" 2> /dev/null; then break; fi
    sleep 0.5
  done
  sleep 3
  # Both join, find other clothes and get ready. Then they charge and launch in turns.
  press space
  press Return
  press e
  press slash
  press e
  press space
  press Return
  sleep 3.5
  for _ in $(seq 8); do
    press space 0.6 0.9
    press Return 0.6 0.9
  done
  if ! kill -0 "$copy" 2> /dev/null; then
    stopped=$((stopped + 1))
    why=$(grep --max-count=1 -a "Assertion failed\|Fatal error\|Unhandled Exception" "$log" || echo "It didn't say why.")
    echo "::error title=Game $number stopped by itself::$why"
    # The names are there when the build has its Sumo.sym.
    grep -a "^0x" "$log" | head -n 20 || true
  elif ! grep --quiet -a "Device Layer VK_LAYER_SUMO_no_draw" "$log"; then
    echo "::error title=Game $number::The game didn't find the layer, so it was too slow to play."
    stopped=$((stopped + 1))
  elif [ "$(grep -ac "Sumo model SK_Head" "$log")" -lt 3 ]; then
    # The first two are what everybody starts with.
    echo "::error title=Game $number::Nobody changed clothes, so the keys didn't arrive."
    stopped=$((stopped + 1))
  fi
  kill -KILL "$copy" 2> /dev/null || true
  wait "$copy" 2> /dev/null || true
done
echo "::notice title=Playing::$((games - stopped)) of $games games went well."
[ "$stopped" = 0 ]
