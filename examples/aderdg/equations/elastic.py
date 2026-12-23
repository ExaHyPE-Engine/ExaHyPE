# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
from .equation import Equation


class Elastic(Equation):
    def __init__(self, dimensions):
        self.dimensions = dimensions
        self.num_unknowns = {"v": dimensions, "sigma": (3 if dimensions == 2 else 6)}
        self.num_auxiliary_variables = {"rho": 1, "cp": 1, "cs": 1}
        self.is_linear = True

    def eigenvalues(self):
        return """
  return std::fmax(
    std::abs(Q[Shortcuts::cp]),
    std::abs(Q[Shortcuts::cs])
  );
"""

    def flux(self):
        return (
            """
    const auto iRho   = 1/Q[Shortcuts::rho];
    const auto Mu     = Q[Shortcuts::rho] * Q[Shortcuts::cs] * Q[Shortcuts::cs];
    const auto Lambda = Q[Shortcuts::rho] * Q[Shortcuts::cp] * Q[Shortcuts::cp] - 2 * Mu;

    switch (normal) {
    case 0:
      F[Shortcuts::v+0] = -iRho * Q[Shortcuts::sigma+0];
      F[Shortcuts::v+1] = -iRho * Q[Shortcuts::sigma+2];
      F[Shortcuts::sigma+0] = -(2 * Mu + Lambda) * Q[Shortcuts::v+0];
      F[Shortcuts::sigma+1] = -Lambda * Q[Shortcuts::v+0];
      F[Shortcuts::sigma+2] = -Mu * Q[Shortcuts::v+1];
      break;
    case 1:
      F[Shortcuts::v+0] = -iRho * Q[Shortcuts::sigma+2];
      F[Shortcuts::v+1] = -iRho * Q[Shortcuts::sigma+1];
      F[Shortcuts::sigma+0] = -Lambda * Q[Shortcuts::v+1];
      F[Shortcuts::sigma+1] = -(2 * Mu + Lambda) * Q[Shortcuts::v+1];
      F[Shortcuts::sigma+2] = -Mu * Q[Shortcuts::v+0];
      break;
    }
"""
            if self.dimensions == 2
            else """
  const auto iRho   = 1/Q[Shortcuts::rho];
  const auto Mu     = Q[Shortcuts::rho] * Q[Shortcuts::cs] * Q[Shortcuts::cs];
  const auto Lambda = Q[Shortcuts::rho] * Q[Shortcuts::cp] * Q[Shortcuts::cp] - 2 * Mu;

  // Orders the six stress entries as xx, yy, zz, xy, xz and yz.
  switch(normal) {
    case 0:
      F[Shortcuts::v+0] = - iRho*Q[Shortcuts::sigma+0];
      F[Shortcuts::v+1] = - iRho*Q[Shortcuts::sigma+3];
      F[Shortcuts::v+2] = - iRho*Q[Shortcuts::sigma+4];
      F[Shortcuts::sigma+0] = -(Lambda + 2*Mu) * Q[Shortcuts::v+0];
      F[Shortcuts::sigma+1] = - Lambda * Q[Shortcuts::v+0];
      F[Shortcuts::sigma+2] = - Lambda * Q[Shortcuts::v+0];
      F[Shortcuts::sigma+3] = - Mu * Q[Shortcuts::v+1];
      F[Shortcuts::sigma+4] = - Mu * Q[Shortcuts::v+2];
      F[Shortcuts::sigma+5] =   0;
      break;
    case 1:
      F[Shortcuts::v+0] = - iRho*Q[Shortcuts::sigma+3];
      F[Shortcuts::v+1] = - iRho*Q[Shortcuts::sigma+1];
      F[Shortcuts::v+2] = - iRho*Q[Shortcuts::sigma+5];
      F[Shortcuts::sigma+0] = - Lambda * Q[Shortcuts::v+1];
      F[Shortcuts::sigma+1] = -(Lambda + 2*Mu) * Q[Shortcuts::v+1];
      F[Shortcuts::sigma+2] = - Lambda * Q[Shortcuts::v+1];
      F[Shortcuts::sigma+3] = - Mu * Q[Shortcuts::v+0];
      F[Shortcuts::sigma+4] =   0;
      F[Shortcuts::sigma+5] = - Mu * Q[Shortcuts::v+2];
      break;
    case 2:
      F[Shortcuts::v+0] = - iRho*Q[Shortcuts::sigma+4];
      F[Shortcuts::v+1] = - iRho*Q[Shortcuts::sigma+5];
      F[Shortcuts::v+2] = - iRho*Q[Shortcuts::sigma+2];
      F[Shortcuts::sigma+0] = - Lambda * Q[Shortcuts::v+2];
      F[Shortcuts::sigma+1] = - Lambda * Q[Shortcuts::v+2];
      F[Shortcuts::sigma+2] = -(Lambda + 2*Mu) * Q[Shortcuts::v+2];
      F[Shortcuts::sigma+3] =   0;
      F[Shortcuts::sigma+4] = - Mu * Q[Shortcuts::v+0];
      F[Shortcuts::sigma+5] = - Mu * Q[Shortcuts::v+1];
  }
"""
        )
