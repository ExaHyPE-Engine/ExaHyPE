# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import argparse
import os
import sys

import exahype2

sys.path.insert(0, os.path.abspath("../curvilinear"))

import curvilinear_elastic
import pml_elastic

sys.path.insert(0, os.path.abspath(".."))
import scenario

available_scenarios = {"LOH1": scenario.LOH1(), "Zugspitze": scenario.Zugspitze()}


def parse_arguments():
    parser = argparse.ArgumentParser(add_help=False, allow_abbrev=False)
    parser.add_argument(
        "-h",
        "--help",
        action="store_true",
        help="Shows this help message and continues with the project help",
    )
    parser.add_argument(
        "-s", "--scenario", choices=available_scenarios.keys(), default="LOH1"
    )
    parser.add_argument("-et", "--end-time", type=float, default=None)
    parser.add_argument("-dofs", "--degrees-of-freedom", type=int, default=5)
    parser.add_argument("-l", "--grid-levels", type=int, default=None)
    parser.add_argument("-p", "--precision", type=str, default="fp64")
    parser.add_argument(
        "-ut", "--use-tracers", action=argparse.BooleanOptionalAction, default=True
    )
    args, _ = parser.parse_known_args()
    if args.help:
        parser.print_help()
        print()
    return args


args = parse_arguments()
my_scenario = available_scenarios[args.scenario]
order = args.degrees_of_freedom
end_time = my_scenario.end_time if args.end_time is None else args.end_time

my_scenario.generate_required_files()

project = exahype2.Project(
    ["applications", "exahype2", "exaseis"],
    "PML",
    dimensions=3,
    offset=my_scenario.domain_offset,
    size=my_scenario.domain_size,
    periodic_bc=[False, False, False],
    executable="ExaSeis",
    min_end_time=end_time,
    max_end_time=end_time,
    min_grid_levels=args.grid_levels,
    max_grid_levels=args.grid_levels,
)
if project.dimensions != 3:
    raise ValueError(
        "Terminated because the PML ExaSeis application runs in 3D and the value of "
        f"--dimensions is {project.dimensions}. Pass --dimensions 3"
    )

theSolver = exahype2.dg.ader.Solver(
    name="ElasticSolver",
    order=order,
    unknowns={"v": 3, "sigma": 6, "pml": 27},
    auxiliary_variables={
        "rho": 1,
        "cp": 1,
        "cs": 1,
        "pmlDamping": 3,
        "jacobian": 1,
        "metricDerivative": 9,
        "curveGrid": 3,
    },
    time_stepping=exahype2.TimeStepping.Adaptive(0.9),
    basis=exahype2.dg.GaussLobatto,
    linear=True,
    precision=args.precision,
    point_sources=1,
    initialise_patches=True,
)

theSolver.set_pde_terms(
    initial_condition=curvilinear_elastic.initial(my_scenario.initial_conditions())
    + pml_elastic.initial(),
    boundary_conditions=curvilinear_elastic.boundary(),
    max_eigenvalue=curvilinear_elastic.eigenvalue(),
    refinement_criterion=curvilinear_elastic.refinement_criterion(),
    flux=pml_elastic.flux(),
    ncp=pml_elastic.ncp(),
    material_parameters=pml_elastic.multiplyMaterialParameterMatrix(),
    riemann_solver=pml_elastic.riemann_solver(),
    source=pml_elastic.algebraic_source(),
    point_source=my_scenario.point_source(),
    point_source_locations=my_scenario.init_point_source(),
)

theSolver.add_definitions(curvilinear_elastic.abstractUserDefinitions())
theSolver.add_declarations(curvilinear_elastic.abstractDeclarations())
theSolver.on_start_grid_initialisation(
    curvilinear_elastic.init_grid_step_implementation(
        my_scenario.domain_perturbations()
    )
)
theSolver.add_includes(*pml_elastic.userIncludes())
project.add_constant("PMLTop", 1, "int")
pml_elastic.add_constants(project)

project.add_solver(theSolver)
project.output.makefile.add_include_directory("../../..")

if args.use_tracers:
    tracer_particles = project.add_tracer(
        name="Tracer", particle_attributes=theSolver.state.unknowns
    )
    # Inverts the curvilinear mapping, because the solver reads the tracers at mesh positions.
    tracer_particles.insert_by_coordinates(
        my_scenario.tracer_coordinates, transform="invertProjection"
    )
    tracer_particles.dump_into_database(
        filename=args.scenario + "-o" + str(order) + "-" + str(args.precision),
        time_delta_between_two_snapshots=0.01,
        output_precision=10,
    )
    theSolver.trace(
        tracer_particles,
        exahype2.particles.Forces(
            interpolation_scheme=2,
            integration_scheme=0,
            force_method=0,
            fields_to_interpolate=",".join(
                str(field) for field in range(theSolver.state.unknowns)
            ),
        ),
        initialisation=False,
    )

project.generate_and_build()
