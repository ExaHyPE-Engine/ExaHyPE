# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import argparse
import glob
import re
import statistics

from pathlib import Path
from typing import NamedTuple

import matplotlib

matplotlib.use("Agg")

import matplotlib.pyplot as plt

from matplotlib.lines import Line2D
from matplotlib.ticker import FixedLocator
from matplotlib.ticker import LogFormatterSciNotation
from matplotlib.ticker import LogLocator
from matplotlib.ticker import NullFormatter
from matplotlib.ticker import NullLocator

DEFAULT_DPI = 330
NUMBER = r"([0-9.]+(?:[eE][-+]?[0-9]+)?)"
NODES = re.compile(r"([0-9]+) Ranks? on ([0-9]+) Nodes?")
THREADS = re.compile(r"OpenMP\s+([0-9]+) Threads?")
COMMUNICATION_THREAD = re.compile(r"Communication Thread\s+(On|Off)")
DIMENSIONS = re.compile(r"Dimensions\s+([0-9]+)")
CELLS = re.compile(r"Cells\s+([0-9][0-9,]*)\s")
TIME_PER_STEP = re.compile(r"Average Time Step\s+" + NUMBER + " s")
PERFORMANCE = re.compile(
    r"Average Performance\s+" + NUMBER + r" Cell/s · " + NUMBER + r" DoF/s"
)
MARKERS = ["o", "s", "^", "D"]
THEMES = {
    "light": {
        "background": "#ffffff",
        "text": "#222222",
        "ticks": "#333333",
        "spine": "#4d4d4d",
        "grid": "#d9d9d9",
        "ideal": "#9a9a9a",
        "series": ["#2f5aa8", "#c0392b", "#1d8c63", "#b8740a"],
    },
    "dark": {
        "background": "#0d1117",
        "text": "#e6e3dc",
        "ticks": "#c9c5bd",
        "spine": "#8c8880",
        "grid": "#3a3b3e",
        "ideal": "#8a8781",
        "series": ["#5d8ee8", "#e0604f", "#2fa77c", "#c08a1e"],
    },
}


class Run(NamedTuple):
    number_of_nodes: int
    dimensions: int
    number_of_cells: int
    time_per_step: float
    degrees_of_freedom_per_second: float
    layout: str = ""


class Series(NamedTuple):
    label: str
    runs: list[Run]


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Plots the strong scaling and the parallel efficiency of ExaHyPE runs from "
        "their logs side by side. Several logs of one number of nodes are repetitions: The plot "
        "takes the median per thread layout and the fastest layout per number of nodes"
    )
    parser.add_argument(
        "logs",
        nargs="*",
        help="Log files or glob patterns of one series, labelled by its grid",
    )
    parser.add_argument(
        "--series",
        nargs="+",
        action="append",
        metavar=("LABEL", "LOG"),
        default=[],
        help='Label and log files or glob patterns of one series, such as "81^3" "level4/*.log". Repeat the option for several series (default: none)',
    )
    parser.add_argument(
        "--top-axis",
        nargs=2,
        metavar=("LABEL", "PER_NODE"),
        help='Label and number per node of a top axis, such as "Number of Cores" 48 (default: none)',
    )
    parser.add_argument(
        "--title",
        default=None,
        help="Title above the two panels, such as the machine (default: none)",
    )
    parser.add_argument(
        "-o",
        "--output",
        default="scaling",
        help="Output path without suffix of the .pdf, .svg and .png files (default: scaling)",
    )
    parser.add_argument(
        "--theme",
        choices=sorted(THEMES),
        default="light",
        help="Colours for a light or a dark page (default: light)",
    )
    parser.add_argument(
        "--dpi",
        type=int,
        default=DEFAULT_DPI,
        help=f"Resolution in dots per inch (default: {DEFAULT_DPI})",
    )
    return parser


def _read_run(text: str) -> Run | None:
    nodes = NODES.search(text)
    dimensions = DIMENSIONS.search(text)
    cells = CELLS.findall(text)
    times = TIME_PER_STEP.findall(text)
    performances = PERFORMANCE.findall(text)
    if None in (nodes, dimensions) or not (cells and times and performances):
        return None
    threads = THREADS.search(text)
    communication_thread = COMMUNICATION_THREAD.search(text)
    ranks_per_node = int(nodes.group(1)) // int(nodes.group(2))
    layout = f"{ranks_per_node} ranks per node"
    if threads is not None:
        layout += f" x {threads.group(1)} threads"
    if communication_thread is not None and communication_thread.group(1) == "On":
        layout += " + communication thread"
    return Run(
        int(nodes.group(2)),
        int(dimensions.group(1)),
        int(cells[-1].replace(",", "")),
        float(times[-1]),
        float(performances[-1][1]),
        layout,
    )


