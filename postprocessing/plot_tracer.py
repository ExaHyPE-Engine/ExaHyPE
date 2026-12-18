# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import argparse
import csv
import sys


def PlotTracer(argv=None):
    """!

    Plots one variable of one tracer over time.

    The input is a CSV database the ExaHyPE 2 tracers write.

    @param argv Argument list to parse. Defaults to sys.argv[1:].
    """
    import matplotlib.pyplot as plt

    parser = argparse.ArgumentParser(
        description="Plots one variable of one tracer over time from a tracer CSV database."
    )
    parser.add_argument(
        "--f",
        dest="file_name",
        required=True,
        help="Tracer CSV file, with or without the suffix .csv",
    )
    parser.add_argument(
        "--v", dest="v", type=int, required=True, help="Index of the variable to plot"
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
        "--x", type=float, help="x position of the tracer (default: any)"
    )
    parser.add_argument(
        "--y", type=float, help="y position of the tracer (default: any)"
    )
    parser.add_argument(
        "--z", type=float, help="z position of the tracer (default: any)"
    )
    parser.add_argument(
        "--o", help="Output file, an interactive window if omitted (default: window)"
    )
    args = parser.parse_args(argv)

    var_name = "Value" if args.variable_name is None else args.variable_name

    # The file name may lack the .csv extension.
    candidates = [args.file_name, args.file_name + ".csv"]
    csvData = None
    for candidate in candidates:
        try:
            with open(candidate, "r") as inputFile:
                csvData = list(csv.reader(inputFile, delimiter=","))
            break
        except FileNotFoundError:
            continue
    if csvData is None:
        raise SystemExit(
            "None of {} exists, please check the file location".format(
                " or ".join(candidates)
            )
        )
    if not csvData:
        raise SystemExit("{} is empty".format(args.file_name))

    header = csvData[0]
    timeIndex = header.index(" t")
    dataIndex = header.index(" data(0)") + args.v
    firstNumberIndex = header.index("number(0)")
    secondNumberIndex = header.index(" number(1)")
    positionIndexes = [header.index(" x(0)"), header.index(" x(1)")]
    if " x(2)" in header:
        positionIndexes.append(header.index(" x(2)"))

    if args.z is not None and len(positionIndexes) < 3:
        raise SystemExit(
            'Command line argument "--z" expects three-dimensional data in {}.'.format(
                args.file_name
            )
        )

    csvData = [row for row in csvData[1:] if row]

    def position_check(a):
        value = True
        if args.t_min is not None:
            value = value and float(a[timeIndex]) >= args.t_min
        if args.t_max is not None:
            value = value and float(a[timeIndex]) <= args.t_max
        if args.x is not None:
            value = value and float(a[positionIndexes[0]]) == args.x
        if args.y is not None:
            value = value and float(a[positionIndexes[1]]) == args.y
        if args.z is not None:
            value = value and float(a[positionIndexes[2]]) == args.z
        return value

    csvData = [data for data in csvData if position_check(data)]

    # The pair number(0), number(1) identifies a tracer.
    checkFirstIndexLength = set([data[firstNumberIndex] for data in csvData])
    checksecondIndexLength = set([data[secondNumberIndex] for data in csvData])

    if len(checkFirstIndexLength) == 0:
        raise Exception(
            "Specification was valid for none of the tracers, please check that a tracer exists at the specified position"
        )
    elif len(checkFirstIndexLength) > 1 or len(checksecondIndexLength) > 1:
        raise Exception(
            "Specification was valid for more than one tracer, please clarify which you want through use of positions x, y and z"
        )

    dt = []
    y = []

    for row in csvData:
        dt.append(float(row[timeIndex]))
        y.append(float(row[dataIndex]))

    dt, y = zip(*sorted(zip(dt, y)))

    plt.plot(
        dt,
        y,
        color="b",
        linestyle="dashed",
        marker="o",
        label=var_name + " as a function of time",
    )

    plt.xticks(rotation=25)
    plt.xlabel("t")
    plt.ylabel(var_name)
    plt.title(var_name + " as a function of time", fontsize=20)
    plt.grid()
    plt.legend()

    if args.o is not None:
        plt.savefig(args.o)
    else:
        plt.show()


if __name__ == "__main__":
    PlotTracer(sys.argv[1:])
