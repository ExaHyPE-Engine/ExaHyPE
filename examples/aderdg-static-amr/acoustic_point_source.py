# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import exahype2


def parse_arguments():
    parser = exahype2.ArgumentParser()
    parser.add_argument("-et", "--end-time", type=float, default=0.5)
    parser.add_argument("-dofs", "--degrees-of-freedom", type=int, default=4)
    parser.add_argument("-l", "--grid-levels", type=int, default=None)
    parser.add_argument("-lmin", "--min-grid-levels", type=int, default=2)
    parser.add_argument("-lmax", "--max-grid-levels", type=int, default=3)
    parser.add_argument(
        "--periodic-axes",
        nargs="*",
        choices=["x", "y", "z"],
        default=[],
        help="Axes with periodic boundaries (default: none)",
    )
    args = parser.parse_args()
    if args.grid_levels is not None:
        args.min_grid_levels = args.grid_levels
        args.max_grid_levels = args.grid_levels
    return args


args = parse_arguments()

project = exahype2.Project(
    namespace=["examples", "exahype2", "aderdg"],
    project_name="AcousticPointSource",
    dimensions=3,
    size=[2.0, 2.0, 2.0],
    offset=[-1.0, -1.0, -1.0],
    periodic_bc=[axis in args.periodic_axes for axis in "xyz"],
    min_end_time=args.end_time,
    max_end_time=args.end_time,
    min_grid_levels=args.min_grid_levels,
    max_grid_levels=args.max_grid_levels,
)

solver = exahype2.dg.ader.Solver(
    name="ADERDGSolver",
    order=(args.degrees_of_freedom - 1),
    unknowns={"p": 1, "u": project.dimensions},
    auxiliary_variables=0,
    time_stepping=exahype2.TimeStepping.Adaptive(0.9),
    linear=True,
    number_of_point_sources=1,
)

refinement_criterion = """
  constexpr double RefinedRadius = 0.35;
  tarch::la::Vector<DIMENSIONS, double> distance = x - parameters.sourceLocation;
  for (int axis = 0; axis < DIMENSIONS; axis++) {
    if (((PERIODIC_AXES >> axis) & 1) != 0) {
      // Takes the shorter way through a periodic boundary, because the cells at both ends of the axis are neighbours.
      distance(axis) -= DomainSize(axis) * std::round(distance(axis) / DomainSize(axis));
    }
  }
  const double cellReach = 0.5 * tarch::la::norm2(h);

  auto result = ::exahype2::RefinementCommand::Keep;
  if (tarch::la::norm2(distance) - cellReach < RefinedRadius) {
    result = ::exahype2::RefinementCommand::Refine;
  }
  return result;
"""

point_source = """
  forceVector[Shortcuts::p] = std::exp(-(t - PEAK_TIME) * (t - PEAK_TIME) / (2.0 * PULSE_WIDTH * PULSE_WIDTH));
  for (int axis = 0; axis < DIMENSIONS; axis++) {
    forceVector[Shortcuts::u + axis] = 0.0;
  }
"""

# Takes the pressure from Pierce, https://doi.org/10.1007/978-3-030-11214-1 (p. 187, Eq. 4.3.8),
# with the mass source dm_S/dt = s / c^2, and the velocity from rho du/dt = -grad p (p. 16,
# Eq. 1.5.3b).
analytical_solution = """
  constexpr double Spreading = 4.0 * std::numbers::pi * WAVE_SPEED * WAVE_SPEED;

  for (int unknown = 0; unknown < NumberOfUnknowns; unknown++) {
    solution[unknown] = 0.0;
  }
  // Adds the nearest image of the source behind every boundary, because a wall reflects the waves and a periodic
  // boundary lets them in at the other end, which is exact until a wave has crossed the whole domain.
  peano4::dForEach(3, [&](const tarch::la::Vector<DIMENSIONS, int>& image) {
    tarch::la::Vector<DIMENSIONS, double> distance = x - parameters.sourceLocation;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      if (((PERIODIC_AXES >> axis) & 1) != 0) {
        distance(axis) -= (image(axis) - 1) * DomainSize(axis);
      } else if (image(axis) != 1) {
        distance(axis) =
          x(axis) + parameters.sourceLocation(axis) - 2.0 * DomainOffset(axis) - image(axis) * DomainSize(axis);
      }
    }

    const double r     = tarch::la::norm2(distance);
    const double tau   = t - r / WAVE_SPEED;
    const double s     = std::exp(-(tau - PEAK_TIME) * (tau - PEAK_TIME) / (2.0 * PULSE_WIDTH * PULSE_WIDTH));
    const double ds    = -(tau - PEAK_TIME) / (PULSE_WIDTH * PULSE_WIDTH) * s;
    const double scale = 1.0 / (Spreading * r);

    solution[Shortcuts::p] += scale * ds;
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      solution[Shortcuts::u + axis] += scale / RHO * (ds / WAVE_SPEED + s / r) * distance(axis) / r;
    }
  });
"""

flux = """
  constexpr double K0 = RHO * WAVE_SPEED * WAVE_SPEED;

  F[Shortcuts::p] = K0 * Q[Shortcuts::u + normal];
  for (int axis = 0; axis < DIMENSIONS; axis++) {
    F[Shortcuts::u + axis] = 0.0;
  }
  F[Shortcuts::u + normal] = (1.0 / RHO) * Q[Shortcuts::p];
"""

solver.set_pde_terms(
    initial_condition="""
  Q[Shortcuts::p] = 0.0;
  for (int axis = 0; axis < DIMENSIONS; axis++) {
    Q[Shortcuts::u + axis] = 0.0;
  }
""",
    boundary_conditions="""
  Qoutside[Shortcuts::p] = Qinside[Shortcuts::p];
  for (int axis = 0; axis < DIMENSIONS; axis++) {
    Qoutside[Shortcuts::u + axis] = Qinside[Shortcuts::u + axis];
  }
  Qoutside[Shortcuts::u + normal] = -Qinside[Shortcuts::u + normal];
""",
    refinement_criterion=refinement_criterion,
    max_eigenvalue="return WAVE_SPEED;",
    flux=flux,
    point_source=point_source,
    point_source_locations="""
  for (int axis = 0; axis < DIMENSIONS; axis++) {
    location[0][axis] = parameters.sourceLocation(axis);
  }
""",
    analytical_solution=analytical_solution,
)

solver.measure_error(file="Error", every=args.end_time / 10.0, unknowns="p")

project.add_solver(solver)
project.add_runtime_parameter(
    "sourceLocation", ("double", project.dimensions), [0.1] * project.dimensions
)

project.output.makefile.add_compile_definition("RHO=1.0")
project.output.makefile.add_compile_definition("WAVE_SPEED=1.0")
project.output.makefile.add_compile_definition("PEAK_TIME=0.25")
project.output.makefile.add_compile_definition("PULSE_WIDTH=0.05")
project.output.makefile.add_compile_definition(
    f"PERIODIC_AXES={project.periodic_boundaries_mask}"
)
project.generate_and_build()
