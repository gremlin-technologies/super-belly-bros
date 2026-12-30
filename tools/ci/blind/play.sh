#!/usr/bin/env bash
# Throwaway, never merge. play.sh NAME ARGUMENTS...: joins, dresses, starts and attacks with real key presses.
set -uo pipefail
name=$1; shift
export VK_DRIVER_FILES=$(ls /usr/share/vulkan/icd.d/lvp_icd*.json | head -1) SUMO_BLIND=1
mkdir -p out
rm -rf game/Linux/Sumo/Saved
timeout --signal=KILL 75 game/Linux/Sumo.sh -AllowCPUDevices -ResX=640 -ResY=360 -ForceRes -windowed -nosound -unattended -stdout -FullStdOutLogOutput -sm5 "$@" > "out/$name.log" 2>&1 &
for _ in $(seq 60); do sleep 0.5; grep -q 'Engine is initialized' "out/$name.log" && break; done
sleep 3
press() { xdotool keydown "$1"; sleep "${2:-0.12}"; xdotool keyup "$1"; sleep "${3:-0.4}"; }
xdotool search --name '.*' 2>/dev/null | tail -1 | xargs -r xdotool windowfocus 2>/dev/null
press space; press Return
press e; press slash; press e
press space; press Return
sleep 3.5
for i in $(seq 8); do press space 0.6 0.9; press Return 0.6 0.9; done
pgrep -f Binaries/Linux/Sumo > /dev/null && echo "still playing at the end" >> "out/$name.log"
kill %1 2>/dev/null; pkill -KILL -f Binaries/Linux/Sumo; wait 2>/dev/null
echo "== $name: $(grep -c . "out/$name.log") lines"
grep -E 'Assertion|Sumo model SK_(Head|Body)|breadcrumb|Frame [0-9]' "out/$name.log" | cut -c1-200 | sort -u | head -14
