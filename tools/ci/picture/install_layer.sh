#!/usr/bin/env bash
# Builds empty_layout_layer.c and registers it for the current user. It does nothing until
# SUMO_EMPTY_LAYOUT=1 is set.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
to="${XDG_DATA_HOME:-$HOME/.local/share}/vulkan/implicit_layer.d"
mkdir -p "$to"
cc -O2 -Wall -Wextra -Werror -shared -fPIC -fvisibility=hidden "$here/empty_layout_layer.c" -o "$to/libempty_layout.so"
cat > "$to/empty_layout.json" <<JSON
{
  "file_format_version": "1.2.0",
  "layer": {
    "name": "VK_LAYER_SUMO_empty_layout",
    "type": "GLOBAL",
    "library_path": "$to/libempty_layout.so",
    "api_version": "1.3.0",
    "implementation_version": "1",
    "description": "Gives pipelines without a layout an empty one",
    "enable_environment": { "SUMO_EMPTY_LAYOUT": "1" },
    "disable_environment": { "SUMO_NO_EMPTY_LAYOUT": "1" }
  }
}
JSON
