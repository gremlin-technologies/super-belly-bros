#!/usr/bin/env bash
# Runs inside Epic's build image, with the repo at the current folder.
#   unreal.sh compile | test | package
# UNREAL is the engine's folder.
set -euo pipefail

project="$PWD/Game/Sumo.uproject"
out="$PWD/out"
mkdir -p "$out/logs"

case "${1:-}" in
  compile)
    "$UNREAL/Engine/Build/BatchFiles/Linux/Build.sh" SumoEditor Linux Development \
      -project="$project" -waitmutex 2>&1 | tee "$out/logs/compile.log"
    ;;
  test)
    "$UNREAL/Engine/Binaries/Linux/UnrealEditor-Cmd" "$project" \
      -ExecCmds="Automation RunTests Sumo.;Quit" \
      -TestExit="Automation Test Queue Empty" \
      -ReportExportPath="$out/report" \
      -unattended -nullrhi -nosplash -nosound -nopause -stdout -FullStdOutLogOutput \
      2>&1 | tee "$out/logs/test.log"
    ;;
  package)
    "$UNREAL/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun \
      -project="$project" -platform=Linux -clientconfig=Development \
      -build -nocompileeditor -cook -stage -pak -archive -archivedirectory="$out/packaged" \
      -nodebuginfo -unattended -utf8output -noP4 \
      2>&1 | tee "$out/logs/package.log"
    ;;
  *)
    echo "usage: $0 compile | test | package" >&2
    exit 2
    ;;
esac
