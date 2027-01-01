# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
from .equation import Equation


class Euler(Equation):
    def __init__(self, dimensions, gamma=1.4):
        self.dimensions = dimensions
        self.unknowns = {"rho": 1, "E": 1, "v": dimensions}
        self.auxiliary_variables = 0
        self.gamma = gamma

    def _evaluate_pressure(self):
        """Adds the squared momentum with equal bits for every order of the axes."""
        return f"""
  const auto inverseDensity = 1 / Q.rho;
  constexpr auto Gamma = {self.gamma};
  const auto p = (Gamma - 1) * (Q.E - 0.5 * inverseDensity * tarch::la::norm2Squared(Q.v));
"""

    def eigenvalues(self):
        return self._evaluate_pressure() + """
  const auto c = std::sqrt(Gamma * p * inverseDensity);
  const auto u = Q.v(normal) * inverseDensity;

  return std::fmax(std::abs(u-c), std::abs(u+c));
"""

    def flux(self):
        return self._evaluate_pressure() + """
  F.rho = Q.v(normal);
  for (int axis = 0; axis < DIMENSIONS; axis++) {
    F.v(axis) = Q.v(normal) * Q.v(axis) * inverseDensity;
  }
  F.E = Q.v(normal) * inverseDensity * (Q.E + p);

  F.v(normal) += p;
"""
