#!/usr/bin/env python3
"""Verify the Phase 6 per-row accounting invariant.

Invariant: C1 + C2 + N1 + N2 + N3 + N4 + N5 + N6 + N7 + N8 + R == generated

Reads a metrics CSV and reports PASS/FAIL for every row. Exits non-zero if any
row violates the invariant or if required columns are missing. Uses only the
Python standard library.
"""

import argparse
import csv
import sys
from pathlib import Path

OUTCOME_COLUMNS = ["C1", "C2", "N1", "N2", "N3", "N4", "N5", "N6", "N7", "N8", "R"]
REQUIRED_COLUMNS = OUTCOME_COLUMNS + ["generated"]


def parse_int(value, column, row_number):
    try:
        return int(value)
    except (TypeError, ValueError) as exc:
        raise ValueError(
            f"Row {row_number}: column '{column}' has non-integer value {value!r}"
        ) from exc


def verify_csv(csv_path: Path) -> bool:
    with csv_path.open(newline="") as handle:
        reader = csv.DictReader(handle)
        if reader.fieldnames is None:
            print(f"FAIL: {csv_path}: empty file or missing header")
            return False

        missing = [col for col in REQUIRED_COLUMNS if col not in reader.fieldnames]
        if missing:
            print(f"FAIL: {csv_path}: missing required columns: {sorted(missing)}")
            return False

        all_passed = True
        for row_number, row in enumerate(reader, start=2):
            values = {
                col: parse_int(row[col], col, row_number) for col in OUTCOME_COLUMNS
            }
            generated = parse_int(row["generated"], "generated", row_number)
            total = sum(values.values())
            status = "PASS" if total == generated else "FAIL"
            if status == "FAIL":
                all_passed = False
            detail = " + ".join(f"{col}={values[col]}" for col in OUTCOME_COLUMNS)
            print(
                f"{status}: row {row_number}: {detail} = {total} "
                f"(generated={generated})"
            )

    return all_passed


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Verify C1+C2+N1..N8+R == generated for each CSV row."
    )
    parser.add_argument("csv", type=Path, help="Path to the metrics CSV file")
    args = parser.parse_args()

    if not args.csv.is_file():
        print(f"FAIL: {args.csv}: not a file")
        return 1

    ok = verify_csv(args.csv)
    print("ALL ROWS PASS" if ok else "INVARIANT VIOLATED")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
