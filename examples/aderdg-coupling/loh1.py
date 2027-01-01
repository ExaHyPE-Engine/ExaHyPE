# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import argparse
import os
import sys

import exahype2

sys.path.insert(0, os.path.abspath("../../applications/exaseis/cartesian"))
import elastic


def parse_arguments():
    parser = exahype2.ArgumentParser()
    parser.add_argument("-et", "--end-time", type=float, default=0.3)
    parser.add_argument("-dofs", "--degrees-of-freedom", type=int, default=6)
    parser.add_argument("-l", "--grid-levels", type=int, default=None)
    parser.add_argument(
        "-ut", "--use-tracers", action=argparse.BooleanOptionalAction, default=True
    )
    args = parser.parse_args()
    return args


args = parse_arguments()
order = args.degrees_of_freedom - 1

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
        f"Terminated because the LOH.1 benchmark cannot run in {project.dimensions}D. Pass --dimensions 3"
    )

# Places the plane in front of the last layer of cells along the second axis, because each cell belongs to exactly one of the two solvers.
solver_interface_plane = "(DomainOffset(1) + DomainSize(1) - DomainSize(1) / std::pow(peano4::sfc::ActiveCurve::SubdivisionFactor, parameters.minGridLevels))"

high_precision_solver = exahype2.dg.ader.Solver(
    name="hpElastic",
    order=order,
    unknowns={"v": 3, "sigma": exahype2.SymmetricMatrix(3)},
    auxiliary_variables={"rho": 1, "cp": 1, "cs": 1},
    time_stepping=exahype2.TimeStepping.Adaptive(0.9),
    linear=True,
    number_of_point_sources=1,
    precision="fp64",
)
high_precision_solver.restrict_to_cells(f"x(1) < {solver_interface_plane}")

low_precision_solver = exahype2.dg.ader.Solver(
    name="lpElastic",
    order=order,
    unknowns={"v": 3, "sigma": exahype2.SymmetricMatrix(3)},
    auxiliary_variables={"rho": 1, "cp": 1, "cs": 1},
    time_stepping=exahype2.TimeStepping.Adaptive(0.9),
    linear=True,
    number_of_point_sources=1,
    precision="fp32",
)
low_precision_solver.restrict_to_cells(f"x(1) > {solver_interface_plane}")

for solver in [high_precision_solver, low_precision_solver]:
    solver.set_pde_terms(
        initial_condition=elastic.initial(),
        boundary_conditions=elastic.boundary(),
        max_eigenvalue=elastic.eigenvalue(),
        flux=elastic.flux(),
        refinement_criterion=elastic.refinement_criterion(),
        riemann_solver=elastic.riemann_solver(),
        point_source=elastic.point_source(),
        point_source_locations=elastic.init_point_source(),
    )

    solver.add_includes(
        "applications/exaseis/riemann-solvers/ElasticRiemannSolver.h",
        "peano4/sfc/ActiveCurve.h",
    )

    project.add_solver(solver)

project.output.makefile.add_include_directory("../..")

project.couple(high_precision_solver, low_precision_solver)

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
        filename=f"LOH1-{high_precision_solver.name}",
        time_delta_between_two_snapshots=0.01,
        output_precision=10,
    )
    high_precision_solver.trace(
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
