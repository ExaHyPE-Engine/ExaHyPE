# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
from __future__ import annotations

import argparse
import math
import multiprocessing
import os

from concurrent.futures import ProcessPoolExecutor
from concurrent.futures.process import BrokenProcessPool
from io import BytesIO
from pathlib import Path

import matplotlib
import numpy as np

try:
    get_ipython()  # type: ignore[name-defined]
except NameError:
    # Forcing the Agg backend inside an IPython kernel would turn off the inline plots of a notebook.
    matplotlib.use("Agg", force=True)


AXIS_TO_INDEX = {"x": 0, "y": 1, "z": 2}
AXIS_NAMES = ("x", "y", "z")
IMAGE_FORMATS = ("png", "pdf", "svg", "pgf")
HOUSEKEEPING_FIELDS = ("Subdomain", "RefinementLevel", "CurveIndex")
LARGE_MESH = 250_000
IMAGE_RECT = (0.04, 0.06, 0.74, 0.88)
CBAR_RECT = (0.80, 0.06, 0.03, 0.88)
LABELLED_IMAGE_RECT = (0.10, 0.09, 0.72, 0.84)
LABELLED_CBAR_RECT = (0.85, 0.09, 0.03, 0.84)

try:
    from postprocessing.solution_io import MeshSnapshot
    from postprocessing.solution_io import SnapshotRef
    from postprocessing.solution_io import SolutionSource
    from postprocessing.solution_io import load_snapshot_ref
except ImportError:
    # Removing this import would break a run of the script from its own directory.
    from solution_io import MeshSnapshot
    from solution_io import SnapshotRef
    from solution_io import SolutionSource
    from solution_io import load_snapshot_ref


def _component_or_magnitude(values: np.ndarray, component: int | None) -> np.ndarray:
    values = np.asarray(values)
    if values.ndim == 1:
        return values
    if values.shape[1] == 1:
        return values[:, 0]
    if component is not None:
        if component < 0 or component >= values.shape[1]:
            raise ValueError(
                f"Terminated because the component is {component}. "
                f"Choose a component from 0 to {values.shape[1] - 1}"
            )
        return values[:, component]
    return np.linalg.norm(values, axis=1)


def cell_scalar(
    snapshot: MeshSnapshot, field: str, component: int | None = None
) -> np.ndarray:
    raw, centring = snapshot.field(field)
    values = _component_or_magnitude(raw, component)
    if centring == "cell":
        return np.asarray(values, dtype=float)
    cells = snapshot.cells
    if isinstance(cells, np.ndarray):
        return values[cells].mean(axis=1)
    return np.array([float(values[np.asarray(nodes)].mean()) for nodes in cells])


def field_label(field: str, component: int | None) -> str:
    return field if component is None else f"{field}[{component}]"


def field_token(field: str, component: int | None) -> str:
    return field if component is None else f"{field}-{component}"


def default_field(variables: list[str]) -> str:
    for name in variables:
        if name not in HOUSEKEEPING_FIELDS:
            return name
    return variables[0]


def ordered_field_options(variables: list[str]) -> list[str]:
    regular = [name for name in variables if name not in HOUSEKEEPING_FIELDS]
    housekeeping = [name for name in variables if name in HOUSEKEEPING_FIELDS]
    return regular + housekeeping


def clim_of_field(
    name: str, clim_field: str, clim: tuple[float, float] | None
) -> tuple[float, float] | None:
    return clim if name == clim_field else None


def _autoscale(values: np.ndarray, clip_outliers: bool) -> tuple[float, float]:
    finite = values[np.isfinite(values)]
    if finite.size == 0:
        return (0.0, 1.0)
    if clip_outliers:
        low, high = (float(value) for value in np.percentile(finite, [2.0, 98.0]))
    else:
        low, high = float(finite.min()), float(finite.max())
    return (low - 1.0e-9, high + 1.0e-9) if low == high else (low, high)


def regular_grid(snapshot: MeshSnapshot) -> dict | None:
    cells = snapshot.cells
    if not isinstance(cells, np.ndarray) or snapshot.points.shape[1] < 2:
        return None
    coordinates = snapshot.points[:, :2]
    centres = coordinates[cells].mean(axis=1)
    cx = np.round(centres[:, 0], 9)
    cy = np.round(centres[:, 1], 9)
    xs = np.unique(cx)
    ys = np.unique(cy)
    if len(xs) * len(ys) != len(centres):
        return None
    ix = np.searchsorted(xs, cx)
    iy = np.searchsorted(ys, cy)
    if np.unique(iy * len(xs) + ix).size != len(ix):
        return None
    extent = [
        float(coordinates[:, 0].min()),
        float(coordinates[:, 0].max()),
        float(coordinates[:, 1].min()),
        float(coordinates[:, 1].max()),
    ]
    return {"xs": xs, "ys": ys, "nx": len(xs), "ny": len(ys), "extent": extent}


def _grid_image(
    snapshot: MeshSnapshot, values: np.ndarray, grid: dict, target_px: int
) -> np.ndarray:
    centres = snapshot.points[:, :2][snapshot.cells].mean(axis=1)
    ix = np.searchsorted(grid["xs"], np.round(centres[:, 0], 9))
    iy = np.searchsorted(grid["ys"], np.round(centres[:, 1], 9))
    np.clip(ix, 0, grid["nx"] - 1, out=ix)
    np.clip(iy, 0, grid["ny"] - 1, out=iy)
    image = np.full((grid["ny"], grid["nx"]), np.nan)
    image[iy, ix] = values
    step = max(1, math.ceil(max(grid["nx"], grid["ny"]) / max(1, target_px)))
    return image[::step, ::step] if step > 1 else image


