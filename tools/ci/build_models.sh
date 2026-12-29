#!/usr/bin/env bash
# Builds every model from its Blender script, into Art/out. Needs Python 3.13 with
# Blender's own package: pip install -r Art/requirements.txt
set -euo pipefail

cd "$(dirname "$0")/../.."
rm --force Art/out/SK_*.fbx
python3 Art/make_models.py
command ls -l Art/out