def _read_runs(patterns: list[str]) -> list[Run]:
    paths = []
    for pattern in patterns:
        paths.extend(
            sorted(glob.glob(pattern)) if glob.has_magic(pattern) else [pattern]
        )
    repetitions: dict[tuple[int, str], list[Run]] = {}
    for path in paths:
        try:
            text = Path(path).read_text(encoding="utf-8", errors="replace")
        except OSError as exc:
            raise SystemExit(
                f"Terminated because the file '{path}' cannot be opened ({exc})"
            ) from exc
        run = _read_run(text)
        if run is not None:
            repetitions.setdefault((run.number_of_nodes, run.layout), []).append(run)
    fastest: dict[int, Run] = {}
    for (number_of_nodes, layout), runs in repetitions.items():
        numbers_of_cells = {run.number_of_cells for run in runs}
        if len(numbers_of_cells) > 1:
            raise SystemExit(
                f"Terminated because the runs of a series on {number_of_nodes} nodes have {', '.join(f'{number:,}' for number in sorted(numbers_of_cells))} cells. "
                "Pass logs of one grid per series"
            )
        median = Run(
            number_of_nodes,
            runs[0].dimensions,
            runs[0].number_of_cells,
            statistics.median(run.time_per_step for run in runs),
            statistics.median(run.degrees_of_freedom_per_second for run in runs),
            layout,
        )
        if (
            number_of_nodes not in fastest
            or median.degrees_of_freedom_per_second
            > fastest[number_of_nodes].degrees_of_freedom_per_second
        ):
            fastest[number_of_nodes] = median
    return [fastest[number_of_nodes] for number_of_nodes in sorted(fastest)]


def _parallel_efficiency(runs: list[Run]) -> list[float]:
    reference = runs[0]
    return [
        run.degrees_of_freedom_per_second
        * reference.number_of_nodes
        / (run.number_of_nodes * reference.degrees_of_freedom_per_second)
        for run in runs
    ]


def _grid_label(run: Run) -> str:
    cells_per_axis = round(run.number_of_cells ** (1.0 / run.dimensions))
    if cells_per_axis**run.dimensions == run.number_of_cells:
        return f"${cells_per_axis}^{run.dimensions}$"
    return f"{run.number_of_cells:,} cells"


def _series_label(label: str) -> str:
    if re.fullmatch(r"[0-9]+\^[0-9]+", label):
        return f"${label}$"
    return label


def _style_axis(
    axis,
    numbers_of_nodes: list[int],
    top_axis: tuple[str, float] | None,
    colours: dict,
):
    axis.set_xscale("log", base=2)
    axis.xaxis.set_major_locator(FixedLocator(numbers_of_nodes))
    axis.xaxis.set_minor_locator(NullLocator())
    axis.xaxis.set_major_formatter(lambda value, _position: f"{value:g}")
    axis.set_xlabel("Number of Nodes")
    axis.grid(
        True,
        axis="y",
        which="major",
        color=colours["grid"],
        linestyle="--",
        linewidth=0.8,
    )
    axis.set_axisbelow(True)
    for side in ("top", "right", "left"):
        axis.spines[side].set_visible(False)
    axis.spines["bottom"].set_color(colours["spine"])
    axis.set_facecolor(colours["background"])
    axis.tick_params(axis="y", length=0, colors=colours["ticks"])
    axis.tick_params(axis="x", colors=colours["ticks"])
    if top_axis is None:
        return
    label, per_node = top_axis
    secondary_axis = axis.secondary_xaxis(
        "top",
        functions=(lambda value: value * per_node, lambda value: value / per_node),
    )
    secondary_axis.xaxis.set_major_locator(
        FixedLocator([number * per_node for number in numbers_of_nodes])
    )
    secondary_axis.xaxis.set_minor_locator(NullLocator())
    secondary_axis.xaxis.set_major_formatter(lambda value, _position: f"{value:g}")
    secondary_axis.set_xlabel(label)
    secondary_axis.spines["top"].set_visible(False)
    secondary_axis.tick_params(axis="x", length=0, colors=colours["ticks"])


