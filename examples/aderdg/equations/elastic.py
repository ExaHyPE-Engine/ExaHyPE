# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import exahype2

from .equation import Equation


class Elastic(Equation):
    def __init__(self, dimensions):
        self.dimensions = dimensions
        self.unknowns = {
            "v": dimensions,
            "sigma": exahype2.SymmetricMatrix(dimensions),
        }
        self.auxiliary_variables = {"rho": 1, "cp": 1, "cs": 1}
        self.is_linear = True

    def eigenvalues(self):
        return """
  return std::fmax(
    std::abs(Q.cp),
    std::abs(Q.cs)
  );
"""

    def flux(self):
        return """
  const auto inverseDensity = 1/Q.rho;
  const auto mu             = Q.rho * Q.cs * Q.cs;
  const auto lambda         = Q.rho * Q.cp * Q.cp - 2 * mu;

  // The flux of the velocity is the stress column of the normal axis.
  F = {};
  for (int axis = 0; axis < DIMENSIONS; axis++) {
    F.v(axis)           = -inverseDensity * Q.sigma(axis, normal);
    F.sigma(axis, axis) = -lambda * Q.v(normal);
    if (axis != normal) {
      F.sigma(axis, normal) = -mu * Q.v(axis);
    }
  }
  F.sigma(normal, normal) = -(2 * mu + lambda) * Q.v(normal);
"""