def _rectangle_image(
    snapshot: MeshSnapshot, values: np.ndarray, target_px: int
) -> tuple[np.ndarray, list[float]] | None:
    cells = snapshot.cells
    if not isinstance(cells, np.ndarray) or cells.shape[1] != 4:
        return None
    corners = snapshot.points[:, :2][cells]
    lower = corners.min(axis=1)
    upper = corners.max(axis=1)
    # Accepts corners within a fraction of the cell size, because single-precision files move them.
    slack = 1.0e-3 * (upper - lower)[:, None, :]
    on_lower = corners - lower[:, None, :] <= slack
    on_upper = upper[:, None, :] - corners <= slack
    if not np.all(on_lower | on_upper):
        return None
    return _paint_rectangles(lower, upper, values, target_px)


def _paint_rectangles(
    lower: np.ndarray, upper: np.ndarray, values: np.ndarray, target_px: int
) -> tuple[np.ndarray, list[float]]:
    origin = lower.min(axis=0)
    size = upper.max(axis=0) - origin
    pixel = max((upper - lower).min(), size.max() / max(1, target_px))
    shape = np.maximum(1, np.rint(size / pixel).astype(int))
    first = np.minimum(np.rint((lower - origin) / pixel).astype(int), shape - 1)
    last = np.minimum(np.rint((upper - origin) / pixel).astype(int), shape)
    width = np.maximum(1, last - first)
    image = np.full((shape[1], shape[0]), np.nan)
    # Paints the large cells first, so a fine cell covers the coarse cell below it.
    for wx, wy in sorted(set(map(tuple, width)), reverse=True):
        chosen = (width[:, 0] == wx) & (width[:, 1] == wy)
        for dy in range(wy):
            for dx in range(wx):
                image[first[chosen, 1] + dy, first[chosen, 0] + dx] = values[chosen]
    extent = [origin[0], origin[0] + size[0], origin[1], origin[1] + size[1]]
    return image, [float(value) for value in extent]


def _order_polygon(points: np.ndarray) -> np.ndarray:
    rounded = np.round(points, 12)
    unique = np.unique(rounded, axis=0)
    if len(unique) <= 2:
        return unique
    centre = unique.mean(axis=0)
    angles = np.arctan2(unique[:, 1] - centre[1], unique[:, 0] - centre[0])
    return unique[np.argsort(angles)]


def _order_polygons(cell_verts: np.ndarray) -> np.ndarray:
    centre = cell_verts.mean(axis=1, keepdims=True)
    angles = np.arctan2(
        cell_verts[:, :, 1] - centre[:, :, 1], cell_verts[:, :, 0] - centre[:, :, 0]
    )
    order = np.argsort(angles, axis=1)
    return np.take_along_axis(cell_verts, order[:, :, None], axis=1)


def _build_polygons(
    snapshot: MeshSnapshot,
    values: np.ndarray,
    keep_axes: tuple[int, int],
    drop_axis: int | None,
    slice_position: float | None,
    slice_width: float,
) -> tuple[list[np.ndarray], np.ndarray]:
    points = snapshot.points
    cells = snapshot.cells
    band_low = band_high = None
    if drop_axis is not None:
        if slice_position is None:
            column = points[:, drop_axis]
            slice_position = float(0.5 * (column.min() + column.max()))
        band_low = slice_position - slice_width / 2.0
        band_high = slice_position + slice_width / 2.0

    keep = list(keep_axes)
    if isinstance(cells, np.ndarray):
        cell_points = points[cells]
        if drop_axis is not None:
            column = cell_points[:, :, drop_axis]
            mask = (column.min(axis=1) <= band_high) & (column.max(axis=1) >= band_low)
            cell_points = cell_points[mask]
            colours = values[mask]
        else:
            colours = values
        ordered = _order_polygons(cell_points[:, :, keep])
        return list(ordered), np.asarray(colours, dtype=float)

    polygons: list[np.ndarray] = []
    colours_list: list[float] = []
    for index, nodes in enumerate(cells):
        cell_points = points[np.asarray(nodes)]
        if drop_axis is not None:
            low = float(cell_points[:, drop_axis].min())
            high = float(cell_points[:, drop_axis].max())
            if low > band_high or high < band_low:
                continue
        polygons.append(_order_polygon(cell_points[:, keep]))
        colours_list.append(values[index])
    return polygons, np.asarray(colours_list, dtype=float)


def _planar_drop_axis(points: np.ndarray) -> int | None:
    spans = np.ptp(points, axis=0)
    min_axis = int(np.argmin(spans))
    max_span = float(np.max(spans))
    if max_span == 0.0:
        raise ValueError(
            "Terminated because the size of the mesh is zero along every axis. "
            "Pass a mesh with a positive size along at least one axis"
        )
    if spans[min_axis] <= max(1.0e-12, 0.05 * max_span):
        return min_axis
    return None


def choose_mesh_linewidth(number_of_cells: int) -> float:
    if number_of_cells <= 10_000:
        return 0.35
    if number_of_cells <= 50_000:
        return 0.25
    if number_of_cells <= 150_000:
        return 0.18
    return 0.12


