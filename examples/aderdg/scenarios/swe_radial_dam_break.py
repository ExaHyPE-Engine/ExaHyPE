# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import os
import sys

from .scenario import Scenario

sys.path.insert(0, os.path.abspath("../equations"))
from equations import SWE_W_Bathymetry


class SWERadialDamBreak(Scenario):
    """Sets up a radial dam break over a bump in the bathymetry."""

    _offset = -0.5
    _domain_size = 1.0
    _periodic_bc = False
    _dimensions = 2
    _equation = SWE_W_Bathymetry()
    _end_time = 0.5

    def __init__(self):
        return

    def initial_conditions(self):
        return """
  // Rounds half the cell count per axis down, so the centre of the circle always lies on a cell boundary.
  const int numberOfCells = DomainSize[0]/(2*h[0]);

  tarch::la::Vector<DIMENSIONS, double> damBreakCenter = {
    DomainOffset[0] + (numberOfCells * h[0]),
    0.0
  };

  Q[Shortcuts::h]   = 2;
  Q[Shortcuts::hv+0] = 0;
  Q[Shortcuts::hv+1] = 0;
  Q[Shortcuts::b]   = (tarch::la::norm2(x - damBreakCenter) < 0.2 ? 0.5 : 0);
"""

    def boundary_conditions(self):
        return """
  Qoutside[Shortcuts::h]    = 2;
  Qoutside[Shortcuts::hv+0]  = 0;
  Qoutside[Shortcuts::hv+1]  = 0;
  Qoutside[Shortcuts::b]    = 0;
"""
