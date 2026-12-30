#!/usr/bin/env bash
# Throwaway, never merge. run.sh NAME SECONDS GAME-ARGUMENTS...
set -uo pipefail
name=$1; seconds=$2; shift 2
export VK_DRIVER_FILES=$(ls /usr/share/vulkan/icd.d/lvp_icd*.json | head -1) SUMO_BLIND=1
mkdir -p out
start=$(date +%s)
timeout --signal=KILL "$seconds" game/Linux/Sumo.sh -RenderOffscreen -AllowCPUDevices -ResX=640 -ResY=360 -ForceRes -windowed -nosound -unattended -stdout -FullStdOutLogOutput "$@" > "out/$name.log" 2>&1
echo "== $name: exit $? after $(( $(date +%s) - start )) s, $(wc -l < "out/$name.log") lines"
grep -nE 'Assertion|Fatal|Signal|Exception|Error:|Frame [0-9]+|Sumo tick|Sumo stopped|Failed to' "out/$name.log" | cut -c1-240 | head -25
echo "-- end"; tail -n 14 "out/$name.log" | cut -c1-240