def _new_figure(figsize, dpi):
    # Registering the figure with the figure manager would make a notebook display it twice.
    from matplotlib.backends.backend_agg import FigureCanvasAgg
    from matplotlib.figure import Figure

    figure = Figure(figsize=figsize, dpi=dpi)
    FigureCanvasAgg(figure)
    return figure


def _projection(
    points: np.ndarray, slice_axis: str | None
) -> tuple[tuple[int, int], int | None]:
    dimensions = points.shape[1]
    if dimensions < 3:
        return (0, 1), None
    if slice_axis is not None:
        drop_axis = AXIS_TO_INDEX[slice_axis]
    else:
        drop_axis = _planar_drop_axis(points)
        if drop_axis is None:
            drop_axis = dimensions - 1
    keep_axes = tuple(axis for axis in range(dimensions) if axis != drop_axis)
    return keep_axes, drop_axis


def render_field_figure(
    snapshot: MeshSnapshot,
    field: str,
    *,
    component: int | None = None,
    cmap: str = "viridis",
    clim: tuple[float, float] | None = None,
    clip_outliers: bool = False,
    show_edges: bool = True,
    slice_axis: str | None = None,
    slice_position: float | None = None,
    slice_width: float = 0.0,
    title: str | None = None,
    labelled: bool = True,
    figsize: tuple[float, float] = (7.2, 6.0),
    dpi: int = 150,
    target_px: int = 2400,
):
    values = cell_scalar(snapshot, field, component)
    vmin, vmax = clim if clim is not None else _autoscale(values, clip_outliers)
    keep_axes, drop_axis = _projection(snapshot.points, slice_axis)

    figure = _new_figure(figsize, dpi)
    image_rect = LABELLED_IMAGE_RECT if labelled else IMAGE_RECT
    cbar_rect = LABELLED_CBAR_RECT if labelled else CBAR_RECT
    axes = figure.add_axes(image_rect)
    cbar_axes = figure.add_axes(cbar_rect)

    grid = regular_grid(snapshot) if drop_axis is None else None
    raster = None
    if grid is not None:
        raster = (_grid_image(snapshot, values, grid, target_px), grid["extent"])
    elif drop_axis is None and not show_edges:
        raster = _rectangle_image(snapshot, values, target_px)
    if raster is not None:
        artist = axes.imshow(
            raster[0],
            origin="lower",
            extent=raster[1],
            aspect="equal",
            cmap=cmap,
            interpolation="nearest",
        )
        artist.set_clim(vmin, vmax)
        figure.colorbar(artist, cax=cbar_axes).set_label(field_label(field, component))
    else:
        from matplotlib.collections import PolyCollection

        polygons, colours = _build_polygons(
            snapshot, values, keep_axes, drop_axis, slice_position, slice_width
        )
        if not polygons:
            raise ValueError(
                "Terminated because the slice intersects 0 cells. "
                "Move the slice into the mesh"
            )
        linewidth = choose_mesh_linewidth(len(polygons)) if show_edges else 0.0
        collection = PolyCollection(
            polygons,
            array=colours,
            cmap=cmap,
            edgecolors="black" if show_edges else "face",
            linewidths=linewidth,
        )
        collection.set_clim(vmin, vmax)
        axes.add_collection(collection)
        axes.margins(0)
        axes.autoscale_view()
        axes.set_aspect("equal", adjustable="box")
        figure.colorbar(collection, cax=cbar_axes).set_label(
            field_label(field, component)
        )

    if labelled:
        axes.set_xlabel(AXIS_NAMES[keep_axes[0]])
        axes.set_ylabel(AXIS_NAMES[keep_axes[1]])
        axes.set_title(
            title
            if title is not None
            else _default_title(field, component, snapshot.time_stamp)
        )
    else:
        axes.set_axis_off()
    return figure


def _default_title(field: str, component: int | None, time_stamp: float | None) -> str:
    label = field_label(field, component)
    if time_stamp is None or (isinstance(time_stamp, float) and math.isnan(time_stamp)):
        return label
    return f"{label}, t = {time_stamp:g}"


def _figure_to_png(figure) -> bytes:
    buffer = BytesIO()
    figure.savefig(buffer, format="png", facecolor="white")
    return buffer.getvalue()


def _cell_centres_3d(snapshot: MeshSnapshot) -> np.ndarray:
    cells = snapshot.cells
    if not isinstance(cells, np.ndarray):
        raise ValueError(
            "Terminated because the cells of the mesh differ in their number of corners. "
            "Pass a uniform hexahedral mesh for a 3D slice"
        )
    if snapshot.points.shape[1] < 3:
        raise ValueError(
            f"Terminated because the snapshot is {snapshot.points.shape[1]}D. "
            "Pass a 3D snapshot"
        )
    return snapshot.points[cells].mean(axis=1)


def slice_layers(snapshot: MeshSnapshot, axis: str) -> np.ndarray:
    return np.unique(np.round(_cell_centres_3d(snapshot)[:, AXIS_TO_INDEX[axis]], 9))


