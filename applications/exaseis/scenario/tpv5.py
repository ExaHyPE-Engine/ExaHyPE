# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
from .dynamic_rupture_scenario import DynamicRuptureScenario


class TPV5(DynamicRuptureScenario):
    """Sets up the SCEC benchmark TPV5: Spontaneous rupture on a vertical strike-slip fault in a
    homogeneous half-space with slightly heterogeneous initial stresses
    (https://strike.scec.org/cvws/tpv5docs.html).
    """

    # Centres the domain on the fault at x = 20 km.
    domain_offset = [3.8, 0.0, 3.8]
    # Leaves one cell outside the fault on each side on a level-3 grid of the Peano curve.
    domain_size = [32.4, 32.4, 32.4]

    end_time = 10.0

    tracer_coordinates = [
        # Off-fault at the surface
        [17.0, 0.0, 8.0],
        [17.0, 0.0, 32.0],
        [23.0, 0.0, 8.0],
        [23.0, 0.0, 32.0],
        # Off-fault at the depth of the hypocentre
        [17.0, 7.5, 8.0],
        [17.0, 7.5, 32.0],
        [23.0, 7.5, 8.0],
        [23.0, 7.5, 32.0],
    ]

    fault_coordinates = [
        # On-fault at the surface
        [20.0, 0.0, 8.0],
        [20.0, 0.0, 12.5],
        [20.0, 0.0, 15.5],
        [20.0, 0.0, 20.0],  # Surface above the hypocentre
        [20.0, 0.0, 24.5],
        [20.0, 0.0, 27.5],
        [20.0, 0.0, 32.0],
        [20.0, 3.0, 20.0],  # Above the hypocentre
        [20.0, 12.0, 20.0],  # Below the hypocentre
        # On-fault at the depth of the hypocentre
        [20.0, 7.5, 8.0],
        [20.0, 7.5, 12.5],  # Centre of the left patch
        [20.0, 7.5, 15.5],
        [20.0, 7.5, 20.0],  # Hypocentre
        [20.0, 7.5, 24.5],
        [20.0, 7.5, 27.5],  # Centre of the right patch
        [20.0, 7.5, 32.0],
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
    sxx = -120;
    syy = 0;
    szz = 0;
    sxy = 0;
    sxz = 70;
    syz = 0;
    """,
        "n_yz": """
    constexpr double EdgeTolerance = 1e-8;
    if ((6 - EdgeTolerance <= x[1]) and (x[1] <= 9 + EdgeTolerance)) {
      if ((11 - EdgeTolerance <= x[2]) and (x[2] <= 14 + EdgeTolerance)) {
        return 8;
      }
      if ((18.5 - EdgeTolerance <= x[2]) and (x[2] <= 21.5 + EdgeTolerance)) {
        return 11.6;
      }
      if ((26 - EdgeTolerance <= x[2]) and (x[2] <= 29 + EdgeTolerance)) {
        return -8;
      }
    }
    return 0;""",
        "cohesion": "return 0;",
        "forced_rupture_time": "return 9999999;",
        "d_c": "return 0.4;",
        "mu_d": 0.525,
        "mu_s": 0.677,
        "t0_rupture": 0.5,
        "f_cy": 0,
        "f_wy": 15,
        "f_cz": 20,
        "f_wz": 15,
    }
