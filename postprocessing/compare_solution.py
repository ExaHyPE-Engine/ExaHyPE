# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
from __future__ import annotations

import argparse
import math
import sys

import numpy as np

from scipy.spatial import cKDTree

try:
    from postprocessing.solution_io import MeshSnapshot
    from postprocessing.solution_io import SolutionSource
except ImportError:
    # Removing this import would break a run of the script from its own directory.
    from solution_io import MeshSnapshot
    from solution_io import SolutionSource


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Compares two solution outputs (any plotter format) and reports the first mismatch"
    )
    parser.add_argument(
        "left",
        help="First solution: Solver name (searched below the working directory), index or snapshot file, or output directory",
    )
    parser.add_argument(
        "right",
        help="Second solution: Solver name (searched below the working directory), index or snapshot file, or output directory",
    )
    parser.add_argument(
        "--rtol",
        type=float,
        default=0.0,
        help="Relative tolerance, 0 for an exact match (default: 0)",
    )
    parser.add_argument(
        "--atol",
        type=float,
        default=0.0,
        help="Absolute tolerance, 0 for an exact match (default: 0)",
    )
    parser.add_argument("--field", help="Field to compare (default: all)")
    parser.add_argument(
        "--skip-fields",
        nargs="+",
        default=["Subdomain"],
        help="Fields to ignore, by default the field that depends on the domain decomposition (default: Subdomain)",
    )
    parser.add_argument(
        "--unordered",
        action="store_true",
        help="Matches cells and points by location before the comparison, for outputs whose order differs, such as across formats or runs",
    )
    return parser


def main(argv: list[str] | None = None) -> None:
    args = build_parser().parse_args(argv)
    try:
        left = SolutionSource.locate(args.left)
        right = SolutionSource.locate(args.right)
        print(f"Left  {args.left!r}: {left.describe()}", file=sys.stderr)
        print(f"Right {args.right!r}: {right.describe()}", file=sys.stderr)
        order = "unordered (matched by location)" if args.unordered else "ordered"
        scope = f"field {args.field!r}" if args.field else "all fields"
        print(
            f"Comparing {scope}, {order}, rtol={args.rtol:g} atol={args.atol:g} ...",
            file=sys.stderr,
        )
        mismatch = compare_sources(
            left,
            right,
            rtol=args.rtol,
            atol=args.atol,
            field=args.field,
            unordered=args.unordered,
            skip_fields=args.skip_fields,
        )
    except (OSError, ValueError, KeyError) as error:
        print(f"{error}", file=sys.stderr)
        raise SystemExit(2)

    if mismatch is None:
        print(f'Solutions match: "{args.left}" and "{args.right}"')
        raise SystemExit(0)
    print(f"Found a mismatch: {mismatch}", file=sys.stderr)
    raise SystemExit(1)


def compare_sources(
    left: SolutionSource,
    right: SolutionSource,
    *,
    rtol: float,
    atol: float,
    field: str | None = None,
    unordered: bool = False,
    skip_fields: list[str] | None = None,
) -> str | None:
    if left.number_of_snapshots != right.number_of_snapshots:
        return f"Number of snapshots differs: {left.number_of_snapshots} != {right.number_of_snapshots}"
    for index in range(left.number_of_snapshots):
        message = _compare_time_stamps(
            left.time_stamps[index], right.time_stamps[index], index, rtol, atol
        )
        if message is not None:
            return message
        message = compare_snapshots(
            left.snapshot(index),
            right.snapshot(index),
            index,
            rtol,
            atol,
            field,
            unordered,
            skip_fields,
        )
        if message is not None:
            return message
    return None