def render_slice_figure(
    snapshot: MeshSnapshot,
    field: str,
    axis: str,
    layer_index: int,
    *,
    component: int | None = None,
    cmap: str = "coolwarm",
    clim: tuple[float, float] | None = None,
    title: str | None = None,
    figsize: tuple[float, float] = (6.4, 4.8),
    dpi: int = 150,
    target_px: int = 2400,
):
    a = AXIS_TO_INDEX[axis]
    b0, b1 = [index for index in (0, 1, 2) if index != a]
    layers = slice_layers(snapshot, axis)
    layer_index = int(np.clip(layer_index, 0, len(layers) - 1))
    corners = snapshot.points[snapshot.cells]
    lower = corners.min(axis=1)
    upper = corners.max(axis=1)
    # Moves the plane off the cell faces, because a plane on a face cuts the cells of both sides.
    plane = layers[layer_index] + 1.0e-3 * (upper[:, a] - lower[:, a]).min()
    # Selects every cell that the plane cuts, because a plane through fine cells also cuts coarse cells.
    mask = (lower[:, a] < plane) & (plane < upper[:, a])
    values = cell_scalar(snapshot, field, component)[mask]
    image, extent = _paint_rectangles(
        lower[mask][:, [b0, b1]], upper[mask][:, [b0, b1]], values, target_px
    )

    if clim is not None:
        vmin, vmax = clim
    else:
        vmin, vmax = _autoscale(values, clip_outliers=False)
    figure = _new_figure(figsize, dpi)
    axes = figure.add_axes([0.10, 0.10, 0.74, 0.82])
    _, centre = snapshot.field(field)
    # Interpolating a cell field such as the curve index would blend the values of neighbouring cells.
    interpolation = (
        "nearest" if centre == "cell" or np.isnan(image).any() else "bicubic"
    )
    artist = axes.imshow(
        image,
        origin="lower",
        extent=extent,
        cmap=cmap,
        vmin=vmin,
        vmax=vmax,
        aspect="equal",
        interpolation=interpolation,
    )
    axes.set_xlabel(AXIS_NAMES[b0])
    axes.set_ylabel(AXIS_NAMES[b1])
    if title:
        axes.set_title(title)
    figure.colorbar(artist, cax=figure.add_axes([0.86, 0.10, 0.03, 0.82])).set_label(
        field_label(field, component)
    )
    return figure


def build_parser() -> argparse.ArgumentParser:
    default_jobs = max(1, os.cpu_count() or 1)
    parser = argparse.ArgumentParser(
        description="Renders the plotter output of ExaHyPE (VTKHDF, HDF5/XDMF, "
        "NetCDF/UGRID or VTU) to image files"
    )
    parser.add_argument(
        "input",
        help="Solver name (searched below the working directory), index or snapshot file, or output directory",
    )
    parser.add_argument(
        "--output-dir", default=".", help="Output directory of the images (default: .)"
    )
    parser.add_argument(
        "--format",
        choices=IMAGE_FORMATS,
        default="png",
        help="Image format (default: png)",
    )
    parser.add_argument(
        "--field",
        help="Field to render, the first field other than Subdomain, RefinementLevel and "
        "CurveIndex if omitted (default: first)",
    )
    parser.add_argument(
        "--component",
        type=int,
        help="Component of a vector field, the magnitude of the vector if omitted (default: magnitude)",
    )
    parser.add_argument(
        "--colormap", default="viridis", help="Matplotlib colormap (default: viridis)"
    )
    parser.add_argument(
        "--vmin",
        type=float,
        help="Lower colour limit, the minimum of each frame if omitted (default: auto)",
    )
    parser.add_argument(
        "--vmax",
        type=float,
        help="Upper colour limit, the maximum of each frame if omitted (default: auto)",
    )
    parser.add_argument(
        "--clip-outliers",
        action="store_true",
        help="Clips the colours to the 2nd to 98th percentile",
    )
    parser.add_argument(
        "--dpi",
        type=int,
        default=300,
        help="Resolution in dots per inch (default: 300)",
    )
    parser.add_argument(
        "--no-edges",
        dest="show_edges",
        action="store_false",
        help="Hides the mesh edges",
    )
    parser.add_argument(
        "--slice-axis",
        choices=tuple(AXIS_TO_INDEX),
        help="Axis along which a 3D mesh is sliced, the flat axis of a planar mesh or else z if "
        "omitted (default: auto)",
    )
    parser.add_argument(
        "--slice-position",
        type=float,
        help="Slice position along the slice axis, the centre of the mesh along this axis if "
        "omitted (default: centre)",
    )
    parser.add_argument(
        "--slice-width",
        type=float,
        default=0.0,
        help="Width of the slice band (default: 0)",
    )
    parser.add_argument(
        "--frame", type=int, help="Snapshot index to render (default: all)"
    )
    parser.add_argument(
        "-j",
        "--jobs",
        type=int,
        nargs="?",
        const=default_jobs,
        default=1,
        help="Number of worker processes for inputs with several snapshots, one per processor "
        "for a bare -j (default: 1)",
    )
    parser.add_argument(
        "--animation",
        choices=("gif", "mp4"),
        help="Format of an animation that is assembled from the PNG frames (default: none)",
    )
    return parser


