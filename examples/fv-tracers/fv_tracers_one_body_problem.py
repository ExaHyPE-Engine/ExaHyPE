# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
"""Tests the convergence of the time integration of tracers on a circular orbit."""

import argparse

from pathlib import Path

import exahype2

interpolation_methods = {
    "None": 0,
    "Constant": 1,
    "Linear": 2,
}
integration_schemes = {
    "Static": 0,
    "Euler": 1,
    "SemiEuler": 2,
    "Verlet": 3,
    "Midpoint": 4,
    "RK3": 5,
    "RK4": 6,
}


def parse_arguments():
    parser = argparse.ArgumentParser(add_help=False, allow_abbrev=False)
    parser.add_argument(
        "-h",
        "--help",
        action="store_true",
        help="Shows this help message and continues with the project help",
    )
    parser.add_argument(
        "-interp",
        "--interpolation",
        choices=interpolation_methods.keys(),
        default="None",
    )
    parser.add_argument(
        "-integ", "--integration", choices=integration_schemes.keys(), default="Euler"
    )
    parser.add_argument("-et", "--end-time", type=float, default=2.0)
    parser.add_argument("-dofs", "--degrees-of-freedom", type=int, default=16)
    parser.add_argument("-l", "--grid-levels", type=int, default=3)
    args, _ = parser.parse_known_args()
    if args.help:
        parser.print_help()
        print()
    return args


args = parse_arguments()

project = exahype2.Project(
    namespace=["examples", "exahype2", "fv"],
    project_name="TracersOneBodyProblem",
    dimensions=2,
    size=[3.0, 3.0, 3.0],
    offset=[0.0, 0.0, 0.0],
    periodic_bc=[False, False, False],
    min_end_time=args.end_time,
    max_end_time=args.end_time,
    min_grid_levels=args.grid_levels,
    max_grid_levels=args.grid_levels,
)

if project.dimensions != 2:
    raise ValueError(
        "Terminated because the one-body tracer test runs in 2D and the value of "
        f"--dimensions is {project.dimensions}. Pass --dimensions 2"
    )

initial_conditions = """
  for (int i = 0; i < NumberOfUnknowns + NumberOfAuxiliaryVariables; i++) {
    Q[i] = 0.0;
  }
"""

boundary_conditions = """
  for (int i = 0; i < NumberOfUnknowns + NumberOfAuxiliaryVariables; i++) {
    Qoutside[i] = Qinside[i];
  }
"""

flux = """
  for (int i = 0; i < NumberOfUnknowns; i++) {
    F[i] = 0.0;
  }
"""

max_eigenvalue = """
  return 1.0;
"""

analytical_solution = """
  constexpr double GravitationalParameter = 10.0;

  constexpr double CentreX = 1.5;
  constexpr double CentreY = 1.5;

  constexpr double StartX = 2.0;
  constexpr double StartY = 2.0;

  const double r = sqrt(pow(StartX - CentreX, 2) + pow(StartY - CentreY, 2));
  const double omega = sqrt(GravitationalParameter / (r * r * r));

  const double mass = 1.0;

  const double angle = atan2(StartY - CentreY, StartX - CentreX) + omega * t;

  solution[0] = CentreX + r * cos(angle); // x
  solution[1] = CentreY + r * sin(angle); // y

  solution[5] = -r * omega * sin(angle); // vx
  solution[6] =  r * omega * cos(angle); // vy

  solution[7] = -GravitationalParameter / (r * r * r) * (solution[0] - CentreX); // ax
  solution[8] = -GravitationalParameter / (r * r * r) * (solution[1] - CentreY); // ay

  solution[2] = 0.0;  // rho
  solution[3] = 0.0;  // fluid_u
  solution[4] = 0.0;  // fluid_v
  solution[9] = mass; // m
"""

fv_solver = exahype2.fv.Solver(
    name="FVSolver",
    patch_size=args.degrees_of_freedom,
    unknowns=2,
    auxiliary_variables=0,
    time_stepping=exahype2.TimeStepping.Adaptive(0.5),
    scheme=exahype2.fv.Godunov(),
)

fv_solver.set_pde_terms(
    initial_condition=initial_conditions,
    boundary_conditions=boundary_conditions,
    max_eigenvalue=max_eigenvalue,
    flux=flux,
)

project.add_solver(fv_solver)

tracer_attributes = {
    "unknowns": {
        "rho": 1,
        "fluid_u": 1,
        "fluid_v": 1,
        "u": 1,
        "v": 1,
        "a_x": 1,
        "a_y": 1,
        "m": 1,
    }
}

tracer_particles = project.add_tracer(
    name="Tracers", particle_attributes=tracer_attributes
)

tracer_particles.insert_with_data(
    """
  {2.0, 2.0, 0.0, 0.0, 0.0, -2.65914794847249380538e+00, 2.65914794847249424947e+00, -1.41421356237309474579e+01, -1.41421356237309474579e+01, 1.0}
""",
    unknowns_per_particle=len(tracer_attributes["unknowns"]),
)

fv_solver.trace(
    tracer_particles,
    forces=exahype2.particles.Forces(
        integration_scheme=integration_schemes[args.integration],
        # Adds the gravity of a mass at the centre of the domain.
        force_method="1",
        interpolation_scheme=interpolation_methods[args.interpolation],
    ),
)

fv_solver.set_pde_terms(particle_analytical_solution=analytical_solution)
fv_solver.measure_particle_error(tracer_particles, file="Error_" + Path(__file__).name)

project.generate_and_build()
