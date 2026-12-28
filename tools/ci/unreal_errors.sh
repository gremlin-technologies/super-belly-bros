#!/usr/bin/env bash
# Prints the first real errors from Unreal's logs as Markdown, or nothing.
#   unreal_errors.sh <log folder>
set -euo pipefail

errors=$(grep --recursive --no-filename --include='*.log' --include='*.txt' --extended-regexp \
  '(: (fatal )?error:|: error [A-Z]+[0-9]+|^\[?[^ ]*\]?.*: Error: |^ERROR: |undefined symbol|LogInit: .*fatal)' "$1" 2>/dev/null \
  | sed --regexp-extended 's/^\[[0-9.:-]+\]\[ *[0-9]+\]//' | awk '!seen[$0]++' | head --lines 40 || true)

if [ -n "$errors" ]; then
  printf '\n### First errors\n\n```text\n%s\n```\n' "$errors"
fi
