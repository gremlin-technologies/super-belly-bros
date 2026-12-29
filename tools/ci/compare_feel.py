#!/usr/bin/env python3
"""Puts two feel reports side by side as one Markdown table.

  compare_feel.py before.txt after.txt

before.txt may be empty or missing, for when the old version had no report.
"""
import pathlib
import sys


def rows(path: str) -> list[tuple[str, str]]:
    file = pathlib.Path(path)
    lines = file.read_text().splitlines() if file.is_file() else []
    cells = [[cell.strip() for cell in line.strip("|").split("|")] for line in lines if line.startswith("|")]
    return [(row[0], row[1]) for row in cells[2:] if len(row) == 2]


def main() -> int:
    before, after = dict(rows(sys.argv[1])), rows(sys.argv[2])
    if not after:
        print("There's no new feel report.", file=sys.stderr)
        return 1
    print("| 1,000 rounds, equal bots | main | this change | |\n| --- | --- | --- | --- |")
    for name, value in after:
        old = before.get(name, "")
        print(f"| {name} | {old} | {value} | {'changed' if old and old != value else ''} |")
    return 0


if __name__ == "__main__":
    sys.exit(main())
