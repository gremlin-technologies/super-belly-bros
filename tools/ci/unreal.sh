#!/usr/bin/env bash
# Runs inside Epic's build image, with the repo at the current folder.
#   unreal.sh compile | import | test | package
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
  import)
    # The Blender models become Unreal's files. They're made fresh each time, never committed.
    "$UNREAL/Engine/Binaries/Linux/UnrealEditor-Cmd" "$project" \
      -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities \
      -run=pythonscript -script="$PWD/Art/import/import_models.py" \
      -unattended -nullrhi -nosplash -nosound -nopause -stdout -FullStdOutLogOutput \
      2>&1 | tee "$out/logs/import.log" || echo "The editor returned an error; the log decides."
    grep --quiet "All models are in" "$out/logs/import.log" || {
      echo "::error::The models didn't get into Unreal. See import.log."
      grep --extended-regexp "LogPython|Error:" "$out/logs/import.log" | tail --lines 30
      exit 1
    }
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
    echo "usage: $0 compile | import | test | package" >&2
    exit 2
    ;;
esac
