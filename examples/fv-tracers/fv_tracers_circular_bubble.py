# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import random

import exahype2


def generate_random_particles(
    file_path, number_of_particles=10, domain_min=0.1, domain_max=0.9
):
    # Fixes the seed because two generations would otherwise give different simulations.
    generator = random.Random(0)
    particles = []

    for _ in range(number_of_particles):
        x = round(generator.uniform(domain_min, domain_max), 2)
        y = round(generator.uniform(domain_min, domain_max), 2)
        particles.append((x, y))

    particles.sort(key=lambda p: p[0])

    with open(file_path, "w") as file:
        for x, y in particles:
            file.write(f"{x:.2f} {y:.2f}\n")

    print(
        f"Generated {number_of_particles} particles in the domain [{domain_min}, {domain_max}] and wrote them to the file '{file_path}'"
    )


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
    parser = exahype2.ArgumentParser()
    parser.add_argument(
        "-interp",
        "--interpolation",
        choices=interpolation_methods.keys(),
        default="Constant",
    )
    parser.add_argument(
        "-integ",
        "--integration",
        choices=integration_schemes.keys(),
        default="SemiEuler",
    )
    parser.add_argument("-et", "--end-time", type=float, default=1.0)
    parser.add_argument("-dofs", "--degrees-of-freedom", type=int, default=16)
    parser.add_argument("-l", "--grid-levels", type=int, default=3)
    args = parser.parse_args()
    return args


args = parse_arguments()

project = exahype2.Project(
    namespace=["examples", "exahype2", "fv"],
    project_name="TracersCircularBubble",
    dimensions=2,
    size=[1.0, 1.0, 1.0],
    offset=[0.0, 0.0, 0.0],
    periodic_bc=[False, False, False],
    min_end_time=args.end_time,
    max_end_time=args.end_time,
    min_grid_levels=args.grid_levels,
    max_grid_levels=args.grid_levels,
)

if project.dimensions != 2:
    raise ValueError(
        f"Terminated because the circular bubble cannot run in {project.dimensions}D. Pass --dimensions 2"
    )

initial_conditions = """
  Q[Shortcuts::rho]  = 1.0;
  Q[Shortcuts::rhoU] = 0.0;
  Q[Shortcuts::rhoV] = 0.0;
  Q[Shortcuts::rhoE] = ((std::sqrt(std::pow(0.5 - x(0), 2) + std::pow(0.5 - x(1), 2)) < 0.2) ? (1.1) : (1.0));
"""

boundary_conditions = """
  Qoutside[Shortcuts::rho]  = Qinside[Shortcuts::rho];
  Qoutside[Shortcuts::rhoU] = -Qinside[Shortcuts::rhoU];
  Qoutside[Shortcuts::rhoV] = -Qinside[Shortcuts::rhoV];
  Qoutside[Shortcuts::rhoE] = Qinside[Shortcuts::rhoE];
"""

compute_primitive_variables = r"""
  const auto inverseDensity = 1.0 / Q[Shortcuts::rho];
  const auto u0 = Q[Shortcuts::rhoU] * inverseDensity;
  const auto u1 = Q[Shortcuts::rhoV] * inverseDensity;

  const auto squareOfU0      = tarch::la::productRoundedOnce(u0, u0);
  const auto squareOfU1      = tarch::la::productRoundedOnce(u1, u1);
  const auto velocitySquared = squareOfU0 + squareOfU1;

  const auto normalVelocity = Q[Shortcuts::rhoU + normal] * inverseDensity;
  const auto internalEnergy = Q[Shortcuts::rhoE] - 0.5 * Q[Shortcuts::rho] * velocitySquared;
  const auto p = (GAMMA - 1.0) * internalEnergy;
"""

max_eigenvalue = rf"""
  {compute_primitive_variables}
  const auto soundSpeed = std::sqrt(GAMMA * p * inverseDensity);
  auto result = std::fmax(0.0, std::fabs(normalVelocity - soundSpeed));
  result = std::fmax(result, std::fabs(normalVelocity + soundSpeed));
  return result;
"""

flux = rf"""
  {compute_primitive_variables}

  F[Shortcuts::rho] = Q[Shortcuts::rhoU + normal];

  F[Shortcuts::rhoU] = Q[Shortcuts::rhoU] * normalVelocity;
  F[Shortcuts::rhoV] = Q[Shortcuts::rhoV] * normalVelocity;

  F[Shortcuts::rhoU + normal] += p;

  F[Shortcuts::rhoE] = (Q[Shortcuts::rhoE] + p) * normalVelocity;
"""

fv_solver = exahype2.fv.Solver(
    name="FVSolver",
    volumes_per_axis=args.degrees_of_freedom,
    unknowns={"rho": 1, "rhoU": 1, "rhoV": 1, "rhoE": 1},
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
        "d": 1,
    }
}

tracer_particles = project.add_tracer(
    name="Tracers", particle_attributes=tracer_attributes
)

generate_random_particles(
    "InitTracers.dat", number_of_particles=100, domain_min=0.1, domain_max=0.9
)
tracer_particles.insert_from_file("InitTracers.dat", scale_factor=1.0)

fv_solver.trace(
    tracer_particles,
    forces=exahype2.particles.Forces(
        integration_scheme=integration_schemes[args.integration],
        interpolation_scheme=interpolation_methods[args.interpolation],
    ),
)

project.output.makefile.add_compile_definition("GAMMA=1.4")
project.generate_and_build()
