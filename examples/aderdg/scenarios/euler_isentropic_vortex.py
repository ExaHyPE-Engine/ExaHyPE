# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import os
import sys

from .scenario import Scenario

sys.path.insert(0, os.path.abspath("../equations"))
from equations import Euler


class EulerIsentropicVortex(Scenario):
    """Reproduces the isentropic vortex of Ioratti, Dumbser & Loubère,
    https://doi.org/10.1007/s10915-020-01209-w (p. 43).
    """

    _offset = -5.0
    _domain_size = 10.0
    _end_time = 10.0
    _periodic_bc = True

    def __init__(self, velocity=1.0):
        self._dimensions = 2
        self._equation = Euler(dimensions=2, gamma=1.4)
        self._velocity = velocity

    def initial_conditions(self):
        return """
  const double t = 0;
  auto* const solution = Q;
""" + self.analytical_solution()

    def analytical_solution(self):
        return f"""
  constexpr double BackgroundVelocity = {self._velocity};

  // Moves the upstream position back into the periodic domain, because the vortex travels through it without deformation.
  const double shift = BackgroundVelocity*std::fmod(t, 10.);
  const tarch::la::Vector<DIMENSIONS, double> position = {{
    (x[0] - shift) < -5.0 ? (x[0] - shift) + 10. : (x[0] - shift),
    (x[1] - shift) < -5.0 ? (x[1] - shift) + 10. : (x[1] - shift)
  }};

  constexpr double Gamma              = 1.4;
  constexpr double VortexStrength     = 5.0;
  constexpr double BackgroundDensity  = 1.0;
  constexpr double BackgroundPressure = 1.0;

  const auto r = tarch::la::norm2(position);
  const auto velocityChangeX = 0.5 * VortexStrength / std::numbers::pi * std::exp(0.5 * (1. - r * r)) * (-position[1]);
  const auto velocityChangeY = 0.5 * VortexStrength / std::numbers::pi * std::exp(0.5 * (1. - r * r)) * position[0];
  const auto u               = BackgroundVelocity + velocityChangeX;
  const auto v               = BackgroundVelocity + velocityChangeY;

  const auto temperatureChange = -(Gamma - 1.) * VortexStrength * VortexStrength / 8. / Gamma
    / std::numbers::pi / std::numbers::pi * std::exp(1. - r * r);
  const auto densityChange  = std::pow(1. + temperatureChange, 1. / (Gamma - 1.)) - 1.;
  const auto pressureChange = std::pow(1. + temperatureChange, Gamma / (Gamma - 1.)) - 1.;

  solution[Shortcuts::rho] = BackgroundDensity + densityChange;
  solution[Shortcuts::v+0] = solution[Shortcuts::rho] * u;
  solution[Shortcuts::v+1] = solution[Shortcuts::rho] * v;
  solution[Shortcuts::E]   = (BackgroundPressure + pressureChange) / (Gamma - 1) + 0.5 * solution[Shortcuts::rho] * (u*u + v*v);
"""
