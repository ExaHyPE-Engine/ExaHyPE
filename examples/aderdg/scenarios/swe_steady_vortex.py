# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import os
import sys

from .scenario import Scenario

sys.path.insert(0, os.path.abspath("../equations"))
from equations import SWE


class SWESteadyVortex(Scenario):
    """Reproduces the steady vortex over a varying bathymetry of Clain & Figueiredo,
    https://doi.org/10.1016/j.compfluid.2016.11.013 (section 4.4).
    """

    _offset = -3.0
    _domain_size = 6.0
    _periodic_bc = False
    _dimensions = 2
    _equation = SWE()
    _end_time = 1.0

    def _state(self, variable):
        return f"""
    constexpr double Gravity = 9.81;
    const double r = (1-x[0]*x[0]-x[1]*x[1]);

    {variable}[Shortcuts::b]    = std::exp(r/2)/5;
    {variable}[Shortcuts::h]    = 1 - 1/(4*Gravity)*std::exp(2*r) - {variable}[Shortcuts::b];
    {variable}[Shortcuts::hv+0] =  x[1]*std::exp(r)*{variable}[Shortcuts::h];
    {variable}[Shortcuts::hv+1] = -x[0]*std::exp(r)*{variable}[Shortcuts::h];
"""

    def initial_conditions(self):
        return self._state("Q")

    def boundary_conditions(self):
        return self._state("Qoutside")

    def analytical_solution(self):
        return self._state("solution")
