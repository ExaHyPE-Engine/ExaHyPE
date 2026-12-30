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
    # Removing this import would break a run of the script from its own directory.
    from solution_io import MeshSnapshot
    from solution_io import SolutionSource

LABEL_FIELD = "Subdomain"
CURVE_INDEX_FIELD = "CurveIndex"
REQUIRED_FIELDS = (LABEL_FIELD, CURVE_INDEX_FIELD)
CELL_OPACITY = 0.5
MAX_LEGEND_ENTRIES = 12


def mesh_cell_polygons(snapshot: MeshSnapshot) -> np.ndarray:
    if snapshot.points.shape[1] != 2:
        raise ValueError(
            f"Terminated because the snapshot is {snapshot.points.shape[1]}D. "
            "Pass a 2D snapshot"
        )
    mesh_cells = np.asarray(snapshot.cells)
    if mesh_cells.ndim != 2 or mesh_cells.shape[1] < 4:
        raise ValueError(
            "Terminated because the mesh contains cells with fewer than four corners or cells of "
            "several types. Pass a mesh whose cells have four corners or more"
        )
    return snapshot.points[mesh_cells[:, :4]]


def cell_centres_along_curve(
    snapshot: MeshSnapshot, polygons: np.ndarray
) -> np.ndarray:
    indices = np.asarray(snapshot.cell_data[CURVE_INDEX_FIELD]).reshape(
        len(polygons), -1
    )[:, 0]
    _, membership = np.unique(indices, return_inverse=True)
    membership = membership.reshape(-1)
    mesh_cells_per_cell = np.bincount(membership)
    centres = polygons.mean(axis=1)
    return np.column_stack(
        [
            np.bincount(membership, weights=centres[:, axis]) / mesh_cells_per_cell
            for axis in range(centres.shape[1])
        ]
    )


def cell_boxes(
    snapshot: MeshSnapshot, polygons: np.ndarray
) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    indices = np.asarray(snapshot.cell_data[CURVE_INDEX_FIELD]).reshape(
        len(polygons), -1
    )[:, 0]
    _, first_mesh_cells, membership = np.unique(
        indices, return_index=True, return_inverse=True
    )
    membership = membership.reshape(-1)
    number_of_cells = len(first_mesh_cells)
    mesh_cell_low = polygons.min(axis=1)
    mesh_cell_size = polygons.max(axis=1) - mesh_cell_low
    low = np.full((number_of_cells, 2), np.inf)
    high = np.full((number_of_cells, 2), -np.inf)
    np.minimum.at(low, membership, mesh_cell_low)
    np.maximum.at(high, membership, mesh_cell_low + mesh_cell_size)
    size = high - low
    mesh_cells_per_axis_of_cell = np.rint(np.sqrt(np.bincount(membership))).astype(int)
    first_mesh_cell_size = np.full(number_of_cells, np.inf)
    starts_cell = np.isclose(
        mesh_cell_low[:, 0],
        low[membership, 0],
        rtol=0.0,
        atol=1.0e-9 * size[membership, 0],
    )
    np.minimum.at(
        first_mesh_cell_size, membership[starts_cell], mesh_cell_size[starts_cell, 0]
    )
    for mesh_cells_per_axis in np.unique(mesh_cells_per_axis_of_cell):
        if mesh_cells_per_axis < 3:
            continue
        nodes, _ = np.polynomial.legendre.leggauss(mesh_cells_per_axis + 1)
        nodes = 0.5 * (nodes + 1.0)
        span = nodes[-1] - nodes[0]
        selected = (mesh_cells_per_axis_of_cell == mesh_cells_per_axis) & np.isclose(
            first_mesh_cell_size / size[:, 0], (nodes[1] - nodes[0]) / span, atol=1.0e-6
        )
        low[selected] -= nodes[0] * size[selected] / span
        size[selected] /= span
    return low, size, first_mesh_cells


def label_colours(labels: np.ndarray) -> np.ndarray:
    values = labels.astype(int)
    number_of_labels = int(values.max()) + 1 if len(values) else 1
    colormap = matplotlib.colormaps["tab20" if number_of_labels > 10 else "tab10"]
    return colormap((values % colormap.N) / colormap.N)


