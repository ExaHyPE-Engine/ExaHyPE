# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import math
import os
import sys

from .scenario import Scenario

sys.path.insert(0, os.path.abspath("../equations"))
from equations import Acoustic


class AcousticPlanarWaves(Scenario):
    """Reproduces the planar waves of Dumbser & Käser, https://doi.org/10.1111/j.1365-246X.2006.03120.x
    (chapter 5, p. 328).
    """

    _offset = -1.0
    _domain_size = 2.0
    _periodic_bc = True

    def __init__(self, dimensions, iterations=2):
        self._dimensions = dimensions
        self._end_time = iterations * math.sqrt(dimensions)
        self._K0 = 4
        self._rho = 1
        self._equation = Acoustic(dimensions, rho=self._rho, K0=self._K0)

    def initial_conditions(self):
        return """
  const double t = 0;
  auto* const solution = Q;
""" + self.analytical_solution()

    def analytical_solution(self):
        return f"""
  // Adds the coordinates in the order of their magnitude, because every order of the axes then gives the same bits.
#if DIMENSIONS==3
  const double sumOfCoordinates = tarch::la::sumInOrderOfMagnitude(x[0], x[1], x[2]);
#else
  const double sumOfCoordinates = x[0] + x[1];
#endif
  const double angularFrequency = 2*std::sqrt(DIMENSIONS)*std::numbers::pi;
  const double velocity = std::cos(angularFrequency*t - std::numbers::pi*sumOfCoordinates);

  solution[Shortcuts::v+0] = velocity;
  solution[Shortcuts::v+1] = velocity;
#if DIMENSIONS==3
  solution[Shortcuts::v+2] = velocity;
#endif

  // Takes the ratio of pressure to velocity from the eigenvector of the plane wave operator.
  solution[Shortcuts::p] = std::sqrt(DIMENSIONS*{self._K0 * self._rho})*velocity;
"""