def compare_snapshots(
    left: MeshSnapshot,
    right: MeshSnapshot,
    index: int,
    rtol: float,
    atol: float,
    field: str | None,
    unordered: bool,
    skip_fields: list[str] | None = None,
) -> str | None:
    if left.points.shape[1] != right.points.shape[1]:
        return f"Snapshot {index} number of dimensions differs: {left.points.shape[1]} != {right.points.shape[1]}"
    if not unordered and left.points.shape[0] != right.points.shape[0]:
        # Skips this check in an unordered comparison, because two runs may duplicate the vertices
        # on cell boundaries differently and still match.
        return f"Snapshot {index} number of points differs: {left.points.shape[0]} != {right.points.shape[0]}"
    if left.number_of_cells != right.number_of_cells:
        return f"Snapshot {index} number of cells differs: {left.number_of_cells} != {right.number_of_cells}"

    left_fields, right_fields = set(left.variables), set(right.variables)
    if field is not None:
        if field not in left_fields or field not in right_fields:
            return (
                f"Cannot find the field {field!r} in both inputs "
                f"(left: {sorted(left_fields)}, right: {sorted(right_fields)})"
            )
        selected = [field]
    else:
        skipped = set(skip_fields or [])
        left_selected, right_selected = left_fields - skipped, right_fields - skipped
        if left_selected != right_selected:
            return (
                f"Snapshot {index} fields differ: Only in left {sorted(left_selected - right_selected)}, "
                f"only in right {sorted(right_selected - left_selected)}"
            )
        selected = [name for name in left.variables if name in left_selected]

    for name in selected:
        left_values, left_centring = left.field(name)
        right_values, right_centring = right.field(name)
        if left_centring != right_centring:
            return f"Snapshot {index} field {name!r} centring differs: {left_centring} != {right_centring}"
        left_shape = np.atleast_1d(np.asarray(left_values)).shape[1:]
        right_shape = np.atleast_1d(np.asarray(right_values)).shape[1:]
        if left_shape != right_shape:
            return f"Snapshot {index} field {name!r} number of components differs: {left_shape} != {right_shape}"

    if unordered:
        return _compare_unordered(left, right, index, selected, rtol, atol)
    return _compare_ordered(left, right, index, selected, rtol, atol)


def _compare_ordered(
    left: MeshSnapshot,
    right: MeshSnapshot,
    index: int,
    selected: list[str],
    rtol: float,
    atol: float,
) -> str | None:
    message = _compare_array(
        left.points, right.points, f"Snapshot {index} point coordinates", rtol, atol
    )
    if message is not None:
        return message
    message = _compare_cells(left.cells, right.cells, index)
    if message is not None:
        return message
    for name in selected:
        message = _compare_array(
            left.field(name)[0],
            right.field(name)[0],
            f"Snapshot {index} field {name!r}",
            rtol,
            atol,
        )
        if message is not None:
            return message
    return None


def _compare_unordered(
    left: MeshSnapshot,
    right: MeshSnapshot,
    index: int,
    selected: list[str],
    rtol: float,
    atol: float,
) -> str | None:
    left_signatures, left_keys = _cell_signatures(left, selected)
    right_signatures, right_keys = _cell_signatures(right, selected)
    if left_signatures.shape != right_signatures.shape:
        return (
            f"Snapshot {index} cells differ in shape (topology mismatch): "
            f"{left_signatures.shape} != {right_signatures.shape}"
        )

    # Pairs the cells within less than half a cell size, because two distinct cells lie at least
    # one cell size apart and this distance exceeds any storage rounding at every mesh scale.
    geometry_tolerance = 0.45 * min(left_keys[:, -1].min(), right_keys[:, -1].min())
    distances, partners = cKDTree(left_keys).query(right_keys)
    if float(distances.max()) > geometry_tolerance or len(np.unique(partners)) != len(
        partners
    ):
        return (
            f"Snapshot {index} cells cannot be matched by location (topology mismatch)"
        )

    return _compare_array(
        left_signatures[partners],
        right_signatures,
        f"Snapshot {index} cells (geometry and field values, matched by location)",
        rtol,
        atol,
    )


