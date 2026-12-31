# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import exahype2


def generate_particles_in_plume(
    file_path: str = "InitTracers.dat",
    particles_per_row: int = 8,
    particles_per_column: int = 8,
    x_min: float = 0.46,
    x_max: float = 0.54,
    y_min: float = 0.11,
    y_max: float = 0.29,
    round_decimals: int = 6,
):
    if particles_per_row < 1 or particles_per_column < 1:
        raise ValueError(
            f"Terminated because the plume has {particles_per_row} x {particles_per_column} particles. Pass at least one particle per axis"
        )
    if x_min > x_max:
        raise ValueError(
            f"Terminated because the left edge {x_min} of the plume lies right of its right edge {x_max}. Swap them"
        )
    if y_min > y_max:
        raise ValueError(
            f"Terminated because the lower edge {y_min} of the plume lies above its upper edge {y_max}. Swap them"
        )

    if particles_per_row == 1:
        x_values = [round((x_min + x_max) / 2.0, round_decimals)]
    else:
        x_step = (x_max - x_min) / (particles_per_row - 1)
        x_values = [
            round(x_min + i * x_step, round_decimals) for i in range(particles_per_row)
        ]

    if particles_per_column == 1:
        y_values = [round((y_min + y_max) / 2.0, round_decimals)]
    else:
        y_step = (y_max - y_min) / (particles_per_column - 1)
        y_values = [
            round(y_min + j * y_step, round_decimals)
            for j in range(particles_per_column)
        ]

    with open(file_path, "w") as file:
        for x in x_values:
            for y in y_values:
                file.write(f"{x:.{round_decimals}f} {y:.{round_decimals}f}\n")

    number_of_particles = particles_per_row * particles_per_column
    print(
        f"Generated {number_of_particles} particles in the plume and wrote them to the file '{file_path}'"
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
        "-integ", "--integration", choices=integration_schemes.keys(), default="RK4"
    )
    parser.add_argument("-et", "--end-time", type=float, default=3.0)
    parser.add_argument("-dofs", "--degrees-of-freedom", type=int, default=16)
    parser.add_argument("-l", "--grid-levels", type=int, default=3)
    args = parser.parse_args()
    return args


args = parse_arguments()

project = exahype2.Project(
    namespace=["examples", "exahype2", "fv"],
    project_name="TracersVolcanicPlumeRise",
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
        f"Terminated because the volcanic plume cannot run in {project.dimensions}D. Pass --dimensions 2"
    )

initial_conditions = """
  constexpr double PlumeCentreX = DomainSize[0] * 0.5;
  constexpr double PlumeWidth   = DomainSize[0] * 0.1;
  constexpr double PlumeBaseY   = DomainSize[1] * 0.1;
  constexpr double PlumeTopY    = DomainSize[1] * 0.3;

  const bool inPlumeColumn =
      (x(0) >= PlumeCentreX - PlumeWidth / 2.0) and
      (x(0) <= PlumeCentreX + PlumeWidth / 2.0);

  const bool inPlume = inPlumeColumn and
                       (x(1) >= PlumeBaseY) and
                       (x(1) <= PlumeTopY);

  // Adds the weight of the fluid above, because the resting ambient fluid would otherwise start to move.
  double localPressure = 0.0;

  if (inPlumeColumn) {
    if (x(1) >= PlumeTopY) {
      localPressure = P0 + GRAVITY * (DomainSize[1] - x(1)) * RHO_AMBIENT;
    } else if (x(1) < PlumeBaseY) {
      localPressure = P0 +
              GRAVITY * (DomainSize[1] - PlumeTopY) * RHO_AMBIENT +
              GRAVITY * (PlumeTopY - PlumeBaseY) * RHO_HOT +
              GRAVITY * (PlumeBaseY - x(1)) * RHO_AMBIENT;
    } else {
      localPressure = P0 +
              GRAVITY * (DomainSize[1] - PlumeTopY) * RHO_AMBIENT +
              GRAVITY * (PlumeTopY - x(1)) * RHO_HOT;
    }
  } else {
    localPressure = P0 + GRAVITY * (DomainSize[1] - x(1)) * RHO_AMBIENT;
  }

  const double localEnergy = localPressure / (GAMMA - 1.0);

  // Orders the unknowns as density, x momentum, y momentum and total energy.
  Q[0] = inPlume ? RHO_HOT : RHO_AMBIENT;
  Q[1] = 0.0;
  Q[2] = 0.0;
  Q[3] = localEnergy;
"""

boundary_conditions = """
  if (x(1) >= DomainSize[1] - 0.001) {
    Qoutside[0] = RHO_AMBIENT;
    Qoutside[1] = 0.0;
    Qoutside[2] = 0.0;
    Qoutside[3] = P0 / (GAMMA - 1.0);
  } else if (x(1) <= DomainOffset[1] + 0.001) {
    Qoutside[0] = Qinside[0];
    Qoutside[1] = Qinside[1];
    Qoutside[2] = -Qinside[2];
    Qoutside[3] = Qinside[3];
  } else if (x(0) <= DomainOffset[0] + 0.001 or x(0) >= DomainSize[0] - 0.001) {
    Qoutside[0] = Qinside[0];
    Qoutside[1] = Qinside[1];
    Qoutside[2] = Qinside[2];
    Qoutside[3] = Qinside[3];
  }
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

source_term = """
  S[0] = 0.0;
  S[1] = 0.0;
  S[2] = -GRAVITY * Q[0];
  S[3] = -GRAVITY * Q[2];
"""

fv_solver = exahype2.fv.Solver(
    name="FVSolver",
    volumes_per_axis=args.degrees_of_freedom,
    unknowns={"rho": 1, "rhoU": 1, "rhoV": 1, "rhoE": 1},
    auxiliary_variables=0,
    time_stepping=exahype2.TimeStepping.Adaptive(0.4),
    scheme=exahype2.fv.Godunov(),
)

fv_solver.set_pde_terms(
    initial_condition=initial_conditions,
    boundary_conditions=boundary_conditions,
    max_eigenvalue=max_eigenvalue,
    flux=flux,
    source=source_term,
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

generate_particles_in_plume(
    file_path="InitTracers.dat",
    particles_per_row=8,
    particles_per_column=8,
    x_min=0.46,
    x_max=0.54,
    y_min=0.11,
    y_max=0.29,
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
project.output.makefile.add_compile_definition("GRAVITY=2.0")
project.output.makefile.add_compile_definition("P0=1.0")
project.output.makefile.add_compile_definition("RHO_AMBIENT=1.0")
project.output.makefile.add_compile_definition("RHO_HOT=0.05")
project.generate_and_build()
