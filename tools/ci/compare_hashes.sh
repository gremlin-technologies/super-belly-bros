#!/usr/bin/env bash
# Compares the output of sumo_hashes from several compilers.
#   compare_hashes.sh <expected line count> <file> <file> [file...]
set -euo pipefail

if [ "$#" -lt 3 ]; then
  echo "usage: $0 <expected line count> <file> <file> [file...]" >&2
  exit 2
fi

expected="$1"
first="$2"
shift 1
failed=0

for file in "$@"; do
  lines=$(wc -l < "$file")
  if [ "$lines" -ne "$expected" ]; then
    echo "::error::$file has $lines lines, expected $expected"
    failed=1
  fi
done

shift 1
for file in "$@"; do
  if difference=$(diff --strip-trailing-cr "$first" "$file"); then
    echo "same: $first and $file"
  else
    echo "::error::$first and $file disagree. The first differences:"
    head -n 6 <<< "$difference"
    failed=1
  fi
done

exit "$failed"
