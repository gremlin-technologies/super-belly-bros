#!/usr/bin/env bash
# Prints the first real errors from Unreal's logs as Markdown, or nothing.
#   unreal_errors.sh <log folder>
# With --annotate it prints them, and the end of the newest log, as GitHub error notes
# instead. Those show on the pull request and can be read through GitHub's API.
set -euo pipefail

mode="markdown"
if [ "${1:-}" = "--annotate" ]; then
  mode="annotate"
  shift
fi
logs="$1"

errors=$(grep --recursive --no-filename --include='*.log' --include='*.txt' --extended-regexp \
  '(: (fatal )?error:|: error [A-Z]+[0-9]+|^\[?[^ ]*\]?.*: Error: |^ERROR: |undefined symbol|LogInit: .*fatal)' "$logs" 2>/dev/null \
  | sed --regexp-extended 's/^\[[0-9.:-]+\]\[ *[0-9]+\]//' | awk '!seen[$0]++ && ++kept <= 40' || true)

# A note is one line, so line ends and percent signs are written as codes. GitHub cuts a
# note at 4096 letters.
note() {
  local text
  text=$(printf '%s' "$2" | sed --regexp-extended 's/\r//g; s/^\[[0-9.:-]+\]\[ *[0-9]+\]//' | cut --characters=1-300)
  # Not with head: it stops reading early, which ends this script when the text is long.
  text=${text:0:3900}
  printf '::error title=%s::' "$1"
  printf '%s' "$text" | sed 's/%/%25/g' | awk 'NR > 1 { printf "%%0A" } { printf "%s", $0 }'
  printf '\n'
}

if [ "$mode" = "markdown" ]; then
  if [ -n "$errors" ]; then
    printf '\n### First errors\n\n```text\n%s\n```\n' "$errors"
  fi
  exit 0
fi

if [ -n "$errors" ]; then
  note "First errors" "$errors"
fi
newest=$(find "$logs" -maxdepth 1 -name '*.log' -printf '%T@ %p\n' 2>/dev/null | sort --numeric-sort | tail --lines 1 | cut --delimiter=' ' --fields=2-)
if [ -n "$newest" ]; then
  # In three parts, oldest first, because one note is too short.
  for from in 60 40 20; do
    note "End of $(basename "$newest"), last $from lines" "$(tail --lines "$from" "$newest" | sed --quiet 1,20p)"
  done
fi
