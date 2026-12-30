# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
from __future__ import annotations

import argparse
import csv
import math
import sys

COLUMNS = ("t", "l1-error", "l2-error", "linf-error")
DEFAULT_COLUMN = "linf-error"


def parse_threshold(value: str) -> float:
    threshold = float(value)
    if math.isnan(threshold) or threshold < 0.0:
        raise argparse.ArgumentTypeError(
            f"Terminated because the value is {threshold}. Pass a non-negative threshold"
        )
    return threshold


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Checks an error-norm database against a threshold"
    )
    parser.add_argument("database", help="CSV file that an error measurement writes")
    parser.add_argument(
        "threshold", type=parse_threshold, help="Maximum admissible value"
    )
    parser.add_argument(
        "--column",
        default=DEFAULT_COLUMN,
        help=f"Norm to check (default: {DEFAULT_COLUMN})",
    )
    return parser


def read_error_norms(path: str) -> tuple[list[str], list[list[str]]]:
    with open(path, encoding="utf-8", newline="") as database:
        rows = list(csv.reader(database, skipinitialspace=True))
    return (rows[0], rows[1:]) if rows else ([], [])


def worst_measurement(
    header: list[str], rows: list[list[str]], column: str
) -> tuple[float, float]:
    index = header.index(column)
    measurements = [(float(row[0]), float(row[index])) for row in rows]
    # Ranks NaN above every number, because a plain maximum could hide a diverged run.
    return max(
        measurements,
        key=lambda measurement: (math.isnan(measurement[1]), measurement[1]),
    )


def main() -> None:
    args = build_parser().parse_args()

    try:
        header, rows = read_error_norms(args.database)
    except OSError as error:
        print(
            f"Terminated because the file '{args.database}' cannot be opened ({error})"
        )
        sys.exit(2)
    if not rows:
        print(
            f"Terminated because the file '{args.database}' contains 0 data rows. "
            "Add at least one data row to it"
        )
        sys.exit(2)
    if args.column not in header:
        print(
            f"Terminated because the value of --column is '{args.column}'. "
            f"Pass one of the columns {', '.join(header)} of the file '{args.database}'"
        )
        sys.exit(2)

    try:
        time_stamp, worst = worst_measurement(header, rows, args.column)
    except IndexError:
        print(
            f"Terminated because the rows of the file '{args.database}' differ in length"
        )
        sys.exit(2)
    except ValueError as error:
        print(
            f"Terminated because the file '{args.database}' contains a value that is not a "
            f"number ({error})"
        )
        sys.exit(2)
    print(
        f"{args.database}: Worst {args.column} {worst:e} at t={time_stamp:e}, "
        f"threshold {args.threshold:e}"
    )
    if not worst <= args.threshold:
        print(f"Exceeded the threshold of the {args.column}")
        sys.exit(1)


if __name__ == "__main__":
    main()
