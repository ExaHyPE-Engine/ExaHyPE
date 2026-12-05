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
    """Returns a non-negative threshold. An infinite threshold admits any finite value."""
    threshold = float(value)
    if math.isnan(threshold) or threshold < 0.0:
        raise argparse.ArgumentTypeError("The threshold has to be non-negative.")
    return threshold


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Checks an error-norm database against a threshold."
    )
    parser.add_argument("database", help="The CSV file an error measurement writes.")
    parser.add_argument(
        "threshold", type=parse_threshold, help="The largest admissible value."
    )
    parser.add_argument(
        "--column",
        default=DEFAULT_COLUMN,
        help=f"Norm to check (default: {DEFAULT_COLUMN}).",
    )
    parser.add_argument(
        "--relative",
        action="store_true",
        help="Divides the norm by the largest norm of the analytical solution.",
    )
    return parser


def read_error_norms(path: str) -> tuple[list[str], list[list[str]]]:
    """Returns the column names and the measurement rows of an error database."""
    with open(path, encoding="utf-8", newline="") as database:
        rows = list(csv.reader(database, skipinitialspace=True))
    return (rows[0], rows[1:]) if rows else ([], [])


def exact_column(column: str) -> str:
    """Returns the column of the analytical solution that matches an error column, for example
    l2-exact:p for l2-error:p."""
    return column.replace("-error", "-exact", 1)


def relative_error(error: float, exact: float) -> float:
    """Returns the error divided by the norm of the analytical solution. The result is infinite
    for a nonzero error of a zero solution."""
    if exact > 0.0:
        return error / exact
    return 0.0 if error == 0.0 else math.inf


def worst_measurement(
    header: list[str], rows: list[list[str]], column: str, relative: bool = False
) -> tuple[float, float]:
    """Returns the time and the value of the row whose column is largest. With relative, the
    function divides the value by the largest norm of the analytical solution over all rows. The
    norm of a single row can be zero before a pulse arrives.

    A norm that is not a number counts as the largest. A diverged run then reports the
    snapshot where it diverged.
    """
    index = header.index(column)
    measurements = [(float(row[0]), float(row[index])) for row in rows]
    time, worst = max(
        measurements,
        key=lambda measurement: (math.isnan(measurement[1]), measurement[1]),
    )
    if relative:
        exact = header.index(exact_column(column))
        largest = max(
            (float(row[exact]) for row in rows),
            key=lambda value: (math.isnan(value), value),
        )
        worst = relative_error(worst, largest)
    return time, worst


def main() -> None:
    args = build_parser().parse_args()

    try:
        header, rows = read_error_norms(args.database)
    except OSError as error:
        print(f"Cannot read {args.database}: {error}")
        sys.exit(2)
    if not rows:
        print(f"The database {args.database} must contain a measurement.")
        sys.exit(2)
    columns = [args.column] + ([exact_column(args.column)] if args.relative else [])
    for column in columns:
        if column not in header:
            message = f"The column {column} must be one of the columns {', '.join(header)} of {args.database}."
            print(message)
            sys.exit(2)

    try:
        time, worst = worst_measurement(header, rows, args.column, args.relative)
    except IndexError:
        print(f"{args.database} has a row with a missing field.")
        sys.exit(2)
    except ValueError as error:
        print(f"Cannot read {args.database}: {error}")
        sys.exit(2)
    name = ("relative " if args.relative else "") + args.column
    report = f"{args.database}: Worst {name} {worst:e} at t={time:e}, threshold {args.threshold:e}"
    print(report)
    if not worst <= args.threshold:
        print(f"The {name} does not stay within the threshold.")
        sys.exit(1)


if __name__ == "__main__":
    main()
