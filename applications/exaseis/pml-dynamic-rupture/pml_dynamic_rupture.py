# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import os
import sys

import exahype2

sys.path.insert(0, os.path.abspath("../curvilinear"))
sys.path.insert(0, os.path.abspath("../pml"))
sys.path.insert(0, os.path.abspath("../dynamic-rupture"))

import curvilinear_elastic
import dynamic_rupture_elastic
import pml_dynamic_rupture_elastic
import pml_elastic

sys.path.insert(0, os.path.abspath(".."))
import scenario

available_scenarios = {
    "TPV5": scenario.TPV5(),
    "TPV6": scenario.TPV6(),
    "TPV16": scenario.TPV16(),
    "TPV26": scenario.TPV26(),
    "TPV28": scenario.TPV28(),
    "TPV29": scenario.TPV29(),
    "TPV34": scenario.TPV34(),
    "Husavik": scenario.Husavik(),
}


def parse_arguments():
    parser = exahype2.ArgumentParser()
    parser.add_argument(
        "-s", "--scenario", choices=available_scenarios.keys(), default="TPV5"
    )
    parser.add_argument("-et", "--end-time", type=float, default=None)
    parser.add_argument("-dofs", "--degrees-of-freedom", type=int, default=6)
    parser.add_argument("-l", "--grid-levels", type=int, default=3)
    parser.add_argument("-p", "--precision", type=str, default="fp64")
    args = parser.parse_args()
    return args


args = parse_arguments()
my_scenario = available_scenarios[args.scenario]
order = args.degrees_of_freedom - 1
end_time = my_scenario.end_time if args.end_time is None else args.end_time

my_scenario.generate_required_files()

project = exahype2.Project(
    ["applications", "exahype2", "exaseis"],
    "PMLDynamicRupture",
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
        f"Terminated because the scenario {args.scenario} cannot run in {project.dimensions}D. Pass --dimensions 3"
    )
dynamic_rupture_elastic.add_runtime_parameters(project)

solver = exahype2.dg.ader.Solver(
    name="ElasticSolver",
    order=order,
    unknowns={"v": 3, "sigma": exahype2.SymmetricMatrix(3), "u": 3, "pml": (3, 9)},
    auxiliary_variables={
        "rho": 1,
        "cp": 1,
        "cs": 1,
        "pmlDamping": 3,
        "jacobian": 1,
        "metricDerivative": (3, 3),
        "curveGrid": 3,
        **my_scenario.auxiliary_variables,
    },
    time_stepping=exahype2.TimeStepping.Adaptive(0.9),
    basis=exahype2.dg.GaussLobatto,
    linear=True,
    precision=args.precision,
    initialise_cells=True,
)

solver.set_pde_terms(
    initial_condition=curvilinear_elastic.initial(my_scenario.initial_conditions())
    + pml_elastic.initial(),
    boundary_conditions=curvilinear_elastic.boundary(),
    max_eigenvalue=curvilinear_elastic.eigenvalue(),
    refinement_criterion=curvilinear_elastic.refinement_criterion(),
    flux=pml_elastic.flux(),
    ncp=pml_elastic.ncp(),
    material_parameters=pml_elastic.material_parameters(),
    riemann_solver=dynamic_rupture_elastic.riemann_solver(),
    source=pml_elastic.algebraic_source()
    + pml_dynamic_rupture_elastic.algebraic_source(),
)

solver.add_declarations(curvilinear_elastic.declarations())
solver.add_definitions(curvilinear_elastic.definitions())
solver.on_start_grid_initialisation(
    dynamic_rupture_elastic.init_grid_step_implementation(
        my_scenario.domain_perturbations()
    )
)
solver.add_includes(*dynamic_rupture_elastic.includes())
project.add_constant("PMLTop", 1, "int")
pml_elastic.add_constants(project)

project.add_solver(solver)
project.output.makefile.add_include_directory("../../..")
project.output.makefile.add_h_file("../DynamicRuptureParameters.h", generated=True)
project.output.makefile.add_h_file("../DynamicRuptureParameters.cpph", generated=True)

filename = f"{args.scenario}-o{order}-{args.precision}"
# Records the velocity, the stress and the displacement, because the other unknowns serve only the absorbing layer.
number_of_recorded_unknowns = 12
recorded_fields = ",".join(str(field) for field in range(number_of_recorded_unknowns))

tracer_particles = project.add_tracer(
    name="Tracer", particle_attributes=number_of_recorded_unknowns
)
tracer_particles.insert_by_coordinates(
    my_scenario.tracer_coordinates, transform="invertProjection"
)
tracer_particles.dump_into_database(
    filename=filename, time_delta_between_two_snapshots=0.01, output_precision=10
)
solver.trace(
    tracer_particles,
    exahype2.particles.Forces(
        interpolation_scheme=2,
        integration_scheme=0,
        force_method=0,
        fields_to_interpolate=recorded_fields,
    ),
    initialisation=False,
)

if my_scenario.fault_coordinates:
    fault_particles = project.add_tracer(
        name="FaultTracer", particle_attributes=number_of_recorded_unknowns
    )
    fault_particles.insert_by_coordinates(
        my_scenario.fault_coordinates, transform="invertProjection"
    )
    # Records differences across the fault, because they are the slip and the slip rate.
    fault_particles.sample_face_traces(
        normal=dynamic_rupture_elastic.fault_normal(),
        position=dynamic_rupture_elastic.fault_position(),
        difference_fields=["u", "v"],
    )
    fault_particles.dump_into_database(
        filename=f"{filename}-fault",
        time_delta_between_two_snapshots=0.01,
        output_precision=10,
    )
    solver.trace(fault_particles, initialisation=False)

solver.plot_faces(dynamic_rupture_elastic.fault_face_predicate())

project.generate_and_build()
