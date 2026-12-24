#!/usr/bin/env python3
"""Verify the Phase 6 per-row accounting invariant.

Invariant: C1 + C2 + N1 + N2 + N3 + N4 + N5 + N6 + N7 + N8 + R == generated

Reads a metrics CSV and reports PASS/FAIL for every row. Exits non-zero if any
row violates the invariant, if required columns are missing, or if a row
contains a non-integer or missing value. Uses only the Python standard library.
A leading UTF-8 BOM is tolerated.

This is intentionally lightweight: no third-party dependencies, one pass over
the file, and no tracebacks on expected input problems.
"""

import argparse
import csv
import sys
from pathlib import Path

OUTCOME_COLUMNS = ["C1", "C2", "N1", "N2", "N3", "N4", "N5", "N6", "N7", "N8", "R"]
REQUIRED_COLUMNS = OUTCOME_COLUMNS + ["generated"]


class VerificationError(Exception):
    """Recoverable verification problem; reported as FAIL instead of a traceback."""


def parse_int(value, column, row_number):
    """Parse a single integer cell, reporting missing/non-integer cells cleanly."""
    if value is None:
        raise VerificationError(
            f"Row {row_number}: column '{column}' is missing"
        )
    text = str(value).strip()
    if text == "":
        raise VerificationError(
            f"Row {row_number}: column '{column}' is empty"
        )
    try:
        return int(text)
    except ValueError as exc:
        raise VerificationError(
            f"Row {row_number}: column '{column}' has non-integer value {value!r}"
        ) from exc


def verify_csv(csv_path: Path) -> bool:
    try:
        # utf-8-sig transparently strips a leading UTF-8 BOM so a BOM'd first
        # header cell (e.g. \ufeffgenerated) is not mistaken for a missing column.
        handle = csv_path.open(newline="", encoding="utf-8-sig")
    except OSError as exc:
        print(f"FAIL: {csv_path}: cannot read file: {exc}")
        return False

    with handle:
        reader = csv.DictReader(handle)
        fieldnames = reader.fieldnames
        if fieldnames is None:
            print(f"FAIL: {csv_path}: empty file or missing header")
            return False

        # Map a normalized header name (whitespace stripped) back to the exact
        # DictReader key so rows can be fetched by canonical column names even
        # when the header has surrounding whitespace.
        key_by_name = {}
        for name in fieldnames:
            key_by_name[(name or "").strip()] = name

        missing = [
            col for col in REQUIRED_COLUMNS if col not in key_by_name
        ]
        if missing:
            print(
                f"FAIL: {csv_path}: missing required columns: {sorted(missing)}"
            )
            return False

        all_passed = True
        any_rows = False
        for row_number, row in enumerate(reader, start=2):
            any_rows = True
            try:
                values = {
                    col: parse_int(row.get(key_by_name[col]), col, row_number)
                    for col in OUTCOME_COLUMNS
                }
                generated = parse_int(
                    row.get(key_by_name["generated"]), "generated", row_number
                )
            except VerificationError as exc:
                print(f"FAIL: {csv_path}: {exc}")
                all_passed = False
                continue

            total = sum(values.values())
            status = "PASS" if total == generated else "FAIL"
            if status == "FAIL":
                all_passed = False
            detail = " + ".join(f"{col}={values[col]}" for col in OUTCOME_COLUMNS)
            print(
                f"{status}: row {row_number}: {detail} = {total} "
                f"(generated={generated})"
            )

        if not any_rows:
            print(f"FAIL: {csv_path}: header present but no data rows")
            return False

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
