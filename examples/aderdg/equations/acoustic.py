# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
from .equation import Equation


class Acoustic(Equation):
    def __init__(self, dimensions, rho=1.0, K0=4.0):
        self.dimensions = dimensions
        self.unknowns = {"p": 1, "v": dimensions}
        self.auxiliary_variables = 0
        self.rho = rho
        self.K0 = K0
        self.is_linear = True

    def eigenvalues(self):
        return f"""
  return std::sqrt({self.K0 / self.rho});
"""

    def flux(self):
        return f"""
  constexpr auto BulkModulus    = {self.K0};
  constexpr auto InverseDensity = {1 / self.rho};

  F[Shortcuts::p] = BulkModulus * Q[Shortcuts::v + normal];
  F[Shortcuts::v + 0] = 0;
  F[Shortcuts::v + 1] = 0;
#if DIMENSIONS==3
  F[Shortcuts::v + 2] = 0;
#endif

  F[Shortcuts::v + normal] = InverseDensity * Q[Shortcuts::p];
"""
