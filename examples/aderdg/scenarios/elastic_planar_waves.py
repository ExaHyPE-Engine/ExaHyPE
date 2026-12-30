# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import os
import sys

from .scenario import Scenario

sys.path.insert(0, os.path.abspath("../equations"))
from equations import Elastic


class ElasticPlanarWaves(Scenario):
    """Reproduces the planar waves of Dumbser & Käser, https://doi.org/10.1111/j.1365-246X.2006.03120.x
    (chapter 5, p. 328).
    """

    _offset = -1.0
    _domain_size = 2.0
    _periodic_bc = True

    def __init__(self, dimensions, iterations=2):
        self._dimensions = dimensions
        self._end_time = iterations
        self._equation = Elastic(dimensions)

    def initial_conditions(self):
        return """
  // Matches the density and the two wave speeds to the Lamé parameters below.
  Q[Shortcuts::rho] = 1;
  Q[Shortcuts::cp]  = 2;
  Q[Shortcuts::cs]  = 1;

  const double t = 0;
  auto* const solution = Q;
""" + self.analytical_solution()

    def analytical_solution(self):
        return """
  constexpr auto ShearModulus       = 1;
  constexpr auto FirstLameParameter = 2;
  constexpr auto PWaveSpeed         = 2;

  constexpr double AngularFrequency = -2*std::numbers::pi;

  const double waveX = std::cos(AngularFrequency*t - std::numbers::pi*x[0]);
  const double waveY = std::cos(AngularFrequency*t - std::numbers::pi*x[1]);
""" + (
            """
  const double waveZ = std::cos(AngularFrequency*t - std::numbers::pi*x[2]);

  // Orders the six stress entries as xx, yy, zz, xy, xz and yz.
  solution[Shortcuts::sigma+0] = waveX*(FirstLameParameter+2*ShearModulus) + waveY*FirstLameParameter + waveZ*FirstLameParameter;
  solution[Shortcuts::sigma+1] = waveX*FirstLameParameter + waveY*(FirstLameParameter+2*ShearModulus) + waveZ*FirstLameParameter;
  solution[Shortcuts::sigma+2] = waveX*FirstLameParameter + waveY*FirstLameParameter + waveZ*(FirstLameParameter+2*ShearModulus);
  solution[Shortcuts::sigma+3] = 0;
  solution[Shortcuts::sigma+4] = 0;
  solution[Shortcuts::sigma+5] = 0;

  solution[Shortcuts::v+0] = waveX*PWaveSpeed;
  solution[Shortcuts::v+1] = waveY*PWaveSpeed;
  solution[Shortcuts::v+2] = waveZ*PWaveSpeed;
"""
            if self._dimensions == 3
            else """
  // Orders the three stress entries as xx, yy and xy.
  solution[Shortcuts::sigma+0] = waveX*(FirstLameParameter+2*ShearModulus) + waveY*FirstLameParameter;
  solution[Shortcuts::sigma+1] = waveX*FirstLameParameter + waveY*(FirstLameParameter+2*ShearModulus);
  solution[Shortcuts::sigma+2] = 0;

  solution[Shortcuts::v+0] = waveX*PWaveSpeed;
  solution[Shortcuts::v+1] = waveY*PWaveSpeed;
"""
        )
