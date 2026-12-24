#!/usr/bin/env python3
"""Verify accounting invariant C1+C2+N1+...+N8+R == generated for every row in a CSV."""

import csv
import sys
from pathlib import Path

REQUIRED = [
    "generated", "C1", "C2", "N1", "N2", "N3", "N4", "N5", "N6", "N7", "N8", "R"
]

def main() -> int:
    if len(sys.argv) != 2:
        print(f"Usage: {sys.argv[0]} <results.csv>", file=sys.stderr)
        return 2

    path = Path(sys.argv[1])
    if not path.is_file():
        print(f"File not found: {path}", file=sys.stderr)
        return 2

    failed = False
    with path.open(newline="") as f:
        reader = csv.DictReader(f)
        missing = [c for c in REQUIRED if c not in reader.fieldnames]
        if missing:
            print(f"Missing columns: {missing}", file=sys.stderr)
            return 1

        for i, row in enumerate(reader, start=2):
            try:
                gen = int(row["generated"])
                total = sum(int(row[c]) for c in REQUIRED[1:])
            except (KeyError, ValueError) as e:
                print(f"Row {i}: parse error {e}", file=sys.stderr)
                failed = True
                continue
            if total != gen:
                print(f"Row {i}: FAIL sum={total} generated={gen}", file=sys.stderr)
                failed = True
            else:
                print(f"Row {i}: PASS")

    return 1 if failed else 0

if __name__ == "__main__":
    sys.exit(main())
