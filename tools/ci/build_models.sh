#!/usr/bin/env bash
# Builds every model from its Blender script, into Art/out. Needs Python 3.13 with
# Blender's own package: pip install -r Art/requirements.txt
set -euo pipefail

cd "$(dirname "$0")/../.."
mkdir -p Art/out
python3 Art/wrestler/make_dumpling.py Art/out/SK_Dumpling.fbx
for model in Art/out/SK_*.fbx; do
  echo "$model: $(stat --format=%s "$model") bytes"
done
