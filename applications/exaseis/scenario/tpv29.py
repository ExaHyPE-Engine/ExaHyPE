# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import os

from .dynamic_rupture_scenario import DynamicRuptureScenario


class TPV29(DynamicRuptureScenario):
    """Sets up the SCEC benchmark TPV29: A rough vertical strike-slip fault in a linear elastic medium
    (https://strike.scec.org/cvws/tpv29_30docs.html).
    """

    # Puts the fault at x = 20 km on the cell boundary 13 cells into a level-3 grid of the Peano curve.
    domain_offset = [-3.4, 0.0, -3.4]
    # Gives a cell size of 0.6 on a level-4 grid of the Peano curve.
    domain_size = [48.6, 48.6, 48.6]

    end_time = 20.0

    tracer_coordinates = [
        # Off-fault at the surface
        [0.0, 0.0, 0.0],  # 0
        [40.0, 0.0, 0.0],  # 1
        [17.0, 0.0, 5.0],  # 2
        [23.0, 0.0, 5.0],  # 3
        [0.0, 0.0, 20.0],  # 4
        [17.0, 0.0, 20.0],  # 5
        [23.0, 0.0, 20.0],  # 6
        [40.0, 0.0, 20.0],  # 7
        [17.0, 0.0, 35.0],  # 8
        [23.0, 0.0, 35.0],  # 9
        [0.0, 0.0, 40.0],  # 10
        [40.0, 0.0, 40.0],  # 11
    ]

    fault_coordinates = [
        # On-fault at the surface (3 stations)
        [20.0, 0.0, 15.0],  # Surface above the hypocentre
        [20.0, 0.0, 25.0],
        [20.0, 0.0, 35.0],
        # On-fault below the surface (21 stations)
        [20.0, 15.6, 2.0],
        [20.0, 5.0, 5.0],
        [20.0, 12.0, 5.0],
        [20.0, 1.4, 9.0],
        [20.0, 10.1, 11.1],
        [20.0, 10.0, 15.0],  # Hypocentre
        [20.0, 16.0, 15.0],
        [20.0, 6.1, 15.8],
        [20.0, 12.0, 20.0],
        [20.0, 6.2, 14.3],
        [20.0, 6.0, 14.6],
        [20.0, 12.0, 25.0],
        [20.0, 5.7, 25.1],
        [20.0, 4.7, 25.9],
        [20.0, 15.3, 29.0],
        [20.0, 15.3, 29.3],
        [20.0, 5.0, 30.0],
        [20.0, 11.0, 30.0],
        [20.0, 13.0, 35.0],
        [20.0, 10.5, 36.7],
        [20.0, 4.5, 37.0],
    ]

    def domain_perturbations(self):
        return """
  faultNormal   = 0;

  faultPosition = _curvi->split(
    faultNormal,
    20.0,
    [](const tarch::la::Vector<DIMENSIONS, double> x) {
      static const tarch::reader::NetCDFFieldSampler netcdfSampler(
        {
          {"perturbation", "tpv29-fault.nc"}
        },
        {50., 40.},
        {-5., -5.}
      );

      // Ending the perturbation at the edges of the fault would create the steep gradients that the file smooths there.
      return 0.001*netcdfSampler.samplePiecewiseConstant(
        "perturbation",
        {x[2], x[1]}
      );
    }
  );
"""

    def initial_conditions(self):
        return """
      Q[Shortcuts::rho] = 2.67;
      Q[Shortcuts::cp]  = 6.0;
      Q[Shortcuts::cs]  = 3.464;
"""

    def generate_required_files(self):
        super().generate_required_files()

        self.copy_file_to_current_folder(
            os.path.dirname(os.path.realpath(__file__)) + "/specs/tpv29/tpv29-fault.nc",
            "tpv29-fault.nc",
        )

    dynamic_rupture_parameters = {
        "initialStresses": """
  double taper = 0.0;
  if (x[1] <= 17.0) {
    taper = 1.0;
  } else if (x[1] <= 22.0) {
    taper = (22.0 - x[1]) / 5.0;
  }

  constexpr double StressRatioXX  = 0.974162;
  constexpr double StressRatioXZ  = -0.158649;
  constexpr double StressRatioZZ  = 1.025837;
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
        "cohesion": "return 0.40 + 0.2 * std::fmax(4.0 - x[1], 0);",
        "forced_rupture_time": """
  constexpr double CriticalRadius = 4.0;
  constexpr double RuptureSpeed   = 0.7 * 3.4640;
  const double     radius         = std::sqrt(std::pow(x[2] - 15.0, 2.0) + std::pow(x[1] - 10.0, 2.0));
  if (radius <= CriticalRadius) {
    return radius / RuptureSpeed
         + 0.081 * CriticalRadius / RuptureSpeed * (1.0 / (1.0 - std::pow(radius / CriticalRadius, 2.0)) - 1.0);
  }
  return 100000000.0;""",
        "d_c": "return 0.3;",
        "mu_d": 0.12,
        "mu_s": 0.18,
        "t0_rupture": 0.5,
        "f_cy": 0,
        "f_wy": 20,
        "f_cz": 20,
        "f_wz": 20,
    }
