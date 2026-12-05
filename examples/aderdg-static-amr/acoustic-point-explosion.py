# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import argparse

import exahype2


def parse_arguments():
    parser = argparse.ArgumentParser(add_help=False, allow_abbrev=False)
    parser.add_argument(
        "-h",
        "--help",
        action="store_true",
        help="Show this help message and continue with project help.",
    )
    parser.add_argument("-et", "--end-time", type=float, default=0.6)
    parser.add_argument("-dofs", "--degrees-of-freedom", type=int, default=4)
    parser.add_argument("-l", "--grid-levels", type=int, default=None)
    parser.add_argument("-lmin", "--min-grid-levels", type=int, default=2)
    parser.add_argument("-lmax", "--max-grid-levels", type=int, default=3)
    args, _ = parser.parse_known_args()
    if args.grid_levels is not None:
        args.min_grid_levels = args.grid_levels
        args.max_grid_levels = args.grid_levels
    if args.help:
        parser.print_help()
        print()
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
    point_sources=1,
)

refinement_criterion = """
  constexpr double RefinedRadius = 0.35;
  const tarch::la::Vector<DIMENSIONS, double> centre(SOURCE_COORDINATE);
  const double cellReach = 0.5 * tarch::la::norm2(h);

  auto result = ::exahype2::RefinementCommand::Keep;
  if (tarch::la::norm2(x - centre) - cellReach < RefinedRadius) {
    result = ::exahype2::RefinementCommand::Refine;
  }
  return result;
"""

point_source = """
  forceVector[Shortcuts::p] = 0.0;
  for (int d = 0; d < DIMENSIONS; d++) {
    forceVector[Shortcuts::u + d] = 0.0;
  }

  constexpr double PeakTime   = PEAK_TIME;
  constexpr double PulseWidth = PULSE_WIDTH;
  forceVector[Shortcuts::p] = std::exp(-(t - PeakTime) * (t - PeakTime) / (2.0 * PulseWidth * PulseWidth));
"""

# The analytical solution sums the field of the source and of its mirror images at the reflecting walls
# x(d) = -1. It misses the reflections at the walls x(d) = 1. The pulse reaches these walls at
# t = (1 - SOURCE_COORDINATE) / WAVE_SPEED. The force starts at exp(-PEAK_TIME^2 / (2 PULSE_WIDTH^2)) < 1e-9,
# and the solution neglects this start value. With s the force and c the wave speed, the pressure in 3D is
# s'(t - r / c) / (4 pi c^2 r). In 2D it is the integral of s'(tau) / (2 pi c sqrt(c^2 (t - tau)^2 - r^2)) over
# tau from zero to t - r / c. The substitution c (t - tau) = r + w^2 removes the singularity of the integrand,
# and Simpson's rule over the support of the pulse integrates it.
analytical_solution = """
  constexpr double SourceCoordinate = SOURCE_COORDINATE;
  constexpr double PeakTime         = PEAK_TIME;
  constexpr double PulseWidth       = PULSE_WIDTH;
  constexpr double Wall             = -1.0;
  constexpr double WaveSpeed        = WAVE_SPEED;
  constexpr double Impedance        = RHO * WAVE_SPEED;
  constexpr double Pi               = std::numbers::pi;
  constexpr int    Intervals        = 64;

  // The force and its time derivative.
  const auto force = [](const double time) {
    return std::exp(-(time - PeakTime) * (time - PeakTime) / (2.0 * PulseWidth * PulseWidth));
  };
  const auto forceRate = [](const double time, const double forceValue) {
    return -(time - PeakTime) / (PulseWidth * PulseWidth) * forceValue;
  };

  solution[Shortcuts::p] = 0.0;
  for (int d = 0; d < DIMENSIONS; d++) {
    solution[Shortcuts::u + d] = 0.0;
  }
  // Bit d of image mirrors the source at the wall x(d) = -1.
  for (int image = 0; image < (1 << DIMENSIONS); image++) {
    tarch::la::Vector<DIMENSIONS, double> distance;
    for (int d = 0; d < DIMENSIONS; d++) {
      const bool mirrored = (image & (1 << d)) != 0;
      distance(d)         = x(d) - (mirrored ? 2.0 * Wall - SourceCoordinate : SourceCoordinate);
    }
    const double r = tarch::la::norm2(distance);

    // The pressure and the radial velocity. The radial velocity is the pressure over the impedance plus
    // the term of the near field.
    double pressure       = 0.0;
    double radialVelocity = 0.0;
    if constexpr (DIMENSIONS == 2) {
      // The force falls below 1e-13 of its peak outside eight pulse widths around the peak.
      const double earliest = std::max(0.0, PeakTime - 8.0 * PulseWidth);
      const double latest   = std::min(t - r / WaveSpeed, PeakTime + 8.0 * PulseWidth);
      if (latest > earliest) {
        const double lower = std::sqrt(std::max(0.0, WaveSpeed * (t - latest) - r));
        const double upper = std::sqrt(WaveSpeed * (t - earliest) - r);
        const double width = (upper - lower) / Intervals;

        double rateIntegral  = 0.0;
        double forceIntegral = 0.0;
        for (int i = 0; i <= Intervals; i++) {
          const double w      = lower + i * width;
          const double q      = w * w + 2.0 * r;
          const double tau    = t - (r + w * w) / WaveSpeed;
          const double pulse  = force(tau);
          const double weight = (i == 0 or i == Intervals) ? 1.0 : (i % 2 == 1 ? 4.0 : 2.0);
          rateIntegral  += weight * forceRate(tau, pulse) / std::sqrt(q);
          forceIntegral += weight * pulse / (q * std::sqrt(q));
        }
        pressure       = rateIntegral * width / (3.0 * Pi * WaveSpeed * WaveSpeed);
        radialVelocity = pressure / Impedance + forceIntegral * width / (3.0 * Pi * Impedance * WaveSpeed);
      }
    } else {
      const double tau = t - r / WaveSpeed;
      if (tau > 0.0) {
        const double pulse = force(tau);
        pressure           = forceRate(tau, pulse) / (4.0 * Pi * WaveSpeed * WaveSpeed * r);
        radialVelocity     = pressure / Impedance + pulse / (4.0 * Pi * Impedance * WaveSpeed * r * r);
      }
    }

    solution[Shortcuts::p] += pressure;
    for (int d = 0; d < DIMENSIONS; d++) {
      solution[Shortcuts::u + d] += radialVelocity * distance(d) / r;
    }
  }
"""

