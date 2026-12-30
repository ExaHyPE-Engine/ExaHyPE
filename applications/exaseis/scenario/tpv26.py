# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
from .dynamic_rupture_scenario import DynamicRuptureScenario


class TPV26(DynamicRuptureScenario):
    """Sets up the SCEC benchmark TPV26: A planar vertical strike-slip fault in a linear elastic medium
    (https://strike.scec.org/cvws/tpv26_27docs.html).
    """

    # Puts a buffer of three cells before and after the fault on a level-4 grid of the Peano curve.
    domain_offset = [-1.6, 0.0, -1.6]
    # Gives a cell size of 0.5333 on a level-4 grid of the Peano curve.
    domain_size = [43.2, 43.2, 43.2]

    end_time = 20.0

    tracer_coordinates = [
        # Off-fault at the surface (18 stations)
        [0.0, 0.0, 0.0],
        [10.0, 0.0, 0.0],
        [30.0, 0.0, 0.0],
        [40.0, 0.0, 0.0],
        [17.0, 0.0, 15.0],
        [23.0, 0.0, 15.0],
        [0.0, 0.0, 20.0],
        [10.0, 0.0, 20.0],
        [30.0, 0.0, 20.0],
        [40.0, 0.0, 20.0],
        [17.0, 0.0, 25.0],
        [23.0, 0.0, 25.0],
        [17.0, 0.0, 35.0],
        [23.0, 0.0, 35.0],
        [0.0, 0.0, 40.0],
        [10.0, 0.0, 40.0],
        [30.0, 0.0, 40.0],
        [40.0, 0.0, 40.0],
    ]

    fault_coordinates = [
        # On-fault at the surface (2 stations)
        [20.0, 0.0, 15.0],
        [20.0, 0.0, 35.0],
        # On-fault at the depth of the hypocentre (6 stations)
        [20.0, 10.0, 5.0],
        [20.0, 10.0, 15.0],
        [20.0, 10.0, 20.0],
        [20.0, 10.0, 25.0],
        [20.0, 10.0, 30.0],
        [20.0, 10.0, 35.0],
        # On-fault away from the depth of the hypocentre (4 stations)
        [20.0, 5.0, 15.0],
        [20.0, 5.0, 35.0],
        [20.0, 15.0, 15.0],
        [20.0, 15.0, 35.0],
    ]

    def domain_perturbations(self):
        return """
  faultNormal   = 0;
  faultPosition = _curvi->split(
    faultNormal,
    20.0,
    []([[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double> x) { return 0; }
  );
"""

    def initial_conditions(self):
        return """
      Q[Shortcuts::rho] = 2.67;
      Q[Shortcuts::cp]  = 6.0;
      Q[Shortcuts::cs]  = 3.464;
"""

    dynamic_rupture_parameters = {
        "initialStresses": """
  double taper = 0.0;
  if (x[1] <= 15.0) {
    taper = 1.0;
  } else if (x[1] <= 20.0) {
    taper = (20.0 - x[1]) / 5.0;
  }

  constexpr double StressRatioXX  = 1.073206;
  constexpr double StressRatioXZ  = -0.169029;
  constexpr double StressRatioZZ  = 0.926793;
  const double     fluidPressure  = 1.000 * 9.8 * x[1];
  const double     verticalStress = -2.670 * 9.8 * x[1];

  sxx = taper * (StressRatioXX * (verticalStress + fluidPressure) - fluidPressure) + (1.0 - taper) * verticalStress
      + fluidPressure;
  syy = verticalStress + fluidPressure;
  szz = taper * (StressRatioZZ * (verticalStress + fluidPressure) - fluidPressure) + (1.0 - taper) * verticalStress
      + fluidPressure;
  sxy = 0;
  sxz = taper * (StressRatioXZ * (verticalStress + fluidPressure));
  syz = 0;
    """,
        "n_yz": "return 0;",
        "cohesion": "return 0.40 + 0.72 * std::fmax(5.0 - x[1], 0);",
        "forced_rupture_time": """
  constexpr double CriticalRadius = 4.0;
  constexpr double RuptureSpeed   = 0.7 * 3.4640;
  const double     radius         = std::sqrt(std::pow(x[2] - 15.0, 2.0) + std::pow(x[1] - 10.0, 2.0));
  if (radius <= CriticalRadius) {
    return radius / RuptureSpeed
         + 0.081 * CriticalRadius / RuptureSpeed * (1.0 / (1.0 - std::pow(radius / CriticalRadius, 2.0)) - 1.0);
  }
  return 1000000000.0;""",
        "d_c": "return 0.3;",
        "mu_d": 0.12,
        "mu_s": 0.18,
        "t0_rupture": 0.5,
        "f_cy": 0,
        "f_wy": 20,
        "f_cz": 20,
        "f_wz": 20,
    }
