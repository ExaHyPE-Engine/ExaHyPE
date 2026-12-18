# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
from __future__ import annotations

import argparse

from pathlib import Path

import matplotlib
import numpy as np

matplotlib.use("Agg", force=True)
import matplotlib.pyplot as plt  # noqa: E402

from matplotlib.collections import PolyCollection  # noqa: E402
from matplotlib.patches import Patch  # noqa: E402

try:
    from postprocessing.solution_io import MeshSnapshot
    from postprocessing.solution_io import SolutionSource
except ImportError:
    from solution_io import MeshSnapshot
    from solution_io import SolutionSource

LABEL_FIELD = "Subdomain"
CURVE_INDEX_FIELD = "CurveIndex"
REQUIRED_FIELDS = (LABEL_FIELD, CURVE_INDEX_FIELD)
# The cells show their subdomain colour at this opacity and the curve stays readable on top.
CELL_OPACITY = 0.5
# The legend lists every subdomain up to this number of subdomains.
LARGEST_LEGEND = 12


def cell_polygons(snapshot: MeshSnapshot) -> np.ndarray:
    """Returns the first four corners of every cell of a 2D snapshot, one row of four points per cell."""
    if snapshot.points.shape[1] != 2:
        raise ValueError(
            f"Terminated because the snapshot is {snapshot.points.shape[1]}D. "
            "Pass a 2D snapshot."
        )
    cells = np.asarray(snapshot.cells)
    if cells.ndim != 2 or cells.shape[1] < 4:
        raise ValueError(
            "Terminated because the mesh contains cells with fewer than four corners or cells of "
            "several types. Pass a mesh whose cells have four corners or more."
        )
    return snapshot.points[cells[:, :4]]


def patch_centres_along_curve(
    snapshot: MeshSnapshot, polygons: np.ndarray
) -> np.ndarray:
    """Returns the centre of every patch in the order the curve visits the patches."""
    indices = np.asarray(snapshot.cell_data[CURVE_INDEX_FIELD]).reshape(
        len(polygons), -1
    )[:, 0]
    _, membership = np.unique(indices, return_inverse=True)
    membership = membership.reshape(-1)
    cells_per_patch = np.bincount(membership)
    centres = polygons.mean(axis=1)
    return np.column_stack(
        [
            np.bincount(membership, weights=centres[:, axis]) / cells_per_patch
            for axis in range(centres.shape[1])
        ]
    )


def patch_boxes(
    snapshot: MeshSnapshot, polygons: np.ndarray
) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    """Returns the lower corner and the size of every patch and the first cell of every patch."""
    indices = np.asarray(snapshot.cell_data[CURVE_INDEX_FIELD]).reshape(
        len(polygons), -1
    )[:, 0]
    _, first_cells, membership = np.unique(
        indices, return_index=True, return_inverse=True
    )
    membership = membership.reshape(-1)
    patches = len(first_cells)
    cell_low = polygons.min(axis=1)
    cell_size = polygons.max(axis=1) - cell_low
    low = np.full((patches, 2), np.inf)
    high = np.full((patches, 2), -np.inf)
    np.minimum.at(low, membership, cell_low)
    np.maximum.at(high, membership, cell_low + cell_size)
    size = high - low
    cells_per_axis = np.rint(np.sqrt(np.bincount(membership))).astype(int)
    # The first cell along x starts at the lower corner of its patch.
    first_width = np.full(patches, np.inf)
    starts_patch = np.isclose(
        cell_low[:, 0], low[membership, 0], rtol=0.0, atol=1.0e-9 * size[membership, 0]
    )
    np.minimum.at(first_width, membership[starts_patch], cell_size[starts_patch, 0])
    for cells in np.unique(cells_per_axis):
        if cells < 3:
            continue
        nodes, _ = np.polynomial.legendre.leggauss(cells + 1)
        nodes = 0.5 * (nodes + 1.0)
        span = nodes[-1] - nodes[0]
        selected = (cells_per_axis == cells) & np.isclose(
            first_width / size[:, 0], (nodes[1] - nodes[0]) / span, atol=1.0e-6
        )
        low[selected] -= nodes[0] * size[selected] / span
        size[selected] /= span
    return low, size, first_cells


def label_colours(labels: np.ndarray) -> np.ndarray:
    """Returns one colour per cell from a categorical colour map over the label values."""
    values = labels.astype(int)
    number_of_labels = int(values.max()) + 1 if len(values) else 1
    colormap = matplotlib.colormaps["tab20" if number_of_labels > 10 else "tab10"]
    return colormap((values % colormap.N) / colormap.N)


