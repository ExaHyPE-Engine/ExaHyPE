# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import os
import sys

from .scenario import Scenario

sys.path.insert(0, os.path.abspath("../equations"))
from equations import Euler


class EulerGaussianBell3D(Scenario):
    """Extends the Gaussian bell of Ioratti, Dumbser & Loubère to 3D,
    https://doi.org/10.1007/s10915-020-01209-w (p. 44).
    """

    _offset = -0.5
    _domain_size = 1.0
    _periodic_bc = True

    def __init__(self):
        self._dimensions = 3
        self._end_time = 0.1
        self._equation = Euler(dimensions=3, gamma=1.4)

    def initial_conditions(self):
        return """
  const double t = 0;
  auto* const solution = Q;
""" + self.analytical_solution()

    def analytical_solution(self):
        return """
  // Moves the upstream position back into the periodic domain, because the bell travels through it without deformation.
  const tarch::la::Vector<DIMENSIONS, double> position = {
    (x[0] - t) + static_cast<int>(t + .5 - x[0]),
    (x[1] - t) + static_cast<int>(t + .5 - x[1]),
    (x[2] - t) + static_cast<int>(t + .5 - x[2])
  };

  solution[Shortcuts::rho] = 0.02*(1+std::exp(-0.5*tarch::la::norm2(position)*tarch::la::norm2(position)/0.01));

  solution[Shortcuts::v+0] = solution[Shortcuts::rho];
  solution[Shortcuts::v+1] = solution[Shortcuts::rho];
  solution[Shortcuts::v+2] = solution[Shortcuts::rho];

  constexpr auto Gamma    = 1.4;
  constexpr auto Pressure = 1;

  // Sets the energy that gives the same pressure everywhere in the domain.
  solution[Shortcuts::E] = Pressure/(Gamma-1) + 0.5*(solution[Shortcuts::v+0]*solution[Shortcuts::v+0]+solution[Shortcuts::v+1]*solution[Shortcuts::v+1]+solution[Shortcuts::v+2]*solution[Shortcuts::v+2]) / solution[Shortcuts::rho];
"""
