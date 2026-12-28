#!/usr/bin/env bash
# Throwaway, never merge. Finds which engine plugin owns the two missing settings, prints
# only its name, and turns it on for this run.
set -uo pipefail
project="$PWD/Game/Sumo.uproject"
cd "$UNREAL/Engine"
name='fx.GPUSimulationTextureSizeX'
wide='f\x00x\x00\.\x00G\x00P\x00U\x00S\x00i\x00m\x00u\x00l\x00a\x00t\x00i\x00o\x00n\x00T\x00e\x00x\x00t\x00u\x00r\x00e\x00S\x00i\x00z\x00e\x00X'
{
  timeout 300 grep -rl --include='*.cpp' --include='*.h' -F "$name" Plugins Source 2>/dev/null
  find Plugins Binaries/Linux -name 'libUnrealEditor-*.so' -print0 | LC_ALL=C timeout 300 xargs -0 -P4 -n20 grep -laP "$wide" 2>/dev/null
} | sort -u > /tmp/hits
echo "::notice title=Where the setting is::$(head -20 /tmp/hits | awk 'NR>1{printf "%%0A"}{printf "%s",$0}')"
plugins="ACLPlugin"
while read -r hit; do
  dir=$(dirname "$hit")
  while [ "$dir" != . ] && [ "$dir" != / ]; do
    u=$(ls "$dir"/*.uplugin 2>/dev/null | head -1)
    if [ -n "$u" ]; then plugins="$plugins $(basename "$u" .uplugin)"; break; fi
    dir=$(dirname "$dir")
  done
done < /tmp/hits
plugins=$(echo "$plugins" | tr ' ' '\n' | sort -u)
echo "::notice title=Plugins turned on::$(echo $plugins)"
list=$(for p in $plugins; do printf '{ "Name": "%s", "Enabled": true },' "$p"; done)
sed -i "s|\"Modules\": \[|\"Plugins\": [ ${list%,} ],\n\t\"Modules\": [|" "$project"
cat "$project"
