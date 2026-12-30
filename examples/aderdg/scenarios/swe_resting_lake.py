# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import os
import sys

from .scenario import Scenario

sys.path.insert(0, os.path.abspath("../equations"))
from equations import SWE


class SWERestingLake(Scenario):
    """Sets up a lake at rest, where rounding errors start spurious waves and the error norm measures them."""

    _offset = -0.5
    _domain_size = 1.0
    _periodic_bc = True
    _dimensions = 2
    _equation = SWE()
    _end_time = 1.0

    _bathymetries = {
        "bilinear": "1 - std::abs(x[0]) - std::abs(x[1])",
        "sinusoidal": "std::sin(2*std::numbers::pi * (x[0]+x[1]))",
        "constant": "1",
    }

    def __init__(self, initial_conditions="sinusoidal"):
        self._bathymetry = self._bathymetries[initial_conditions]

    def _state(self, variable):
        return f"""
    {variable}[Shortcuts::hv+0] = 0;
    {variable}[Shortcuts::hv+1] = 0;
    {variable}[Shortcuts::b]    = {self._bathymetry};
    {variable}[Shortcuts::h]    = 2 - {variable}[Shortcuts::b];
"""

    def initial_conditions(self):
        return self._state("Q")

    def analytical_solution(self):
        return self._state("solution")
