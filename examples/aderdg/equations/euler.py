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
        components = ", ".join(
            f"Q[Shortcuts::v+{axis}]" for axis in range(self.dimensions)
        )
        return f"""
  const auto inverseDensity = 1 / Q[Shortcuts::rho];
  constexpr auto Gamma = {self.gamma};
  const auto p = (Gamma - 1) * (Q[Shortcuts::E] - 0.5 * inverseDensity * tarch::la::norm2Squared(tarch::la::makeVector({components})));
"""

    def eigenvalues(self):
        return self._evaluate_pressure() + """
  const auto c = std::sqrt(Gamma * p * inverseDensity);
  const auto u = Q[Shortcuts::v + normal] * inverseDensity;

  return std::fmax(std::abs(u-c), std::abs(u+c));
"""

    def flux(self):
        return self._evaluate_pressure() + """
  F[Shortcuts::rho] = Q[Shortcuts::v + normal];
  F[Shortcuts::v+0] = Q[Shortcuts::v + normal] * Q[Shortcuts::v+0] * inverseDensity;
  F[Shortcuts::v+1] = Q[Shortcuts::v + normal] * Q[Shortcuts::v+1] * inverseDensity;
#if DIMENSIONS == 3
  F[Shortcuts::v+2] = Q[Shortcuts::v + normal] * Q[Shortcuts::v+2] * inverseDensity;
#endif
  F[Shortcuts::E]   = Q[Shortcuts::v + normal] * inverseDensity * (Q[Shortcuts::E] + p);

  F[Shortcuts::v + normal] += p;
"""
