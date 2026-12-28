#!/usr/bin/env bash
# Runs the game without a screen, holds real keys down for half a second and checks that
# each wrestler went the right way, in the match and on the screen.
#   press_keys.sh <log folder>
# UNREAL is the engine's folder.
set -euo pipefail

logs="$1"
mkdir -p "$logs"

# hold <keys> <red x> <red y> <blue x> <blue y>: which way each should go, as -1, 0 or 1.
hold() {
  local log="$logs/keys-$1.log"
  timeout 300 "$UNREAL/Engine/Binaries/Linux/UnrealEditor-Cmd" "$PWD/Game/Sumo.uproject" -game \
    -nullrhi -nosound -nosplash -unattended -stdout -FullStdOutLogOutput "-ExecCmds=t.MaxFPS 60" \
    --hold-keys "$1" --stop-at 40 > "$log" 2>&1 || echo "The game ended with code $?."
  grep --only-matching --extended-regexp 'Sumo wrestler [01] match .*' "$log" | awk -v want="$2 $3 $4 $5" -v keys="$1" '
    function way(from, to) { return to - from > 50 ? 1 : (from - to > 50 ? -1 : (to - from < 1 && from - to < 1 ? 0 : 9)) }
    BEGIN { split(want, w, " ") }
    {
      start = $3 == 0 ? -220 : 220
      # The screen may be one tick behind the match, about 7 cm.
      close_by = ($5 - $8) ^ 2 + ($6 - $9) ^ 2 < 100
      right = way(start, $5) == w[1 + 2 * $3] && way(0, $6) == w[2 + 2 * $3] &&
              way(start, $8) == w[1 + 2 * $3] && way(0, $9) == w[2 + 2 * $3]
      print keys ": " $0
      if (close_by && right) good++
    }
    END { exit good == 2 ? 0 : 1 }' || {
    echo "::error title=Controls::Holding $1 didn't move the wrestlers the right way."
    exit 1
  }
}

hold D,Left 1 0 -1 0
# Up on the screen is toward smaller y.
hold W,Down 0 -1 0 1
echo "::notice title=Controls::D and Left, then W and Down, moved red and blue the right way."
