# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org


class Scenario:
    """Defines the initial and boundary conditions of one scenario."""

    _equation = None
    _dimensions = 2
    _end_time = 1.0
    _offset = 0.0
    _domain_size = 1.0
    _periodic_bc = False

    def initial_conditions(self):
        return True

    def boundary_conditions(self):
        return None if self._periodic_bc else True

    def refinement_criterion(self):
        return None

    def analytical_solution(self):
        return None