def main(argv: list[str] | None = None) -> None:
    parser = build_parser()
    args = parser.parse_args(argv)
    if args.animation and args.format != "png":
        parser.error(
            f"Terminated because the value of --format is '{args.format}'. "
            "Pass --format png together with --animation"
        )
    source = SolutionSource.locate(args.input)
    field = args.field or default_field(source.variables)
    first = source.snapshot(0)
    action = "Reading" if Path(args.input).exists() else "Discovered"
    print(f"{action} {args.input!r}: {source.describe()}")
    print(
        f"  Mesh: {first.points.shape[0]} points, {first.number_of_cells} cells, "
        f"{first.points.shape[1]}D; fields: {', '.join(source.variables)}"
    )
    output_dir = Path(args.output_dir)
    output_dir.mkdir(parents=True, exist_ok=True)

    number_of_snapshots = source.number_of_snapshots
    if args.frame is not None:
        frame = args.frame + number_of_snapshots if args.frame < 0 else args.frame
        if not 0 <= frame < number_of_snapshots:
            parser.error(
                f"Terminated because the value of --frame is {args.frame}. "
                f"Pass a frame from 0 to {number_of_snapshots - 1}"
            )
        indices = [frame]
    else:
        indices = list(range(number_of_snapshots))
    clim = None if args.vmin is None and args.vmax is None else (args.vmin, args.vmax)
    options = {
        "field": field,
        "component": args.component,
        "cmap": args.colormap,
        "clim": clim,
        "clip_outliers": args.clip_outliers,
        "show_edges": args.show_edges,
        "slice_axis": args.slice_axis,
        "slice_position": args.slice_position,
        "slice_width": args.slice_width,
        "dpi": args.dpi,
        "image_format": args.format,
        "output_dir": str(output_dir),
        "stem": source.name,
        "number_of_frames": len(indices),
    }

    workers = f", {args.jobs} workers" if args.jobs > 1 and len(indices) > 1 else ""
    slice_note = f", slice across {args.slice_axis}" if args.slice_axis else ""
    print(
        f'Rendering field "{field_label(field, args.component)}"{slice_note} '
        f"-> {output_dir}/  ({len(indices)} frame{'' if len(indices) == 1 else 's'}, "
        f"{args.format}, {args.dpi} dpi{workers})"
    )

    if args.jobs > 1 and len(indices) > 1:
        work = [(source.refs[index], index, options) for index in indices]
        with _process_pool(args.jobs) as pool:
            frame_paths = list(pool.map(_render_ref_worker, work))
    else:
        frame_paths = [
            _render_and_save(source.load(index), index, options) for index in indices
        ]

    print(
        f"Wrote {len(frame_paths)} image{'' if len(frame_paths) == 1 else 's'} to {output_dir}/"
    )
    if args.animation:
        stem = f"{source.name}-{field_token(field, args.component)}"
        target = _save_animation(frame_paths, output_dir, stem, args.animation)
        print(f"Wrote animation -> {target}")


def _render_and_save(snapshot: MeshSnapshot, index: int, options: dict) -> Path:
    figure = render_field_figure(
        snapshot,
        options["field"],
        component=options["component"],
        cmap=options["cmap"],
        clim=options["clim"],
        clip_outliers=options["clip_outliers"],
        show_edges=options["show_edges"],
        slice_axis=options["slice_axis"],
        slice_position=options["slice_position"],
        slice_width=options["slice_width"],
        dpi=options["dpi"],
        labelled=True,
    )
    token = field_token(options["field"], options["component"])
    output_path = (
        Path(options["output_dir"])
        / f"{options['stem']}-{index:04d}-{token}.{options['image_format']}"
    )
    figure.savefig(output_path, dpi=options["dpi"])
    time_stamp = snapshot.time_stamp
    time_note = (
        ""
        if time_stamp is None
        or (isinstance(time_stamp, float) and math.isnan(time_stamp))
        else f", t = {time_stamp:g}"
    )
    number_of_frames = options.get("number_of_frames")
    position = f"{index + 1}/{number_of_frames}" if number_of_frames else f"{index + 1}"
    print(
        f"  Frame {position}{time_note}: {snapshot.number_of_cells} cells -> {output_path.name}",
        flush=True,
    )
    return output_path


def _render_ref_worker(work: tuple[SnapshotRef, int, dict]) -> Path:
    ref, index, options = work
    return _render_and_save(load_snapshot_ref(ref), index, options)


def _process_pool(jobs: int):
    try:
        context = multiprocessing.get_context("fork")
    except ValueError:
        context = multiprocessing.get_context()
    return ProcessPoolExecutor(max_workers=jobs, mp_context=context)


def _run_prefetch(tasks, worker, store, progress=None):
    if not tasks:
        return
    workers = min(os.cpu_count() or 1, 8, len(tasks))
    if workers > 1:
        try:
            with _process_pool(workers) as pool:
                for done, (index, png) in enumerate(pool.map(worker, tasks), start=1):
                    store(index, png)
                    if progress is not None:
                        progress(done, len(tasks))
            return
        except (BrokenProcessPool, OSError):
            pass
    for done, task in enumerate(tasks, start=1):
        index, png = worker(task)
        store(index, png)
        if progress is not None:
            progress(done, len(tasks))


def _prefetch_worker(task: tuple[SnapshotRef, int, dict]) -> tuple[int, bytes]:
    ref, index, options = task
    figure = render_field_figure(load_snapshot_ref(ref), **options)
    return index, _figure_to_png(figure)


def _prefetch_slice_worker(task: tuple[SnapshotRef, int, dict]) -> tuple[int, bytes]:
    ref, index, options = task
    figure = render_slice_figure(
        load_snapshot_ref(ref),
        options["field"],
        options["axis"],
        options["layer"],
        cmap=options["cmap"],
        clim=options["clim"],
        title=options.get("title"),
        figsize=options["figsize"],
        dpi=options["dpi"],
    )
    return index, _figure_to_png(figure)


