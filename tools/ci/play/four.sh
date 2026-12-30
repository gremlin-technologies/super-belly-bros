#!/usr/bin/env bash
# Throwaway. four.sh <Linux folder> <logs> <games> <arena> <seconds>
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd); game=$(cd "$1" && pwd); mkdir -p "$2"; logs=$(cd "$2" && pwd)
data=$(mktemp -d); layers="$data/vulkan/implicit_layer.d"; mkdir -p "$layers"
cc -O2 -Wall -Wextra -Werror -shared -fPIC -fvisibility=hidden "$here/no_draw_layer.c" -o "$layers/no_draw.so"
cat > "$layers/no_draw.json" <<JSON
{"file_format_version":"1.2.0","layer":{"name":"VK_LAYER_SUMO_no_draw","type":"GLOBAL","library_path":"$layers/no_draw.so","api_version":"1.3.0","implementation_version":"1","description":"Draws nothing","enable_environment":{"SUMO_NO_DRAW":"1"},"disable_environment":{"SUMO_DRAW":"1"}}}
JSON
drivers=(/usr/share/vulkan/icd.d/lvp_icd*.json); export VK_DRIVER_FILES="${drivers[0]}" XDG_DATA_HOME="$data"; [ "$6" = draw ] || export SUMO_NO_DRAW=1; size="-ResX=640 -ResY=360"; [ "$6" = draw ] && size="-ResX=320 -ResY=176"
Xvfb :9 -screen 0 1280x720x24 > /dev/null 2>&1 &
export DISPLAY=:9 SDL_VIDEODRIVER=x11; sleep 1
T=$(dirname "$(find "$game" -name default.json | head -1)"); cp -r "$T" "$data/tuning"
sed -i -E 's/("shrink_after": \{ "value": )15/\13/; s/("shrink_extra": \{ "value": )8/\10/; s/("perfects_needed": \{ "value": )3/\11/' "$data/tuning/default.json"
grep -E 'shrink_after|shrink_extra|perfects_needed' "$data/tuning/default.json" | cut -c1-60
chmod +x "$game/Sumo.sh" "$game/Sumo/Binaries/Linux/Sumo"; crashed=0; fine=0
for n in $(seq "$3"); do
  log="$logs/$4-$n.log"
  timeout --signal=KILL "$5" "$game/Sumo/Binaries/Linux/Sumo" Sumo -sm5 -AllowCPUDevices -windowed $size -ForceRes -nosound -unattended -stdout -FullStdOutLogOutput --scripted --players 4 --arena "$4" --tuning "$data/tuning" > "$log" 2>&1
  code=$?
  why=$(grep -am1 "Assertion failed\|Fatal error\|Unhandled Exception" "$log" || true)
  if [ $code = 137 ] && [ -z "$why" ] && { [ "$6" = draw ] || grep -qa "Device Layer VK_LAYER_SUMO_no_draw" "$log"; }; then fine=$((fine+1)); else crashed=$((crashed+1)); echo "GAME $n code $code $why"; grep -an "SIGSEGV\|^0x\|Ensure\|Critical" "$log" | cut -c1-220 | head -40; grep -a -B12 "Critical error" "$log" | cut -c1-200 | head -14; fi
  echo "game $n frames $(grep -aoE '^\[[0-9.:-]+\]\[ *[0-9]+\]' "$log" | tail -1) $(grep -ac 'Sumo model SK_Head' "$log") heads $(grep -ac 'Ensure condition' "$log") ensures"
done
[ "$6" = draw ] || grep -a LAYERBUF "$log" | cut -d" " -f2 | sort | uniq -c
echo "RESULT $6 $4: $fine fine, $crashed stopped, of $3"