# The field near the source grows like log(r) in 2D and like 1 / r in 3D. A polynomial misses this growth.
# The error measurement leaves out the points closer to the source than NearFieldRadius.
error_region = """
  constexpr double NearFieldRadius = 0.1;
  const tarch::la::Vector<DIMENSIONS, double> source(SOURCE_COORDINATE);
  return tarch::la::norm2(x - source) >= NearFieldRadius;
"""

flux = """
  static constexpr double K0 = RHO * WAVE_SPEED * WAVE_SPEED;

  F[Shortcuts::p] = K0 * Q[Shortcuts::u + normal];
  for (int d = 0; d < DIMENSIONS; d++) {
    F[Shortcuts::u + d] = 0.0;
  }
  F[Shortcuts::u + normal] = (1.0 / RHO) * Q[Shortcuts::p];
"""

solver.set_pde_terms(
    initial_condition="""
  Q[Shortcuts::p] = 0.0;
  for (int d = 0; d < DIMENSIONS; d++) {
    Q[Shortcuts::u + d] = 0.0;
  }
""",
    boundary_conditions="""
  Qoutside[Shortcuts::p] = Qinside[Shortcuts::p];
  for (int d = 0; d < DIMENSIONS; d++) {
    Qoutside[Shortcuts::u + d] = Qinside[Shortcuts::u + d];
  }
  Qoutside[Shortcuts::u + normal] = -Qinside[Shortcuts::u + normal];
""",
    refinement_criterion=refinement_criterion,
    max_eigenvalue="return WAVE_SPEED;",
    flux=flux,
    point_source=point_source,
    point_source_locations="""
  for (int d = 0; d < DIMENSIONS; d++) {
    location[0][d] = SOURCE_COORDINATE;
  }
""",
    analytical_solution=analytical_solution,
)

solver.measure_error(file="Error", every=args.end_time / 10.0, region=error_region)

project.add_solver(solver)

project.output.makefile.add_compile_definition("RHO=1.0")
project.output.makefile.add_compile_definition("WAVE_SPEED=1.0")
project.output.makefile.add_compile_definition("SOURCE_COORDINATE=-0.7")
project.output.makefile.add_compile_definition("PEAK_TIME=0.2")
project.output.makefile.add_compile_definition("PULSE_WIDTH=0.03")
project.generate_and_build()