def _prefetch_into_cache(source, name, options, cache, indices, progress=None):
    tasks = [(source.refs[i], i, options) for i in indices if (name, i) not in cache]
    _run_prefetch(
        tasks,
        _prefetch_worker,
        lambda i, png: cache.__setitem__((name, i), png),
        progress,
    )


def _save_animation(
    frame_paths: list[Path], output_dir: Path, stem: str, kind: str, fps: int = 8
) -> Path:
    import imageio.v2 as imageio

    frames = [imageio.imread(path) for path in frame_paths]
    target = output_dir / f"{stem}.{kind}"
    if kind == "gif":
        imageio.mimsave(target, frames, fps=fps)
    else:
        imageio.mimsave(target, frames, fps=fps, codec="libx264")
    return target


def render_solution_image(
    source: str | Path | SolutionSource,
    field: str | None = None,
    *,
    index: int = -1,
    component: int | None = None,
    cmap: str = "coolwarm",
    show_edges: bool = False,
    clim: tuple[float, float] | None = None,
    labelled: bool = False,
    width: int = 720,
) -> bytes:
    # Checking for the solution class would reject a solution that the import from this directory created.
    if isinstance(source, (str, os.PathLike)):
        source = SolutionSource.open(source)
    snapshot = source.snapshot(index % source.number_of_snapshots)
    chosen = field if field in source.variables else default_field(source.variables)
    figure = render_field_figure(
        snapshot,
        chosen,
        component=component,
        cmap=cmap,
        clim=clim,
        show_edges=show_edges,
        labelled=labelled,
        figsize=(width / 100.0, width / 130.0),
        dpi=130,
    )
    return _figure_to_png(figure)


def plot_solution(source, field=None, **kwargs):
    png = render_solution_image(source, field, **kwargs)
    try:
        from IPython.display import Image
    except ImportError:
        return png
    return Image(data=png)


def _global_clim(
    source: SolutionSource, field: str, component: int | None
) -> tuple[float, float]:
    low, high = math.inf, -math.inf
    for index in range(source.number_of_snapshots):
        values = cell_scalar(source.snapshot(index), field, component)
        finite = values[np.isfinite(values)]
        if finite.size:
            low = min(low, float(finite.min()))
            high = max(high, float(finite.max()))
    if not math.isfinite(low):
        return (0.0, 1.0)
    return (low, high) if low != high else (low - 1.0e-9, high + 1.0e-9)


