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
  // Matches the Lamé parameters to the density and the two wave speeds below.
  constexpr auto mu     = 1;
  constexpr auto lambda = 2;

  constexpr auto rho  = 1;
  constexpr auto cp   = 2;
  constexpr auto cs   = 1;

  Q[Shortcuts::rho] = rho;
  Q[Shortcuts::cp]  = cp;
  Q[Shortcuts::cs]  = cs;

  const double val_x = cos( -std::numbers::pi*x[0]);
  const double val_y = cos( -std::numbers::pi*x[1]);
""" + (
            """
  const double val_z = cos( -std::numbers::pi*x[2]);

  // Orders the six stress entries as xx, yy, zz, xy, xz and yz.
  Q[Shortcuts::sigma+0] = val_x*(lambda+2*mu)  + val_y*lambda        + val_z*lambda;
  Q[Shortcuts::sigma+1] = val_x*lambda         + val_y*(lambda+2*mu) + val_z*lambda;
  Q[Shortcuts::sigma+2] = val_x*lambda         + val_y*lambda        + val_z*(lambda+2*mu);
  Q[Shortcuts::sigma+3] = 0;
  Q[Shortcuts::sigma+4] = 0;
  Q[Shortcuts::sigma+5] = 0;

  Q[Shortcuts::v+0] = val_x*cp;
  Q[Shortcuts::v+1] = val_y*cp;
  Q[Shortcuts::v+2] = val_z*cp;
"""
            if self._dimensions == 3
            else """
  // Orders the three stress entries as xx, yy and xy.
  Q[Shortcuts::sigma+0] = val_x*(lambda+2*mu)  + val_y*lambda;
  Q[Shortcuts::sigma+1] = val_x*lambda         + val_y*(lambda+2*mu);
  Q[Shortcuts::sigma+2] = 0;

  Q[Shortcuts::v+0] = val_x*cp;
  Q[Shortcuts::v+1] = val_y*cp;
"""
        )

    def analytical_solution(self):
        return """
  // Repeats the material constants of the initial condition.
  constexpr auto mu     = 1;
  constexpr auto lambda = 2;

  constexpr auto cp   = 2;

  constexpr double w = -2*M_PI;

  const double val_x = cos( w*t -std::numbers::pi*x[0]);
  const double val_y = cos( w*t -std::numbers::pi*x[1]);
""" + (
            """
  const double val_z = cos( w*t -std::numbers::pi*x[2]);

  // Orders the six stress entries as xx, yy, zz, xy, xz and yz.
  solution[Shortcuts::sigma+0] = val_x*(lambda+2*mu)  + val_y*lambda        + val_z*lambda;
  solution[Shortcuts::sigma+1] = val_x*lambda         + val_y*(lambda+2*mu) + val_z*lambda;
  solution[Shortcuts::sigma+2] = val_x*lambda         + val_y*lambda        + val_z*(lambda+2*mu);
  solution[Shortcuts::sigma+3] = 0;
  solution[Shortcuts::sigma+4] = 0;
  solution[Shortcuts::sigma+5] = 0;

  solution[Shortcuts::v+0] = val_x*cp;
  solution[Shortcuts::v+1] = val_y*cp;
  solution[Shortcuts::v+2] = val_z*cp;
"""
            if self._dimensions == 3
            else """
  // Orders the three stress entries as xx, yy and xy.
  solution[Shortcuts::sigma+0] = val_x*(lambda+2*mu)  + val_y*lambda;
  solution[Shortcuts::sigma+1] = val_x*lambda         + val_y*(lambda+2*mu);
  solution[Shortcuts::sigma+2] = 0;

  solution[Shortcuts::v+0] = val_x*cp;
  solution[Shortcuts::v+1] = val_y*cp;
"""
        )
