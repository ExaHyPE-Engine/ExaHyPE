# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import argparse
import sys

try:
    from postprocessing import tracer_csv
except ImportError:
    # Removing this import would break a run of the script from its own directory.
    import tracer_csv


def build_parser():
    parser = argparse.ArgumentParser(
        description="Plots one variable of one tracer over time from a tracer CSV database"
    )
    parser.add_argument(
        "--f",
        dest="file_name",
        required=True,
        help="Tracer CSV file, with or without the suffix .csv",
    )
    parser.add_argument(
        "--v", type=int, required=True, help="Index of the variable to plot"
    )
    parser.add_argument(
        "--name",
        dest="variable_name",
        help="Name of the variable in the plot (default: Value)",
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


def main(argv=None):
    args = build_parser().parse_args(argv)

    import matplotlib.pyplot as plt

    variable_name = "Value" if args.variable_name is None else args.variable_name

    header, rows = tracer_csv.read_rows(args.file_name)
    time_column = header.index(" t")
    value_column = header.index(" data(0)") + args.v
    positions = tracer_csv.position_columns(header, args.file_name, args.z)

    def is_selected(row):
        selected = True
        if args.t_min is not None:
            selected = selected and float(row[time_column]) >= args.t_min
        if args.t_max is not None:
            selected = selected and float(row[time_column]) <= args.t_max
        if args.x is not None:
            selected = selected and float(row[positions[0]]) == args.x
        if args.y is not None:
            selected = selected and float(row[positions[1]]) == args.y
        if args.z is not None:
            selected = selected and float(row[positions[2]]) == args.z
        return selected

    time_stamps, values = tracer_csv.time_series(
        header, [row for row in rows if is_selected(row)], value_column
    )

    plt.plot(
        time_stamps,
        values,
        color="b",
        linestyle="dashed",
        marker="o",
        label=f"{variable_name} as a function of time",
    )
    plt.xticks(rotation=25)
    plt.xlabel("t")
    plt.ylabel(variable_name)
    plt.title(f"{variable_name} as a function of time", fontsize=20)
    plt.grid()
    plt.legend()

    if args.o is not None:
        plt.savefig(args.o)
    else:
        plt.show()


if __name__ == "__main__":
    main(sys.argv[1:])