def show_solution(
    solver_name: str,
    field: str | None = None,
    directory: str | Path | None = None,
    *,
    cmap: str = "coolwarm",
    show_edges: bool = False,
    play_interval: int = 200,
    width: int = 900,
    normalise: str = "frame",
    clim: tuple[float, float] | None = None,
    clip_outliers: bool = False,
):
    import asyncio

    source = _as_source(solver_name, directory)
    time_stamps = source.time_stamps
    last = source.number_of_snapshots - 1
    variables = ordered_field_options(source.variables)
    chosen = field if field in variables else default_field(variables)

    first = source.snapshot(0)
    if first.points.shape[1] >= 3 and regular_grid(first) is None:
        raise ValueError(
            "Terminated because the mesh is 3D. Slice this 3D mesh with the 3D viewer"
        )
    if (
        show_edges
        and regular_grid(first) is None
        and first.number_of_cells > LARGE_MESH
    ):
        raise ValueError(
            f"Terminated because the irregular mesh contains {first.number_of_cells:,} cells, more than "
            f"the {LARGE_MESH:,} cells that the viewer draws. "
            "Use a coarser mesh or fewer snapshots"
        )

    cache: dict[tuple[str, int], bytes] = {}
    clim_cache: dict[str, tuple[float, float]] = {}

    def clim_for(name: str) -> tuple[float, float] | None:
        fixed = clim_of_field(name, chosen, clim)
        if fixed is not None:
            return fixed
        if normalise != "global":
            return None
        if name not in clim_cache:
            clim_cache[name] = _global_clim(source, name, None)
        return clim_cache[name]

    def options_for(name: str) -> dict:
        return {
            "field": name,
            "cmap": cmap,
            "clim": clim_for(name),
            "clip_outliers": clip_outliers,
            "show_edges": show_edges,
            "labelled": False,
            "figsize": (width / 100.0, width / 130.0),
            "dpi": 130,
        }

    def render(name: str, index: int) -> bytes:
        key = (name, index)
        if key not in cache:
            figure = render_field_figure(source.snapshot(index), **options_for(name))
            cache[key] = _figure_to_png(figure)
        return cache[key]

    try:
        import ipywidgets as widgets

        from IPython.display import display
    except ImportError:
        return render(chosen, last)

    do_prefetch = source.number_of_snapshots <= 400

    slider = widgets.IntSlider(
        value=0,
        min=0,
        max=last,
        step=1,
        description="step",
        readout=False,
        continuous_update=do_prefetch,
        layout=widgets.Layout(width=f"{max(200, width - 120)}px"),
    )
    frame_dropdown = widgets.Dropdown(
        options=[
            (f"frame {i}  (t = {_format_time_stamp(time_stamps[i])})", i)
            for i in range(source.number_of_snapshots)
        ],
        value=0,
        description="frame",
    )
    field_dropdown = widgets.Dropdown(
        options=variables, value=chosen, description="field"
    )
    play_button = widgets.Button(
        description="▶ Play", layout=widgets.Layout(width="80px")
    )
    stop_button = widgets.Button(
        description="■ Stop", disabled=True, layout=widgets.Layout(width="80px")
    )
    status = widgets.HTML()
    image = widgets.Image(
        format="png", layout=widgets.Layout(width=f"{width}px", height="auto")
    )
    state = {"syncing": False, "playing": False}
    prefetched: set[str] = set()

    def status_line(index: int, name: str):
        status.value = (
            f"Frame <b>{index}</b> / {last} &nbsp;&bull;&nbsp; "
            f"t = {_format_time_stamp(time_stamps[index])} "
            f"&nbsp;&bull;&nbsp; field = <b>{name}</b>"
        )

    def set_busy(busy: bool):
        for control in (slider, frame_dropdown, field_dropdown, play_button):
            control.disabled = busy
        image.layout.opacity = "0.5" if busy else "1"

    def prefetch(name: str):
        if not do_prefetch or name in prefetched:
            return
        pending = [
            i for i in range(source.number_of_snapshots) if (name, i) not in cache
        ]
        if not pending:
            prefetched.add(name)
            return
        set_busy(True)
        status.value = f"<i>Prefetching {len(pending)} frames of <b>{name}</b> …</i>"
        try:
            _prefetch_into_cache(
                source,
                name,
                options_for(name),
                cache,
                pending,
                progress=lambda done, total: setattr(
                    status,
                    "value",
                    f"<i>Prefetching <b>{name}</b>: {done}/{total} frames (parallel) …</i>",
                ),
            )
            prefetched.add(name)
        finally:
            set_busy(False)
            status_line(slider.value, name)

    def show(index: int, name: str):
        if (name, index) not in cache:
            status.value = f"<i>Rendering frame {index} …</i>"
        image.value = render(name, index)
        status_line(index, name)

    def goto(index: int):
        if state["syncing"]:
            return
        state["syncing"] = True
        try:
            slider.value = index
            frame_dropdown.value = index
        finally:
            state["syncing"] = False
        show(index, field_dropdown.value)

    def set_playing(playing: bool):
        play_button.disabled = playing
        stop_button.disabled = not playing
        for control in (slider, frame_dropdown, field_dropdown):
            control.disabled = playing

    async def play_loop():
        name = field_dropdown.value
        index = slider.value if slider.value < last else 0
        while index <= last and state["playing"]:
            image.value = render(name, index)
            state["syncing"] = True
            slider.value = index
            frame_dropdown.value = index
            state["syncing"] = False
            status_line(index, name)
            await asyncio.sleep(play_interval / 1000.0)
            index += 1
        state["playing"] = False
        set_playing(False)

    def on_play(_):
        if state["playing"]:
            return
        state["playing"] = True
        set_playing(True)
        try:
            asyncio.get_running_loop().create_task(play_loop())
        except RuntimeError:
            asyncio.ensure_future(play_loop())

    def on_field(change):
        prefetch(change["new"])
        goto(0)

    slider.observe(lambda change: goto(change["new"]), names="value")
    frame_dropdown.observe(lambda change: goto(change["new"]), names="value")
    field_dropdown.observe(on_field, names="value")
    play_button.on_click(on_play)
    stop_button.on_click(lambda _: state.update(playing=False))

    display(
        widgets.VBox(
            [
                field_dropdown,
                widgets.HBox([play_button, stop_button, slider, frame_dropdown]),
                status,
                image,
            ]
        )
    )
    show(0, chosen)
    prefetch(chosen)
    return None


