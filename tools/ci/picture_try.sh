#!/usr/bin/env bash
# Throwaway, never merge.
set -uo pipefail
export VK_DRIVER_FILES=$(ls /usr/share/vulkan/icd.d/lvp_icd*.json | head -1)
enc() { sed -E 's/\r//g; s/^\[[0-9.:-]+\]\[ *([0-9]+)\]/\1 /' | cut -c1-260 | head -c 3900 | sed 's/%/%25/g' | awk 'NR>1{printf "%%0A"}{printf "%s",$0}'; }
echo "::notice title=gpu::$(vulkaninfo --summary 2>/dev/null | grep -E 'deviceName|apiVersion|driverInfo' | enc)"
mkdir -p out; chmod +x game/Linux/Sumo.sh
start=$(date +%s)
timeout 600 game/Linux/Sumo.sh -RenderOffscreen -AllowCPUDevices -ResX=1280 -ResY=720 -ForceRes -windowed -nosound -unattended -stdout -FullStdOutLogOutput $FLAGS "-ExecCmds=HighResShot 1280x720" > out/a.log 2>&1 &
game=$!
for _ in $(seq 60); do sleep 5; kill -0 "$game" 2>/dev/null || break; [ -n "$(find game -name '*.png')" ] && sleep 5 && break; done
kill "$game" 2>/dev/null; pkill -f Binaries/Linux/Sumo 2>/dev/null; wait
echo "::notice title=took::$(( $(date +%s) - start )) s, $(wc -l < out/a.log) lines, pictures: $(find game -name '*.png' | tr '\n' ' ')"
echo "::notice title=vulkan::$(grep -E 'Error|Warning: .*(ulkan|RHI)|Fatal|Assert|Signal|Exception|libvulkan_lvp|VUID|alidation' out/a.log | head -30 | enc)"
at=$(grep -n 'Failed to enter' out/a.log | head -1 | cut -d: -f1)
if [ -n "$at" ]; then for b in 30 15; do echo "::notice title=before error $b::$(head -n $((at + 2)) out/a.log | tail -n "$b" | head -15 | enc)"; done; fi
for b in 60 40 20; do echo "::notice title=end $b::$(tail -n "$b" out/a.log | head -20 | enc)"; done
