# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
from .equation import Equation


class Elastic(Equation):
    def __init__(self, dimensions):
        self.dimensions = dimensions
        self.unknowns = {"v": dimensions, "sigma": (3 if dimensions == 2 else 6)}
        self.auxiliary_variables = {"rho": 1, "cp": 1, "cs": 1}
        self.is_linear = True

    def eigenvalues(self):
        return """
  return std::fmax(
    std::abs(Q[Shortcuts::cp]),
    std::abs(Q[Shortcuts::cs])
  );
"""

    def flux(self):
        return """
  const auto inverseDensity = 1/Q[Shortcuts::rho];
  const auto mu             = Q[Shortcuts::rho] * Q[Shortcuts::cs] * Q[Shortcuts::cs];
  const auto lambda         = Q[Shortcuts::rho] * Q[Shortcuts::cp] * Q[Shortcuts::cp] - 2 * mu;
""" + (
            """
  // Orders the three stress entries as xx, yy and xy.
  switch (normal) {
    case 0:
      F[Shortcuts::v+0] = -inverseDensity * Q[Shortcuts::sigma+0];
      F[Shortcuts::v+1] = -inverseDensity * Q[Shortcuts::sigma+2];
      F[Shortcuts::sigma+0] = -(2 * mu + lambda) * Q[Shortcuts::v+0];
      F[Shortcuts::sigma+1] = -lambda * Q[Shortcuts::v+0];
      F[Shortcuts::sigma+2] = -mu * Q[Shortcuts::v+1];
      break;
    case 1:
      F[Shortcuts::v+0] = -inverseDensity * Q[Shortcuts::sigma+2];
      F[Shortcuts::v+1] = -inverseDensity * Q[Shortcuts::sigma+1];
      F[Shortcuts::sigma+0] = -lambda * Q[Shortcuts::v+1];
      F[Shortcuts::sigma+1] = -(2 * mu + lambda) * Q[Shortcuts::v+1];
      F[Shortcuts::sigma+2] = -mu * Q[Shortcuts::v+0];
      break;
  }
"""
            if self.dimensions == 2
            else """
  // Orders the six stress entries as xx, yy, zz, xy, xz and yz.
  switch (normal) {
    case 0:
      F[Shortcuts::v+0] = -inverseDensity * Q[Shortcuts::sigma+0];
      F[Shortcuts::v+1] = -inverseDensity * Q[Shortcuts::sigma+3];
      F[Shortcuts::v+2] = -inverseDensity * Q[Shortcuts::sigma+4];
      F[Shortcuts::sigma+0] = -(lambda + 2 * mu) * Q[Shortcuts::v+0];
      F[Shortcuts::sigma+1] = -lambda * Q[Shortcuts::v+0];
      F[Shortcuts::sigma+2] = -lambda * Q[Shortcuts::v+0];
      F[Shortcuts::sigma+3] = -mu * Q[Shortcuts::v+1];
      F[Shortcuts::sigma+4] = -mu * Q[Shortcuts::v+2];
      F[Shortcuts::sigma+5] = 0;
      break;
    case 1:
      F[Shortcuts::v+0] = -inverseDensity * Q[Shortcuts::sigma+3];
      F[Shortcuts::v+1] = -inverseDensity * Q[Shortcuts::sigma+1];
      F[Shortcuts::v+2] = -inverseDensity * Q[Shortcuts::sigma+5];
      F[Shortcuts::sigma+0] = -lambda * Q[Shortcuts::v+1];
      F[Shortcuts::sigma+1] = -(lambda + 2 * mu) * Q[Shortcuts::v+1];
      F[Shortcuts::sigma+2] = -lambda * Q[Shortcuts::v+1];
      F[Shortcuts::sigma+3] = -mu * Q[Shortcuts::v+0];
      F[Shortcuts::sigma+4] = 0;
      F[Shortcuts::sigma+5] = -mu * Q[Shortcuts::v+2];
      break;
    case 2:
      F[Shortcuts::v+0] = -inverseDensity * Q[Shortcuts::sigma+4];
      F[Shortcuts::v+1] = -inverseDensity * Q[Shortcuts::sigma+5];
      F[Shortcuts::v+2] = -inverseDensity * Q[Shortcuts::sigma+2];
      F[Shortcuts::sigma+0] = -lambda * Q[Shortcuts::v+2];
      F[Shortcuts::sigma+1] = -lambda * Q[Shortcuts::v+2];
      F[Shortcuts::sigma+2] = -(lambda + 2 * mu) * Q[Shortcuts::v+2];
      F[Shortcuts::sigma+3] = 0;
      F[Shortcuts::sigma+4] = -mu * Q[Shortcuts::v+0];
      F[Shortcuts::sigma+5] = -mu * Q[Shortcuts::v+1];
      break;
  }
"""
        )
