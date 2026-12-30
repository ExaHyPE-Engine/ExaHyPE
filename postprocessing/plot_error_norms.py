# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import argparse
import shutil

from pathlib import Path

import matplotlib
import numpy as np

matplotlib.use("Agg")

import matplotlib.pyplot as plt

from matplotlib.backend_bases import register_backend
from matplotlib.backends.backend_pgf import FigureCanvasPgf
from matplotlib.backends.backend_pgf import LatexError
from matplotlib.ticker import AutoMinorLocator
from matplotlib.ticker import LogLocator
from matplotlib.ticker import NullFormatter

register_backend("pgf", FigureCanvasPgf)

try:
    from postprocessing.check_error_norms import COLUMNS
    from postprocessing.check_error_norms import read_error_norms
except ImportError:
    # Removing this import would break a run of the script from its own directory.
    from check_error_norms import COLUMNS
    from check_error_norms import read_error_norms

DEFAULT_DPI = 300
SERIES_STYLES = (
    ("l1-error", "L1", "#e64b35"),
    ("l2-error", "L2", "#4dbbd5"),
    ("linf-error", "L_inf", "#00a087"),
)


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description="Plots the error norms of a CSV file")
    parser.add_argument("csv_path", help="Input CSV file")
    parser.add_argument(
        "-o",
        "--output",
        help="Output PNG file, the input path with the suffix .png if omitted (default: auto)",
    )
    parser.add_argument(
        "--pgf",
        action="store_true",
        help="Exports a matching PGF file next to the PNG file",
    )
    parser.add_argument(
        "--dpi",
        type=int,
        default=DEFAULT_DPI,
        help=f"Resolution in dots per inch (default: {DEFAULT_DPI})",
    )
    parser.add_argument(
        "--title",
        help="Plot title, the stem of the input file if omitted (default: auto)",
    )
    parser.add_argument(
        "--no-title",
        action="store_true",
        help="Hides the plot title",
    )
    parser.add_argument(
        "--xlim",
        nargs=2,
        type=float,
        metavar=("XMIN", "XMAX"),
        help="Limits of the x-axis, the range of the data if omitted (default: auto)",
    )
    parser.add_argument(
        "--ylim",
        nargs=2,
        type=float,
        metavar=("YMIN", "YMAX"),
        help="Limits of the y-axis, the range of the data if omitted (default: auto)",
    )
    return parser


def _load_csv(path: Path) -> dict[str, np.ndarray]:
    try:
        header, rows = read_error_norms(str(path))
    except OSError as exc:
        raise SystemExit(
            f"Terminated because the file '{path}' cannot be opened ({exc})"
        ) from exc
    if tuple(header) != COLUMNS:
        raise SystemExit(
            f"Terminated because the file '{path}' starts with the header {tuple(header)}. "
            f"Pass a file with the header {COLUMNS}"
        )

    measurements = [row for row in rows if any(field.strip() for field in row)]
    if not measurements:
        raise SystemExit(
            f"Terminated because the file '{path}' contains 0 data rows. "
            "Add at least one data row to it"
        )
    if any(len(row) != len(COLUMNS) for row in measurements):
        raise SystemExit(
            f"Terminated because the rows of the file '{path}' differ in length"
        )

    try:
        values = np.asarray(measurements, dtype=float)
    except ValueError as exc:
        raise SystemExit(
            f"Terminated because the file '{path}' contains a value that is not a "
            f"number ({exc})"
        ) from exc

    order = np.argsort(values[:, 0], kind="stable")
    return {column: values[order, index] for index, column in enumerate(COLUMNS)}


def _resolve_output_path(csv_path: Path, output: str | None) -> Path:
    if output is None:
        return csv_path.with_suffix(".png")

    output_path = Path(output)
    if output_path.suffix.lower() != ".png":
        output_path = output_path.with_suffix(".png")
    return output_path


def _resolve_title(csv_path: Path, args: argparse.Namespace) -> str | None:
    if args.no_title:
        return None
    if args.title:
        return args.title
    return csv_path.stem


