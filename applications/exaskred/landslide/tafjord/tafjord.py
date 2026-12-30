# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import math

import exahype2


def parse_arguments():
    parser = exahype2.ArgumentParser()
    parser.add_argument("-et", "--end-time", type=float, default=80.0)
    parser.add_argument("-dofs", "--degrees-of-freedom", type=int, default=8)
    parser.add_argument("-l", "--grid-levels", type=int, default=None)
    parser.add_argument("-lmin", "--min-grid-levels", type=int, default=None)
    parser.add_argument("-lmax", "--max-grid-levels", type=int, default=None)
    parser.add_argument(
        "--friction",
        type=float,
        default=200.0,
        help="Turbulent friction length of the Voellmy-Salm model (default: 200.0)",
    )
    parser.add_argument(
        "--water-friction-drag-coefficient",
        type=float,
        default=0.0,
        help="Free-surface friction drag coefficient of Kim et al. (2019) (default: 0.0)",
    )
    parser.add_argument(
        "--water-pressure-drag-coefficient",
        type=float,
        default=0.0,
        help="Pressure drag coefficient of Kim et al. (2019) (default: 0.0)",
    )
    parser.add_argument(
        "--fjord-system",
        action="store_true",
        help="Simulates the fjord system on the 5 m elevation model in UTM zone 33N",
    )
    args = parser.parse_args()
    if args.grid_levels is not None:
        args.min_grid_levels = args.grid_levels
        args.max_grid_levels = args.grid_levels
    # Refines only the slide of the fjord system, because its domain is much larger.
    default_grid_levels = (3, 6) if args.fjord_system else (3, 3)
    if args.min_grid_levels is None:
        args.min_grid_levels = default_grid_levels[0]
    if args.max_grid_levels is None:
        args.max_grid_levels = default_grid_levels[1]
    return args


args = parse_arguments()
dg_order = args.degrees_of_freedom - 1

# Repeats the coordinate range of each file, because any other size or offset would stretch or shift
# its data.
if args.fjord_system:
    domain_offset = [73987.5, 6905517.5]
    domain_size = [37295.0, 39275.0]
    bathymetry = (
        "bathymetry/tafjord-bathymetry-utm33n.nc",
        domain_size,
        domain_offset,
    )
    displacement = (
        "bathymetry/tafjord-displacement-utm33n.nc",
        [2085.0, 2130.0],
        [103997.5, 6926652.5],
    )
else:
    domain_offset = [414910.5, 6904510.5]
    domain_size = [1875.0, 1925.0]
    bathymetry = (
        "bathymetry/tafjord-bathymetry.nc",
        [1900.0, 1950.0],
        [414895.5, 6904495.5],
    )
    displacement = (
        "bathymetry/tafjord-displacement.nc",
        [1900.0, 1950.0],
        [414895.5, 6904495.5],
    )

project = exahype2.Project(
    namespace=["applications", "exahype2", "exaskred"],
    project_name="TafjordLandslide",
    dimensions=2,
    offset=domain_offset,
    size=domain_size,
    periodic_bc=[False, False],
    executable="ExaSkred-Landslide",
    min_end_time=args.end_time,
    max_end_time=args.end_time,
    min_grid_levels=args.min_grid_levels,
    max_grid_levels=args.max_grid_levels,
)
if project.dimensions != 2:
    raise ValueError(
        f"Terminated because the Tafjord scenario cannot run in {project.dimensions}D. Pass --dimensions 2"
    )

aderdg_solver = exahype2.dg.ader.Solver(
    name="ADERDGSolver",
    order=dg_order,
    unknowns={"h": 1, "hu": project.dimensions, "z": 1},
    auxiliary_variables=0,
    time_stepping=exahype2.TimeStepping.Adaptive(0.20),
    basis=exahype2.dg.GaussLegendre,
    linear=False,
)
aderdg_solver.set_pde_terms(
    initial_condition=True,
    boundary_conditions=True,
    refinement_criterion=True,
    flux=True,
    max_eigenvalue=True,
    ncp=True,
    diffusive_source=True,
    riemann_solver=True,
)
aderdg_solver.set_pde_terms(
    subcell_riemann_solver=True,
    dmp_observables=True,
    dmp_relaxation_parameter=True,
    physical_admissibility=True,
)
aderdg_solver.add_subcell_limiter(
    exahype2.fv.Godunov(),
    number_of_dmp_observables=3,
    dmp_relaxation_parameter=0.0,
    dmp_differences_scaling=1.0e-3,
)

project.add_solver(aderdg_solver)

for name, kind, value in (
    ("bathymetryFile", "string", bathymetry[0]),
    ("displacementFile", "string", displacement[0]),
    ("bathymetrySize", ("double", 2), bathymetry[1]),
    ("bathymetryOffset", ("double", 2), bathymetry[2]),
    ("displacementSize", ("double", 2), displacement[1]),
    ("displacementOffset", ("double", 2), displacement[2]),
    ("displacementPosition", ("double", 2), [0.0, 0.0]),
):
    project.add_runtime_parameter(name, kind, value)

project.add_constant("Gravity", 9.81)
project.add_constant("WaterLevel", 0.0)
project.add_constant("SlideDensity", 1100.0)
project.add_constant("WaterDensity", 0.0)
project.add_constant("InverseTurbulentFrictionLength", 1.0 / args.friction)
project.add_constant(
    "WaterFrictionDragCoefficient", args.water_friction_drag_coefficient
)
project.add_constant(
    "WaterPressureDragCoefficient", args.water_pressure_drag_coefficient
)
project.add_constant("MinSlideHeight", 1.0e-1)
project.add_constant("MaxFrictionToWaveSpeedRatio", 2.0 * args.degrees_of_freedom)
project.add_constant("MaxHeightCurvatureRatio", 0.3)
project.add_constant("CoulombFriction", math.tan(math.pi / 180.0 * 25.0))

project.output.makefile.add_include_directory("../../../..")
project.output.makefile.add_h_file("ADERDGSolver.cpph")
project.generate_and_build()
