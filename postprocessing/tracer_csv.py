# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import csv


def read_rows(file_name):
    candidates = [file_name, file_name + ".csv"]
    for candidate in candidates:
        try:
            with open(candidate) as input_file:
                rows = list(csv.reader(input_file, delimiter=","))
            break
        except FileNotFoundError:
            continue
    else:
        raise SystemExit(
            f"Terminated because the file '{file_name}' cannot be found with or without the "
            "suffix .csv"
        )
    if not rows:
        raise SystemExit(
            f"Terminated because the file '{file_name}' is empty. "
            "Pass a tracer file with a header line"
        )
    return rows[0], [row for row in rows[1:] if row]


def position_columns(header, file_name, z):
    columns = [header.index(" x(0)"), header.index(" x(1)")]
    if " x(2)" in header:
        columns.append(header.index(" x(2)"))
    if z is not None and len(columns) < 3:
        raise SystemExit(
            f"Terminated because the file '{file_name}' contains 2D data. "
            "Pass --z only with 3D data"
        )
    return columns


def time_series(header, rows, value_column):
    # Checks both numbers, because the pair number(0), number(1) identifies a tracer.
    first_numbers = {row[header.index("number(0)")] for row in rows}
    second_numbers = {row[header.index(" number(1)")] for row in rows}
    if not first_numbers:
        raise SystemExit(
            "Terminated because the selection matches 0 tracers. "
            "Select one tracer with --x, --y and --z"
        )
    if len(first_numbers) > 1 or len(second_numbers) > 1:
        raise SystemExit(
            "Terminated because the selection matches several tracers. "
            "Select one tracer with --x, --y and --z"
        )
    time_column = header.index(" t")
    return zip(
        *sorted((float(row[time_column]), float(row[value_column])) for row in rows)
    )