def _positive_series(values: np.ndarray, label: str) -> np.ndarray:
    positive_values = values[values > 0.0]
    if positive_values.size == 0:
        raise SystemExit(
            f"Terminated because every value of the {label} is zero or negative and the "
            "logarithmic axis cannot show it"
        )

    floor = max(np.finfo(float).tiny, positive_values.min() * 0.5)
    return np.where(values > 0.0, values, floor)


def _create_plot(
    data: dict[str, np.ndarray],
    title: str | None,
    xlim: list[float] | None,
    ylim: list[float] | None,
):
    plt.rcParams.update(
        {
            "font.size": 13,
            "axes.labelsize": 15,
            "axes.titlesize": 16,
            "xtick.labelsize": 12,
            "ytick.labelsize": 12,
            "legend.fontsize": 12,
        }
    )
    figure, axis = plt.subplots(figsize=(10.5, 6.3), constrained_layout=True)
    figure.patch.set_facecolor("white")
    axis.set_facecolor("#fbfbfd")

    for column, label, color in SERIES_STYLES:
        axis.plot(
            data["t"],
            _positive_series(data[column], column),
            label=label,
            color=color,
            linewidth=2.6,
            alpha=0.98,
            solid_capstyle="round",
        )

    axis.set_xlabel("Time t")
    axis.set_ylabel("Error norm")
    axis.set_yscale("log")
    axis.margins(x=0.01)
    axis.grid(True, which="major", color="#c9d2e3", linewidth=0.9, alpha=0.8)
    axis.grid(True, which="minor", color="#e5ebf5", linewidth=0.6, alpha=0.8)
    axis.xaxis.set_minor_locator(AutoMinorLocator(2))
    axis.yaxis.set_minor_locator(LogLocator(base=10.0, subs=np.arange(2, 10) * 0.1))
    axis.yaxis.set_minor_formatter(NullFormatter())
    axis.tick_params(axis="both", which="major", direction="out", length=6, width=1.1)
    axis.tick_params(axis="both", which="minor", direction="out", length=3, width=0.8)
    axis.spines["top"].set_visible(False)
    axis.spines["right"].set_visible(False)
    axis.spines["left"].set_linewidth(1.1)
    axis.spines["bottom"].set_linewidth(1.1)
    axis.legend(loc="best", frameon=False, handlelength=2.8)

    if title is not None:
        axis.set_title(title, pad=12)
    if xlim is not None:
        axis.set_xlim(xlim)
    if ylim is not None:
        axis.set_ylim(ylim)

    return figure


def _configure_pgf():
    for tex_system in ("xelatex", "lualatex", "pdflatex"):
        if shutil.which(tex_system):
            matplotlib.rcParams["pgf.texsystem"] = tex_system
            return

    raise SystemExit(
        "Terminated because xelatex, lualatex and pdflatex cannot be found. "
        "Install one of them for the PGF export"
    )


def _write_outputs(
    figure,
    png_path: Path,
    dpi: int,
    write_pgf: bool,
):
    png_path.parent.mkdir(parents=True, exist_ok=True)
    figure.savefig(png_path, dpi=dpi, bbox_inches="tight")
    print(f"Wrote PNG: {png_path.resolve()}")

    if not write_pgf:
        return

    _configure_pgf()
    pgf_path = png_path.with_suffix(".pgf")
    try:
        figure.savefig(pgf_path, bbox_inches="tight")
    except (LatexError, OSError, RuntimeError) as exc:
        raise SystemExit(
            f"Terminated because the file '{pgf_path}' cannot be written ({exc}). "
            "Check the TeX installation"
        ) from exc

    print(f"Wrote PGF: {pgf_path.resolve()}")


def main():
    args = build_parser().parse_args()

    csv_path = Path(args.csv_path)
    if not csv_path.is_file():
        raise SystemExit(f"Terminated because the file '{csv_path}' cannot be found")

    if args.dpi <= 0:
        raise SystemExit(
            f"Terminated because the value of --dpi is {args.dpi}. Pass a positive integer"
        )

    data = _load_csv(csv_path)
    png_path = _resolve_output_path(csv_path, args.output)
    title = _resolve_title(csv_path, args)

    figure = _create_plot(data, title, args.xlim, args.ylim)
    try:
        _write_outputs(figure, png_path, args.dpi, args.pgf)
    finally:
        plt.close(figure)


if __name__ == "__main__":
    main()