def _create_figure(
    series: list[Series],
    top_axis: tuple[str, float] | None,
    title: str | None,
    theme: str = "light",
):
    colours = THEMES[theme]
    plt.rcParams.update(
        {
            "font.family": "sans-serif",
            "font.size": 11,
            "axes.labelsize": 12,
            "xtick.labelsize": 10.5,
            "ytick.labelsize": 10.5,
            "legend.fontsize": 11,
            "mathtext.fontset": "dejavusans",
            "axes.labelcolor": colours["text"],
        }
    )
    figure, (throughput_axis, efficiency_axis) = plt.subplots(
        1, 2, figsize=(13.0, 4.6), layout="constrained"
    )
    all_numbers_of_nodes = sorted(
        {run.number_of_nodes for one in series for run in one.runs}
    )
    handles = []
    for index, one in enumerate(series):
        colour = colours["series"][index % len(colours["series"])]
        marker = MARKERS[index % len(MARKERS)]
        numbers_of_nodes = [run.number_of_nodes for run in one.runs]
        throughput = [run.degrees_of_freedom_per_second for run in one.runs]
        style = {
            "color": colour,
            "marker": marker,
            "linewidth": 1.8,
            "markersize": 7,
            "markerfacecolor": colour if index % 2 == 0 else colours["background"],
            "markeredgewidth": 1.5,
        }
        throughput_axis.plot(
            numbers_of_nodes,
            [
                throughput[0] * number / numbers_of_nodes[0]
                for number in numbers_of_nodes
            ],
            color=colours["ideal"],
            linestyle="--",
            linewidth=1.3,
            zorder=1,
        )
        throughput_axis.plot(numbers_of_nodes, throughput, zorder=3, **style)
        efficiency_axis.plot(
            numbers_of_nodes,
            [100.0 * value for value in _parallel_efficiency(one.runs)],
            zorder=3,
            **style,
        )
        handles.append(Line2D([], [], label=_series_label(one.label), **style))
    efficiency_axis.axhline(
        100.0, color=colours["ideal"], linestyle="--", linewidth=1.3, zorder=1
    )
    handles.append(
        Line2D(
            [], [], color=colours["ideal"], linestyle="--", linewidth=1.3, label="Ideal"
        )
    )
    for axis in (throughput_axis, efficiency_axis):
        _style_axis(axis, all_numbers_of_nodes, top_axis, colours)
    throughput_axis.set_yscale("log")
    throughput_axis.yaxis.set_major_locator(LogLocator(subs=(1.0, 2.0, 5.0)))
    throughput_axis.yaxis.set_major_formatter(
        LogFormatterSciNotation(labelOnlyBase=False, minor_thresholds=(100, 100))
    )
    throughput_axis.yaxis.set_minor_locator(NullLocator())
    throughput_axis.yaxis.set_minor_formatter(NullFormatter())
    throughput_axis.set_ylabel("DoF Updates per Second")
    efficiency_axis.set_ylim(0.0, 110.0)
    efficiency_axis.yaxis.set_major_locator(FixedLocator([0, 20, 40, 60, 80, 100]))
    efficiency_axis.yaxis.set_major_formatter(lambda value, _position: f"{value:g} %")
    efficiency_axis.set_ylabel("Parallel Efficiency")
    figure.legend(
        handles=handles,
        loc="outside right center",
        frameon=False,
        handlelength=2.4,
        labelcolor=colours["text"],
    )
    if title is not None:
        figure.suptitle(title, fontsize=13, color=colours["text"])
    figure.set_facecolor(colours["background"])
    return figure


def _save(figure, output: Path, dpi: int) -> None:
    for suffix in (".pdf", ".svg"):
        figure.savefig(output.with_suffix(suffix), facecolor=figure.get_facecolor())
    figure.savefig(
        output.with_suffix(".png"), dpi=dpi, facecolor=figure.get_facecolor()
    )
    print(f"Wrote {output.with_suffix('.pdf')}, .svg and .png")


def main() -> None:
    args = build_parser().parse_args()
    requests = [(entry[0], entry[1:]) for entry in args.series]
    if args.logs:
        requests.insert(0, (None, args.logs))
    if not requests:
        raise SystemExit(
            "Terminated because the command line contains 0 log files. "
            "Pass the logs of at least one series"
        )
    series = []
    for label, patterns in requests:
        if not patterns:
            raise SystemExit(
                f"Terminated because the series {label} has 0 log files. "
                "Pass at least one log for it"
            )
        runs = _read_runs(patterns)
        if not runs:
            raise SystemExit(
                "Terminated because 0 logs of a series report a time per step and a "
                "performance. Pass a log of a complete run"
            )
        series.append(
            Series(label if label is not None else _grid_label(runs[0]), runs)
        )
    for one in series:
        print(one.label)
        for run, efficiency in zip(one.runs, _parallel_efficiency(one.runs)):
            print(
                f"  {run.number_of_nodes:>5} nodes {run.degrees_of_freedom_per_second:12.4e} DoF/s "
                f"{run.time_per_step:10.4f} s per step efficiency {efficiency:6.1%}  "
                f"{run.layout}"
            )
    top_axis = None
    if args.top_axis is not None:
        label, per_node = args.top_axis
        try:
            top_axis = (label, float(per_node))
        except ValueError as exc:
            raise SystemExit(
                f"Terminated because the number per node of --top-axis is '{per_node}'. "
                "Pass a number"
            ) from exc
    _save(
        _create_figure(series, top_axis, args.title, args.theme),
        Path(args.output),
        args.dpi,
    )


if __name__ == "__main__":
    main()
