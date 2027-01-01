# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
from .equation import Equation


class Advection(Equation):
    def __init__(self, dimensions, adv_speed=1.0):
        self.dimensions = dimensions
        self.unknowns = {"v": dimensions}
        self.auxiliary_variables = 0
        self.adv_speed = adv_speed
        self.is_linear = True

    def eigenvalues(self):
        return f"""
  return {self.adv_speed};
"""

    def flux(self):
        return f"""
  F.v         = 0.0;
  F.v(normal) = {self.adv_speed} * Q.v(normal);
"""