def _cell_signatures(
    snapshot: MeshSnapshot, selected: list[str]
) -> tuple[np.ndarray, np.ndarray]:
    cells = snapshot.cells
    if not isinstance(cells, np.ndarray):
        raise ValueError(
            "Terminated because the cells of the mesh differ in their number of corners. "
            "Compare such meshes without --unordered"
        )
    number_of_cells, nodes_per_cell = cells.shape

    corners = np.asarray(snapshot.points, dtype=float)[cells]
    vertex_parts = [corners]
    cell_parts = []
    for name in selected:
        values, centring = snapshot.field(name)
        values = np.asarray(values, dtype=float)
        if centring == "cell":
            cell_parts.append(values.reshape(number_of_cells, -1))
        else:
            vertex_parts.append(
                values[cells].reshape(number_of_cells, nodes_per_cell, -1)
            )
    vertex_features = np.concatenate(vertex_parts, axis=2)

    # Sorts the vertices by coordinates quantised to half the cell size, so a rotated or reflected
    # connectivity and a different rounding of two writers give the same signature.
    dimensions = np.asarray(snapshot.points, dtype=float).shape[1]
    cell_size = corners.max(axis=1) - corners.min(axis=1)
    quantum = 0.5 * np.where(cell_size > 0.0, cell_size, 1.0)[:, None, :]
    quantised = np.round(
        (corners - corners.min(axis=1, keepdims=True)) / quantum
    ).astype(np.int64)
    keys = tuple(quantised[:, :, axis] for axis in range(dimensions - 1, -1, -1))
    order = np.lexsort(keys, axis=1)
    vertex_features = np.take_along_axis(vertex_features, order[:, :, None], axis=1)

    signatures = np.concatenate(
        [vertex_features.reshape(number_of_cells, -1)] + cell_parts, axis=1
    )
    matching_keys = np.column_stack([corners.mean(axis=1), cell_size.max(axis=1)])
    return signatures, matching_keys


def _compare_time_stamps(
    left: float | None, right: float | None, index: int, rtol: float, atol: float
) -> str | None:
    # Skips an empty time stamp and NaN, because they mark an XDMF grid without a time element and
    # a format that derives the time stamp from a file name or a step index.
    left = float("nan") if left is None else left
    right = float("nan") if right is None else right
    if math.isnan(left) or math.isnan(right):
        return None
    if not math.isclose(left, right, rel_tol=rtol, abs_tol=atol):
        return f"Snapshot {index} time stamp differs: {left} != {right}"
    return None


def _compare_array(left, right, label: str, rtol: float, atol: float) -> str | None:
    left = np.asarray(left, dtype=float)
    right = np.asarray(right, dtype=float)
    if left.shape != right.shape:
        return f"{label} shape differs: {left.shape} != {right.shape}"
    if left.size == 0 or np.array_equal(left, right):
        return None
    close = np.isclose(left, right, rtol=rtol, atol=atol, equal_nan=True)
    if close.all():
        return None
    position = tuple(int(value) for value in np.argwhere(~close)[0])
    return (
        f"{label} differs at index {position}: {float(left[position])!r} != {float(right[position])!r} "
        f"(rtol={rtol:g}, atol={atol:g})"
    )


def _compare_cells(left_cells, right_cells, index: int) -> str | None:
    left_array = isinstance(left_cells, np.ndarray)
    right_array = isinstance(right_cells, np.ndarray)
    if left_array and right_array:
        if left_cells.shape != right_cells.shape:
            return f"Snapshot {index} connectivity shape differs: {left_cells.shape} != {right_cells.shape}"
        if not np.array_equal(left_cells, right_cells):
            cell = int(np.argwhere(np.any(left_cells != right_cells, axis=1))[0][0])
            return f"Snapshot {index} connectivity differs at cell {cell}"
        return None
    for cell, (left_nodes, right_nodes) in enumerate(
        zip(left_cells, right_cells, strict=True)
    ):
        if not np.array_equal(np.asarray(left_nodes), np.asarray(right_nodes)):
            return f"Snapshot {index} connectivity differs at cell {cell}"
    return None


if __name__ == "__main__":
    main()
