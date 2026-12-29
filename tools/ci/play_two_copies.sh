#!/usr/bin/env bash
# Starts two copies of the packaged game on this machine, without a screen, lets them play
# a scripted match over the network and compares their hashes.
# The host shows the finished wrestlers and the other copy plain capsules, so this also checks
# that the model got into the package, and that a different look doesn't change the match.
#   play_two_copies.sh <packaged game folder> <log folder> [ticks]
set -euo pipefail

game="$1/Sumo.sh"
logs="$2"
ticks="${3:-10000}"
mkdir -p "$logs"

# One tick takes 1/60 second. Two more minutes for starting and finishing.
limit=$((ticks / 60 + 120))
common=(-nullrhi -nosound -unattended -stdout -FullStdOutLogOutput "-ExecCmds=t.MaxFPS 60"
  --scripted --stop-at "$ticks")

chmod +x "$game"
timeout "$limit" "$game" --host 47777 "${common[@]}" > "$logs/copy-host.log" 2>&1 &
host=$!
timeout "$limit" "$game" --join 127.0.0.1:47777 --capsules "${common[@]}" > "$logs/copy-join.log" 2>&1 &
join=$!
wait "$host" || echo "The hosting copy ended with code $?."
wait "$join" || echo "The joining copy ended with code $?."

# The hashes decide, not how the copies ended.
hashes() { grep --only-matching --extended-regexp 'Sumo tick [0-9]+ hash [0-9A-F]{16}' "$1" || true; }
hashes "$logs/copy-host.log" > "$logs/hashes-host.txt"
hashes "$logs/copy-join.log" > "$logs/hashes-join.txt"
last=$((ticks / 1000 * 1000))
if ! grep --quiet "Sumo tick $last hash" "$logs/hashes-host.txt"; then
  echo "::error::The two copies never got to tick $last together."
  tail --lines 5 "$logs/hashes-host.txt" "$logs/hashes-join.txt"
  exit 1
fi
if ! diff "$logs/hashes-host.txt" "$logs/hashes-join.txt"; then
  echo "::error::The two copies got different results."
  exit 1
fi
if ! model=$(grep --only-matching --max-count=1 "Sumo model SK_.*" "$logs/copy-host.log"); then
  echo "::error::The packaged game has no wrestler model."
  exit 1
fi
echo "::notice title=Model::$model"
echo "::notice title=Two copies::In step for $last ticks. $(tail --lines 1 "$logs/hashes-host.txt")"
