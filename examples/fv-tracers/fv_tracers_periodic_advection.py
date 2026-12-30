# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import exahype2


def parse_arguments():
    available_precisions = ["float", "double"]
    parser = exahype2.ArgumentParser()
    parser.add_argument(
        "-pr", "--precision", choices=available_precisions, default="double"
    )
    parser.add_argument("-et", "--end-time", type=float, default=0.6)
    parser.add_argument("-dofs", "--degrees-of-freedom", type=int, default=4)
    parser.add_argument("-l", "--grid-levels", type=int, default=3)
    args = parser.parse_args()
    return args


args = parse_arguments()

project = exahype2.Project(
    namespace=["examples", "exahype2", "fv"],
    project_name="TracersPeriodicAdvection",
    dimensions=2,
    size=[1.0, 1.0, 1.0],
    offset=[0.0, 0.0, 0.0],
    periodic_bc=[True, True, False],
    min_end_time=args.end_time,
    max_end_time=args.end_time,
    min_grid_levels=args.grid_levels,
    max_grid_levels=args.grid_levels,
)

if project.dimensions != 2:
    raise ValueError(
        f"Terminated because the periodic advection cannot run in {project.dimensions}D. Pass --dimensions 2"
    )

initial_conditions = """
  Q[0] = 1.0;
  Q[1] = 0.5;
"""

boundary_conditions = """
  for (int i = 0; i < NumberOfUnknowns + NumberOfAuxiliaryVariables; i++) {
    Qoutside[i] = Qinside[i];
  }
"""

fv_solver = exahype2.fv.Solver(
    name="FVSolver",
    volumes_per_axis=args.degrees_of_freedom,
    unknowns={"v": project.dimensions},
    auxiliary_variables=0,
    time_stepping=exahype2.TimeStepping.Adaptive(0.5),
    scheme=exahype2.fv.Godunov(),
    precision=args.precision,
)

fv_solver.set_pde_terms(
    initial_condition=initial_conditions,
    boundary_conditions=boundary_conditions,
    flux="""
  for (int i = 0; i < NumberOfUnknowns; i++) {
    F[i] = 0.0;
  }
  F[normal] = Q[normal];
""",
    max_eigenvalue="return 1.0;",
)

project.add_solver(fv_solver)

tracers = project.add_tracer(
    name="Tracers",
    particle_attributes={
        "unknowns": {
            "rho": 1,
            "fluid_u": 1,
            "fluid_v": 1,
            "u": 1,
            "v": 1,
            "a_x": 1,
            "a_y": 1,
            "d": 1,
        }
    },
)

# Starts close to the right and the upper boundary, because the tracers have to cross them during
# the run.
tracers.insert_by_coordinates([[0.9, 0.5, 0.0], [0.5, 0.9, 0.0], [0.7, 0.8, 0.0]])

fv_solver.trace(
    tracers,
    forces=exahype2.particles.Forces(
        interpolation_scheme=2,
        integration_scheme=1,
        force_method=0,
        # Overwrites the velocity of each tracer with that of the fluid, because a tracer without
        # forces would otherwise stay at rest.
        fields_to_interpolate="3,4",
    ),
)

project.generate_and_build()
