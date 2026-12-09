# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import argparse
import math

import exahype2


def parse_arguments():
    parser = argparse.ArgumentParser(add_help=False, allow_abbrev=False)
    parser.add_argument(
        "-h",
        "--help",
        action="store_true",
        help="show this help message and continue with project help",
    )
    parser.add_argument("-et", "--end-time", type=float, default=80.0)
    parser.add_argument("-dofs", "--degrees-of-freedom", type=int, default=8)
    parser.add_argument("-l", "--grid-levels", type=int, default=None)
    parser.add_argument("-lmin", "--min-grid-levels", type=int, default=None)
    parser.add_argument("-lmax", "--max-grid-levels", type=int, default=None)
    parser.add_argument(
        "--friction",
        type=float,
        default=200.0,
        help="Voellmy-Salm turbulent friction length.",
    )
    parser.add_argument(
        "--water-friction-drag-coefficient",
        type=float,
        default=0.0,
        help="Kim et al. (2019) free-surface friction drag coefficient.",
    )
    parser.add_argument(
        "--water-pressure-drag-coefficient",
        type=float,
        default=0.0,
        help="Kim et al. (2019) pressure drag coefficient.",
    )
    parser.add_argument(
        "--solver",
        choices=["aderdg", "ader-weno"],
        default="aderdg",
        help="ADER-DG with a Godunov subcell limiter, or a finite-volume ADER-WENO solver.",
    )
    parser.add_argument(
        "--weno-order", type=int, choices=[2, 3, 4, 5], default=3,
        help="Polynomial degree of the ADER-WENO solver.",
    )
    parser.add_argument(
        "--fjord-system",
        action="store_true",
        help="Simulate the fjord system on the 5 m elevation model in UTM zone 33N.",
    )
    args, _ = parser.parse_known_args()
    if args.grid_levels is not None:
        args.min_grid_levels = args.grid_levels
        args.max_grid_levels = args.grid_levels
    # The refinement criterion refines the slide region of the fjord system to the maximum level.
    default_levels = (3, 6) if args.fjord_system else (3, 3)
    if args.min_grid_levels is None:
        args.min_grid_levels = default_levels[0]
    if args.max_grid_levels is None:
        args.max_grid_levels = default_levels[1]
    if args.help:
        parser.print_help()
        print()
    return args


args = parse_arguments()
dg_order = max(1, args.degrees_of_freedom - 1)

# Every sampler maps the interval from its offset to its offset plus size onto the coordinate range
# of its file. The offsets and sizes below equal these ranges. The samplers read every file in the
# coordinates of the domain.
if args.fjord_system:
    domain_offset = [73987.5, 6905517.5]
    domain_size = [37295.0, 39275.0]
    bathymetry = ("bathymetry/TafjordBathymetryUTM33N.nc", domain_size, domain_offset)
    displacement = (
        "bathymetry/TafjordDisplacementUTM33N.nc",
        [2085.0, 2130.0],
        [103997.5, 6926652.5],
    )
else:
    domain_offset = [414910.5, 6904510.5]
    domain_size = [1875.0, 1925.0]
    bathymetry = (
        "bathymetry/TafjordBathymetry.nc",
        [1900.0, 1950.0],
        [414895.5, 6904495.5],
    )
    displacement = (
        "bathymetry/TafjordDisplacement.nc",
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
    raise ValueError("The Tafjord landslide application is two-dimensional.")

if args.solver == "aderdg":
    solver = exahype2.dg.ader.Solver(
        name="ADERDGSolver",
        order=dg_order,
        unknowns={"h": 1, "hu": project.dimensions, "z": 1},
        auxiliary_variables=0,
        time_stepping=exahype2.TimeStepping.Adaptive(0.20),
        basis=exahype2.dg.GaussLegendre,
        linear=False,
    )
    solver.set_pde_terms(
        initial_condition=True,
        boundary_conditions=True,
        refinement_criterion=True,
        flux=True,
        max_eigenvalue=True,
        ncp=True,
        diffusive_source=True,
        riemann_solver=True,
    )
    solver.set_pde_terms(
        subcell_riemann_solver=True,
        dmp_observables=True,
        dmp_relaxation_parameter=True,
        physical_admissibility=True,
    )
    solver.add_subcell_limiter(
        exahype2.fv.Godunov(),
        number_of_dmp_observables=3,
        dmp_relaxation_parameter=0.0,
        dmp_differences_scaling=1.0e-3,
    )
    implementation = "ADERDGSolver.cpph"
    max_friction_stiffness_ratio = 2.0 * args.degrees_of_freedom
else:
    solver = exahype2.fv.ader.Solver(
        name="FVSolver",
        patch_size=args.degrees_of_freedom,
        unknowns={"h": 1, "hu": project.dimensions, "z": 1},
        auxiliary_variables=0,
        time_stepping=exahype2.TimeStepping.Adaptive(0.20),
        scheme=exahype2.fv.Weno(order=args.weno_order),
        number_of_dmp_observables=3,
        dmp_relaxation_parameter=0.0,
        dmp_differences_scaling=1.0e-3,
    )
    solver.set_pde_terms(
        initial_condition=True,
        boundary_conditions=True,
        refinement_criterion=True,
        flux=True,
        max_eigenvalue=True,
        ncp=True,
        diffusive_source=True,
        riemann_solver=True,
        dmp_observables=True,
        dmp_relaxation_parameter=True,
        physical_admissibility=True,
    )
    implementation = "FVSolver.cpph"
    max_friction_stiffness_ratio = 2.0

project.add_solver(solver)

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

project.add_constant("g", 9.81)
project.add_constant("waterLevel", 0.0)
project.add_constant("rhoSlide", 1100.0)
project.add_constant("rhoWater", 0.0)
project.add_constant("phi", 25.0)
project.add_constant("invXi", 1.0 / args.friction)
project.add_constant(
    "waterFrictionDragCoefficient", args.water_friction_drag_coefficient
)
project.add_constant(
    "waterPressureDragCoefficient", args.water_pressure_drag_coefficient
)
project.add_constant("hThreshold", 1.0e-1)
project.add_constant("maxFrictionStiffnessRatio", max_friction_stiffness_ratio)
project.add_constant("maxHeightCurvatureRatio", 0.3)
project.add_constant("mu", math.tan(math.pi / 180.0 * 25.0))

project.output.makefile.add_include_directory("../../../..")
project.output.makefile.add_h_file(implementation)
project.generate_and_build()
