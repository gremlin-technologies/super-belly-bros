#!/usr/bin/env bash
# Builds blind_layer.c and registers it for the current user. It does nothing until
# SUMO_BLIND=1 is set.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
to="${XDG_DATA_HOME:-$HOME/.local/share}/vulkan/implicit_layer.d"
mkdir -p "$to"
cc -O2 -Wall -shared -fPIC -fvisibility=hidden "$here/blind_layer.c" -o "$to/libblind.so"
cat > "$to/blind.json" <<JSON
{
  "file_format_version": "1.2.0",
  "layer": {
    "name": "VK_LAYER_SUMO_blind",
    "type": "GLOBAL",
    "library_path": "$to/libblind.so",
    "api_version": "1.3.0",
    "implementation_version": "1",
    "description": "Draws nothing",
    "enable_environment": { "SUMO_BLIND": "1" },
    "disable_environment": { "SUMO_NO_BLIND": "1" }
  }
}
JSON