def render_curve(
    snapshot: MeshSnapshot, title: str, output: Path, dpi: int = 300
) -> dict:
    polygons = mesh_cell_polygons(snapshot)
    if len(polygons) == 0:
        raise ValueError(
            "Terminated because the snapshot contains 0 cells. "
            "Pass a snapshot with at least one cell"
        )
    centres = cell_centres_along_curve(snapshot, polygons)
    labels = np.asarray(snapshot.cell_data[LABEL_FIELD]).reshape(len(polygons), -1)[
        :, 0
    ]
    distinct_labels, first_mesh_cells_of_labels = np.unique(labels, return_index=True)
    number_of_subdomains = len(distinct_labels)
    colours = label_colours(labels)
    colours[:, 3] = CELL_OPACITY
    low, size, first_mesh_cells = cell_boxes(snapshot, polygons)
    corners = np.array([[0.0, 0.0], [1.0, 0.0], [1.0, 1.0], [0.0, 1.0]])
    figure, axes = plt.subplots(figsize=(7, 7.6))
    axes.add_collection(
        PolyCollection(
            low[:, None, :] + corners[None, :, :] * size[:, None, :],
            facecolors=colours[first_mesh_cells],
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
    axes.scatter(*centres[0], color="black", marker="o", s=24, zorder=3)
    axes.scatter(*centres[-1], color="black", marker="s", s=24, zorder=3)
    axes.set_xlim(low[:, 0].min(), (low[:, 0] + size[:, 0]).max())
    axes.set_ylim(low[:, 1].min(), (low[:, 1] + size[:, 1]).max())
    axes.set_aspect("equal")
    axes.set_xlabel("x")
    axes.set_ylabel("y")
    if number_of_subdomains <= MAX_LEGEND_ENTRIES:
        axes.legend(
            handles=[
                Patch(color=colours[mesh_cell], label=f"Rank {int(label)}")
                for label, mesh_cell in zip(distinct_labels, first_mesh_cells_of_labels)
            ],
            loc="upper left",
            bbox_to_anchor=(1.02, 1.0),
            frameon=False,
        )
    time_note = "" if snapshot.time_stamp is None else f", t={snapshot.time_stamp:.3g}"
    axes.set_title(
        f"{title}\n{number_of_subdomains} Subdomains, {len(centres)} Cells, {len(polygons)} Mesh Cells{time_note}"
    )
    figure.savefig(output, dpi=dpi, bbox_inches="tight")
    plt.close(figure)
    return {
        "output": Path(output),
        "number_of_subdomains": number_of_subdomains,
        "number_of_cells": len(centres),
        "number_of_mesh_cells": len(polygons),
    }


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Renders the domain decomposition of a 2D snapshot along the space-filling curve"
    )
    parser.add_argument(
        "input",
        help="Solver name (searched below the working directory), index or snapshot file, or output directory",
    )
    parser.add_argument(
        "--step",
        type=int,
        default=-1,
        help="Snapshot index to render (default: last)",
    )
    parser.add_argument(
        "--output-dir", default=".", help="Output directory of the image (default: .)"
    )
    parser.add_argument(
        "--dpi",
        type=int,
        default=300,
        help="Resolution in dots per inch (default: 300)",
    )
    return parser


def main(argv: list[str] | None = None) -> int:
    arguments = build_parser().parse_args(argv)
    source = SolutionSource.locate(arguments.input)
    step = arguments.step if arguments.step >= 0 else source.number_of_snapshots - 1
    snapshot = source.load(step)
    missing = [field for field in REQUIRED_FIELDS if field not in snapshot.cell_data]
    if missing:
        raise SystemExit(
            f"Terminated because the cell fields {', '.join(missing)} cannot be found in "
            f"{source.describe()}. The snapshot contains the cell fields "
            f"{', '.join(sorted(snapshot.cell_data))}"
        )
    output_dir = Path(arguments.output_dir)
    output_dir.mkdir(parents=True, exist_ok=True)
    output = output_dir / f"{source.name}-{step:04d}-decomposition.png"
    summary = render_curve(snapshot, source.name, output, arguments.dpi)
    print(
        f"{summary['output']}: {summary['number_of_subdomains']} subdomains, "
        f"{summary['number_of_cells']} cells, {summary['number_of_mesh_cells']} mesh cells"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
