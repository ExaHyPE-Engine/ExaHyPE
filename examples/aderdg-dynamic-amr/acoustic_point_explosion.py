# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import exahype2


def parse_arguments():
    parser = exahype2.ArgumentParser()
    parser.add_argument("-et", "--end-time", type=float, default=2.0)
    parser.add_argument("-dofs", "--degrees-of-freedom", type=int, default=4)
    parser.add_argument("-l", "--grid-levels", type=int, default=None)
    parser.add_argument("-lmin", "--min-grid-levels", type=int, default=2)
    parser.add_argument("-lmax", "--max-grid-levels", type=int, default=4)
    args = parser.parse_args()
    if args.grid_levels is not None:
        args.min_grid_levels = args.grid_levels
        args.max_grid_levels = args.grid_levels
    return args


args = parse_arguments()

project = exahype2.Project(
    namespace=["examples", "exahype2", "aderdg"],
    project_name="AcousticPointExplosion",
    dimensions=2,
    size=[2.0, 2.0, 2.0],
    offset=[-1.0, -1.0, -1.0],
    periodic_bc=[False, False, False],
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

solver.set_pde_terms(
    initial_condition="""
  Q = {};
""",
    boundary_conditions="""
  Qoutside           = Qinside;
  Qoutside.u(normal) = -Qinside.u(normal);
""",
    refinement_criterion="""
  // Refines around the source during its pulse, because the solution is still zero when the pulse starts.
  constexpr double SourcePeakTime   = 0.1;
  constexpr double SourcePulseWidth = 0.03;
  static constexpr tarch::la::Vector<DIMENSIONS, double> SourceLocation(-0.7);
  if (t < SourcePeakTime + 5.0 * SourcePulseWidth
      and tarch::la::norm2(x - SourceLocation) < 0.2 + tarch::la::norm2(h)) {
    return ::exahype2::RefinementCommand::Refine;
  }
  return ::exahype2::refineOnDetail(
    Q,
    Quadrature<double>::getQuadraturePoints(),
    1.0e-2,
    ::exahype2::DefaultCoarsenSafetyFactor,
    [](const auto& state) { return 1.0 + state.p; },
    [](const auto& state) {
      const double velocitySquared = tarch::la::norm2Squared(state.u);
      return 1.0 + RHO * WAVE_SPEED * std::sqrt(velocitySquared);
    }
  );
""",
    max_eigenvalue="return WAVE_SPEED;",
    flux="""
  constexpr double K0 = RHO * WAVE_SPEED * WAVE_SPEED;

  F.p         = K0 * Q.u(normal);
  F.u         = 0.0;
  F.u(normal) = (1.0 / RHO) * Q.p;
""",
    point_source="""
  constexpr double SourcePeakTime   = 0.1;
  constexpr double SourcePulseWidth = 0.03;
  forceVector   = {};
  forceVector.p = std::exp(
    -(t - SourcePeakTime) * (t - SourcePeakTime) / (2.0 * SourcePulseWidth * SourcePulseWidth)
  );
""",
    # Places the source on the diagonal of the domain, because the reflections at the walls would otherwise break the symmetry between the axes.
    point_source_locations="""
  location[0] = -0.7;
""",
)

project.add_solver(solver)

project.output.makefile.add_compile_definition("RHO=1.0")
project.output.makefile.add_compile_definition("WAVE_SPEED=1.0")
project.generate_and_build()
