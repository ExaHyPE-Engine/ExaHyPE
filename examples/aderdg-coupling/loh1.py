# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import argparse
import os
import sys

import exahype2

sys.path.insert(0, os.path.abspath("../../applications/exaseis/cartesian"))
import elastic


def parse_arguments():
    parser = argparse.ArgumentParser(add_help=False, allow_abbrev=False)
    parser.add_argument(
        "-h",
        "--help",
        action="store_true",
        help="Shows this help message and continues with the project help",
    )
    parser.add_argument("-et", "--end-time", type=float, default=0.3)
    parser.add_argument("-dofs", "--degrees-of-freedom", type=int, default=5)
    parser.add_argument("-l", "--grid-levels", type=int, default=None)
    parser.add_argument(
        "-ut", "--use-tracers", action=argparse.BooleanOptionalAction, default=True
    )
    args, _ = parser.parse_known_args()
    if args.help:
        parser.print_help()
        print()
    return args


args = parse_arguments()
order = args.degrees_of_freedom

project = exahype2.Project(
    ["examples", "exahype2", "aderdg"],
    "LOH1",
    executable="coupled_LOH1",
    dimensions=3,
    offset=[-2.025, 0.0, -2.025],
    size=[12.15, 12.15, 12.15],
    periodic_bc=[False, False, False],
    min_end_time=args.end_time,
    max_end_time=args.end_time,
    min_grid_levels=args.grid_levels,
    max_grid_levels=args.grid_levels,
)

if project.dimensions != 3:
    raise ValueError(
        "Terminated because the LOH1 coupling test runs in 3D and the value of "
        f"--dimensions is {project.dimensions}. Pass --dimensions 3"
    )

# Splits the domain at a cell boundary of the finest level, so the low-precision solver owns one layer of cells below
# the upper domain boundary.
solver_interface_plane = (
    "(DomainOffset(1) + DomainSize(1) - DomainSize(1)"
    " / std::pow(peano4::sfc::ActiveCurve::SubdivisionFactor, parameters.gridLevels))"
)

hpSolver = exahype2.dg.ader.Solver(
    name="hpElastic",
    order=order,
    unknowns={"v": 3, "sigma": 6},
    auxiliary_variables={"rho": 1, "cp": 1, "cs": 1},
    time_stepping=exahype2.TimeStepping.Adaptive(0.9),
    linear=True,
    point_sources=1,
    precision="fp64",
)
hpSolver.restrict_to_cells("x(1) < " + solver_interface_plane)

lpSolver = exahype2.dg.ader.Solver(
    name="lpElastic",
    order=order,
    unknowns={"v": 3, "sigma": 6},
    auxiliary_variables={"rho": 1, "cp": 1, "cs": 1},
    time_stepping=exahype2.TimeStepping.Adaptive(0.9),
    linear=True,
    point_sources=1,
    precision="fp32",
)
lpSolver.restrict_to_cells("x(1) > " + solver_interface_plane)

for theSolver in [hpSolver, lpSolver]:
    theSolver.set_pde_terms(
        initial_condition=elastic.initial(),
        boundary_conditions=elastic.boundary(),
        max_eigenvalue=elastic.eigenvalue(),
        flux=elastic.flux(),
        refinement_criterion=elastic.refinement_criterion(),
        riemann_solver=elastic.riemann_solver(),
        point_source=elastic.point_source(),
        point_source_locations=elastic.init_point_source(),
    )

    theSolver.add_includes(
        "applications/exaseis/riemann-solvers/ElasticRiemannSolver.h",
        "peano4/sfc/ActiveCurve.h",
    )

    project.add_solver(theSolver)

project.output.makefile.add_include_directory("../..")

project.couple(hpSolver, lpSolver)

if args.use_tracers:
    tracer_particles = project.add_tracer(name="Tracer", particle_attributes=12)
    tracer_particles.insert_by_coordinates(
        [
            [0.000, 0.0, 0.693],
            [0.000, 0.0, 5.543],
            [0.000, 0.0, 10.392],
            [0.490, 0.0, 0.490],
            [3.919, 0.0, 3.919],
            [7.348, 0.0, 7.3480],
            [0.577, 0.0, 0.384],
            [4.612, 0.0, 3.075],
            [8.647, 0.0, 5.7640],
        ]
    )
    tracer_particles.dump_into_database(
        filename="LOH1-" + hpSolver.name,
        time_delta_between_two_snapshots=0.01,
        output_precision=10,
    )
    hpSolver.trace(
        tracer_particles,
        exahype2.particles.Forces(
            interpolation_scheme=2,
            integration_scheme=0,
            force_method=0,
            fields_to_interpolate="0,1,2,3,4,5,6,7,8,9,10,11",
        ),
        initialisation=False,
    )

project.generate_and_build()
