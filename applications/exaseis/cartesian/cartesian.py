# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import argparse

import elastic

import exahype2


def parse_arguments():
    parser = argparse.ArgumentParser(add_help=False, allow_abbrev=False)
    parser.add_argument(
        "-h",
        "--help",
        action="store_true",
        help="Shows this help message and continues with the project help",
    )
    parser.add_argument("-et", "--end-time", type=float, default=2.0)
    parser.add_argument("-dofs", "--degrees-of-freedom", type=int, default=5)
    parser.add_argument("-l", "--grid-levels", type=int, default=None)
    parser.add_argument("-p", "--precision", type=str, default="float")
    parser.add_argument(
        "-lob",
        "--lobatto",
        action="store_true",
        help="Uses Gauss-Lobatto quadrature nodes in place of Gauss-Legendre nodes",
    )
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
    ["applications", "exahype2", "exaseis"],
    "Cartesian",
    dimensions=3,
    offset=[-4.5, 0.0, -4.5],  # kilometres
    size=[9.0, 9.0, 9.0],  # kilometres
    periodic_bc=[False, False, False],
    executable="ExaSeis",
    min_end_time=args.end_time,
    max_end_time=args.end_time,
    min_grid_levels=args.grid_levels,
    max_grid_levels=args.grid_levels,
)
if project.dimensions != 3:
    raise ValueError(
        "Terminated because the Cartesian ExaSeis application runs in 3D and the value of "
        f"--dimensions is {project.dimensions}. Pass --dimensions 3"
    )

theSolver = exahype2.dg.ader.Solver(
    name="elastic",
    order=order,
    unknowns={"v": 3, "sigma": 6},
    auxiliary_variables={"rho": 1, "cp": 1, "cs": 1},
    time_stepping=exahype2.TimeStepping.Adaptive(0.9),
    basis=exahype2.dg.GaussLobatto if args.lobatto else exahype2.dg.GaussLegendre,
    linear=True,
    precision=args.precision,
    point_sources=1,
)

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

theSolver.add_includes("applications/exaseis/riemann-solvers/ElasticRiemannSolver.h")

project.add_solver(theSolver)
project.output.makefile.add_include_directory("../../..")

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
        filename="LOH1",
        time_delta_between_two_snapshots=0.01,
        output_precision=10,
    )
    theSolver.trace(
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