def render_curve(
    snapshot: MeshSnapshot, title: str, output: Path, dpi: int = 300
) -> dict:
    """Draws the patches coloured by subdomain and joins the patch centres along the curve."""
    polygons = cell_polygons(snapshot)
    if len(polygons) == 0:
        raise ValueError(
            "Terminated because the snapshot contains 0 cells. "
            "Pass a snapshot with at least one cell."
        )
    centres = patch_centres_along_curve(snapshot, polygons)
    labels = np.asarray(snapshot.cell_data[LABEL_FIELD]).reshape(len(polygons), -1)[
        :, 0
    ]
    distinct_labels, first_cells = np.unique(labels, return_index=True)
    subdomains = len(distinct_labels)
    colours = label_colours(labels)
    colours[:, 3] = CELL_OPACITY
    low, size, first_cells_of_patches = patch_boxes(snapshot, polygons)
    corners = np.array([[0.0, 0.0], [1.0, 0.0], [1.0, 1.0], [0.0, 1.0]])
    figure, axes = plt.subplots(figsize=(7, 7.6))
    axes.add_collection(
        PolyCollection(
            low[:, None, :] + corners[None, :, :] * size[:, None, :],
            facecolors=colours[first_cells_of_patches],
            edgecolors="white",
            linewidths=0.4,
        )
    )
    axes.plot(
        centres[:, 0],
        centres[:, 1],
        color="black",
        linewidth=0.9,
        solid_joinstyle="round",
    )
    # A circle marks the first patch of the curve and a square the last one.
    axes.scatter(*centres[0], color="black", marker="o", s=24, zorder=3)
    axes.scatter(*centres[-1], color="black", marker="s", s=24, zorder=3)
    axes.set_xlim(low[:, 0].min(), (low[:, 0] + size[:, 0]).max())
    axes.set_ylim(low[:, 1].min(), (low[:, 1] + size[:, 1]).max())
    axes.set_aspect("equal")
    axes.set_xlabel("x")
    axes.set_ylabel("y")
    if subdomains <= LARGEST_LEGEND:
        axes.legend(
            handles=[
                Patch(color=colours[cell], label=f"Rank {int(label)}")
                for label, cell in zip(distinct_labels, first_cells)
            ],
            loc="upper left",
            bbox_to_anchor=(1.02, 1.0),
            frameon=False,
        )
    time = "" if snapshot.time is None else f", t={snapshot.time:.3g}"
    axes.set_title(
        f"{title}\n{subdomains} Subdomains, {len(centres)} Patches, {len(polygons)} Cells{time}"
    )
    figure.savefig(output, dpi=dpi, bbox_inches="tight")
    plt.close(figure)
    return {
        "output": Path(output),
        "subdomains": subdomains,
        "patches": len(centres),
        "cells": len(polygons),
    }


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Renders the domain decomposition of a 2D snapshot along the space-filling curve."
    )
    parser.add_argument(
        "input",
        help="Solver name (searched below the working directory), index or snapshot file, or output directory",
    )
    parser.add_argument(
        "--step", type=int, default=-1, help="Snapshot index (default: last)"
    )
    parser.add_argument(
        "--output-dir", default=".", help="Output directory of the image (default: .)"
    )
    parser.add_argument(
        "--dpi", type=int, default=300, help="DPI of raster outputs (default: 300)"
    )
    return parser


def main(argv: list[str] | None = None) -> int:
    arguments = build_parser().parse_args(argv)
    source = SolutionSource.locate(arguments.input)
    step = arguments.step if arguments.step >= 0 else source.count - 1
    snapshot = source.load(step)
    missing = [field for field in REQUIRED_FIELDS if field not in snapshot.cell_data]
    if missing:
        raise SystemExit(
            f"Terminated because the cell fields {', '.join(missing)} cannot be found in "
            f"{source.describe()}. The snapshot contains the cell fields "
            f"{', '.join(sorted(snapshot.cell_data))}."
        )
    output_dir = Path(arguments.output_dir)
    output_dir.mkdir(parents=True, exist_ok=True)
    output = output_dir / f"{source.name}-{step:04d}-decomposition.png"
    summary = render_curve(snapshot, source.name, output, arguments.dpi)
    print(
        f"{summary['output']}: {summary['subdomains']} subdomains, "
        f"{summary['patches']} patches, {summary['cells']} cells"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
