#!/usr/bin/env bash
# Builds every model from its Blender script, into Art/out. Needs Python 3.13 with
# Blender's own package: pip install bpy==5.3.1
set -euo pipefail

cd "$(dirname "$0")/../.."
mkdir -p Art/out
python3 Art/test/make_test_wrestler.py Art/out/SK_TestWrestler.fbx
for model in Art/out/SK_*.fbx; do
  echo "$model: $(stat --format=%s "$model") bytes"
done
