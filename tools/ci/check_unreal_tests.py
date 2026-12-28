#!/usr/bin/env python3
"""Reads the report Unreal's tests leave behind and decides pass or fail.

The editor can exit cleanly after a failed test, or without running any, so the report
is what counts.

  check_unreal_tests.py out/report/index.json --must-pass Sumo.Smoke
"""
import argparse
import json
import pathlib
import sys


def problems_in(report: dict, must_pass: list[str]) -> list[str]:
    tests = report.get("tests", [])
    if not tests:
        return ["No tests ran."]
    problems = []
    for test in tests:
        name = test.get("fullTestPath", "a test with no name")
        if test.get("state") != "Success":
            problems.append(f"{name}: {test.get('state', 'no result')}")
            for entry in test.get("entries", []):
                event = entry.get("event", {})
                if event.get("type") == "Error":
                    problems.append(f"  {event.get('message', '')}")
    names = {test.get("fullTestPath") for test in tests}
    problems += [f"{name} didn't run." for name in must_pass if name not in names]
    return problems


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("report", type=pathlib.Path)
    parser.add_argument("--must-pass", action="append", default=[], metavar="TEST")
    arguments = parser.parse_args()

    if not arguments.report.is_file():
        print(f"::error::There's no test report at {arguments.report}. The editor stopped before the tests ran.")
        return 1
    # Unreal starts the file with a byte-order mark.
    report = json.loads(arguments.report.read_text(encoding="utf-8-sig"))
    problems = problems_in(report, arguments.must_pass)
    for problem in problems:
        print(f"::error::{problem}")
    if not problems:
        print(f"{len(report['tests'])} Unreal tests passed.")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