def show_solution_3d(
    solver_name: str,
    field: str | None = None,
    directory: str | Path | None = None,
    *,
    axis: str = "z",
    cmap: str = "coolwarm",
    width: int = 720,
    play_interval: int = 200,
    normalise: str = "frame",
):
    import asyncio

    source = _as_source(solver_name, directory)
    time_stamps = source.time_stamps
    last = source.number_of_snapshots - 1
    base = source.snapshot(0)
    variables = ordered_field_options(base.variables)
    chosen = field if field in variables else default_field(variables)

    clim_cache: dict[str, tuple[float, float]] = {}

    def clim_for(name: str) -> tuple[float, float] | None:
        if normalise != "global":
            return None
        if name not in clim_cache:
            clim_cache[name] = _global_clim(source, name, None)
        return clim_cache[name]

    cache: dict[tuple, bytes] = {}

    def render(name: str, slice_axis: str, layer: int, index: int) -> bytes:
        key = (name, slice_axis, layer, index)
        if key not in cache:
            snapshot = source.snapshot(index)
            layers = slice_layers(snapshot, slice_axis)
            position = layers[int(np.clip(layer, 0, len(layers) - 1))]
            title = f"{slice_axis} = {position:.3g}   (t = {_format_time_stamp(time_stamps[index])})"
            figure = render_slice_figure(
                snapshot,
                name,
                slice_axis,
                layer,
                cmap=cmap,
                clim=clim_for(name),
                title=title,
                figsize=(width / 110.0, width / 150.0),
                dpi=130,
            )
            cache[key] = _figure_to_png(figure)
        return cache[key]

    try:
        import ipywidgets as widgets

        from IPython.display import display
    except ImportError:
        layers = slice_layers(base, axis)
        return render(chosen, axis, len(layers) // 2, last)

    layers = slice_layers(base, axis)
    field_dropdown = widgets.Dropdown(
        options=variables, value=chosen, description="field"
    )
    axis_dropdown = widgets.Dropdown(
        options=list(AXIS_TO_INDEX), value=axis, description="slice ⊥"
    )
    slice_slider = widgets.IntSlider(
        value=len(layers) // 2,
        min=0,
        max=len(layers) - 1,
        step=1,
        description="slice",
        continuous_update=False,
    )
    time_slider = widgets.IntSlider(
        value=0,
        min=0,
        max=last,
        step=1,
        description="time",
        readout=False,
        layout=widgets.Layout(width=f"{max(200, width - 120)}px"),
    )
    play_button = widgets.Button(
        description="▶ Play", layout=widgets.Layout(width="80px")
    )
    stop_button = widgets.Button(
        description="■ Stop", disabled=True, layout=widgets.Layout(width="80px")
    )
    status = widgets.HTML()
    image = widgets.Image(
        format="png", layout=widgets.Layout(width=f"{width}px", height="auto")
    )
    state = {"playing": False}
    prefetched: set = set()

    def set_busy(busy: bool):
        for control in (
            field_dropdown,
            axis_dropdown,
            slice_slider,
            time_slider,
            play_button,
        ):
            control.disabled = busy
        image.layout.opacity = "0.5" if busy else "1"

    def draw():
        layers_now = slice_layers(base, axis_dropdown.value)
        layer = int(np.clip(slice_slider.value, 0, len(layers_now) - 1))
        image.value = render(
            field_dropdown.value, axis_dropdown.value, layer, time_slider.value
        )
        status.value = (
            f"Frame <b>{time_slider.value}</b> / {last} &nbsp;&bull;&nbsp; "
            f"t = {_format_time_stamp(time_stamps[time_slider.value])} &nbsp;&bull;&nbsp; "
            f"field = <b>{field_dropdown.value}</b> &nbsp;&bull;&nbsp; "
            f"slice {axis_dropdown.value} = {layers_now[layer]:.3g}"
        )

    def prefetch():
        if state["playing"]:
            return
        name, slice_axis = field_dropdown.value, axis_dropdown.value
        layers_now = slice_layers(base, slice_axis)
        layer = int(np.clip(slice_slider.value, 0, len(layers_now) - 1))
        if (name, slice_axis, layer) in prefetched:
            return
        pending = [
            i
            for i in range(source.number_of_snapshots)
            if (name, slice_axis, layer, i) not in cache
        ]
        if not pending:
            prefetched.add((name, slice_axis, layer))
            return
        position = layers_now[layer]
        options = {
            "field": name,
            "axis": slice_axis,
            "layer": layer,
            "cmap": cmap,
            "clim": clim_for(name),
            "figsize": (width / 110.0, width / 150.0),
            "dpi": 130,
        }
        tasks = [
            (
                source.refs[i],
                i,
                {
                    **options,
                    "title": f"{slice_axis} = {position:.3g}   (t = {_format_time_stamp(time_stamps[i])})",
                },
            )
            for i in pending
        ]
        set_busy(True)
        try:
            _run_prefetch(
                tasks,
                _prefetch_slice_worker,
                lambda i, png: cache.__setitem__((name, slice_axis, layer, i), png),
                progress=lambda done, total: setattr(
                    status,
                    "value",
                    f"<i>Prefetching <b>{name}</b> ({slice_axis} = {position:.3g}): "
                    f"{done}/{total} frames (parallel) …</i>",
                ),
            )
            prefetched.add((name, slice_axis, layer))
        finally:
            set_busy(False)
            draw()

    def refresh():
        draw()
        prefetch()

    def on_axis(change):
        layers_now = slice_layers(base, change["new"])
        slice_slider.max = len(layers_now) - 1
        refresh()

    async def play_loop():
        index = time_slider.value if time_slider.value < last else 0
        while index <= last and state["playing"]:
            time_slider.value = index
            draw()
            await asyncio.sleep(play_interval / 1000.0)
            index += 1
        state["playing"] = False
        play_button.disabled = False
        stop_button.disabled = True

    def on_play(_):
        if state["playing"]:
            return
        state["playing"] = True
        play_button.disabled = True
        stop_button.disabled = False
        try:
            asyncio.get_running_loop().create_task(play_loop())
        except RuntimeError:
            asyncio.ensure_future(play_loop())

    time_slider.observe(
        lambda change: None if state["playing"] else draw(), names="value"
    )
    slice_slider.observe(
        lambda change: None if state["playing"] else refresh(), names="value"
    )
    field_dropdown.observe(
        lambda change: None if state["playing"] else refresh(), names="value"
    )
    axis_dropdown.observe(on_axis, names="value")
    play_button.on_click(on_play)
    stop_button.on_click(lambda _: state.update(playing=False))

    display(
        widgets.VBox(
            [
                widgets.HBox([field_dropdown, axis_dropdown, slice_slider]),
                widgets.HBox([play_button, stop_button, time_slider]),
                status,
                image,
            ]
        )
    )
    refresh()
    return None


def _as_source(solver_name, directory) -> SolutionSource:
    return SolutionSource.locate(solver_name, directory)


def _format_time_stamp(time_stamp: float | None) -> str:
    if time_stamp is None or (isinstance(time_stamp, float) and math.isnan(time_stamp)):
        return "?"
    return f"{time_stamp:g}"


if __name__ == "__main__":
    main()
