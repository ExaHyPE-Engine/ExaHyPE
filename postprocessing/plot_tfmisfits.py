# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import argparse
import sys
import warnings

import numpy as np

from postprocessing import tracer_csv

POSITION_TOLERANCE = 0.001


def build_parser():
    parser = argparse.ArgumentParser(
        description="Plots the time-frequency misfits of one variable between two tracer CSV "
        "databases"
    )
    parser.add_argument(
        "--f1",
        dest="file_name1",
        required=True,
        help="First tracer CSV file, with or without the suffix .csv",
    )
    parser.add_argument(
        "--f2",
        dest="file_name2",
        required=True,
        help="Second tracer CSV file, with or without the suffix .csv",
    )
    parser.add_argument(
        "--v", dest="v", type=int, required=True, help="Index of the variable to plot"
    )
    parser.add_argument(
        "--tmax",
        dest="t_max",
        type=float,
        help="Latest time to plot, the last time stamp if omitted (default: last)",
    )
    parser.add_argument(
        "--tmin",
        dest="t_min",
        type=float,
        help="Earliest time to plot, the first time stamp if omitted (default: first)",
    )
    parser.add_argument(
        "--x", type=float, help="Tracer position along x (default: any)"
    )
    parser.add_argument(
        "--y", type=float, help="Tracer position along y (default: any)"
    )
    parser.add_argument(
        "--z", type=float, help="Tracer position along z (default: any)"
    )
    parser.add_argument(
        "--o", help="Output file, an interactive window if omitted (default: window)"
    )
    return parser


def read_signal(file_name, args):
    header, rows = tracer_csv.read_rows(file_name)
    time_column = header.index(" t")
    positions = tracer_csv.position_columns(header, file_name, args.z)

    def is_selected(row):
        selected = True
        for axis, position in enumerate((args.x, args.y, args.z)):
            if position is not None:
                selected = (
                    selected
                    and abs(float(row[positions[axis]]) - position) < POSITION_TOLERANCE
                )
        if args.t_min is not None:
            selected = selected and float(row[time_column]) >= args.t_min
        if args.t_max is not None:
            selected = selected and float(row[time_column]) <= args.t_max
        return selected

    times, values = tracer_csv.time_series(
        header,
        [row for row in rows if is_selected(row)],
        header.index(" data(0)") + args.v,
    )
    return np.array(times), np.array(values)


def main(argv=None):
    args = build_parser().parse_args(argv)

    import matplotlib.pyplot as plt

    from obspy.signal.tf_misfit import plot_tf_misfits
    from scipy.interpolate import interp1d

    times1, values1 = read_signal(args.file_name1, args)
    times2, values2 = read_signal(args.file_name2, args)

    # Drops the time stamps of the second file outside those of the first, because the
    # interpolation needs them inside.
    if min(times2) < min(times1) or max(times2) > max(times1):
        warnings.warn(
            f"Detected time stamps of the file '{args.file_name2}' outside the time interval "
            f"of the file '{args.file_name1}'. Ignoring these time stamps",
            UserWarning,
        )
        inside = (times2 >= min(times1)) & (times2 <= max(times1))
        times2, values2 = times2[inside], values2[inside]

    step = times2[1] - times2[0]
    plot_tf_misfits(
        interp1d(times1, values1)(times2),
        values2,
        dt=step,
        fmin=step,
        fmax=times2[-1] - times2[0],
    )

    if args.o is not None:
        plt.savefig(args.o)
    else:
        plt.show()


if __name__ == "__main__":
    main(sys.argv[1:])
