# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
from .point_source_scenario import PointSourceScenario


class HHS1(PointSourceScenario):
    """Sets up the Sismowine benchmark HHS1: A point source in a homogeneous medium with a planar free
    surface (https://sismowine.org/model/WP1_HHS1.pdf).
    """

    domain_offset = [-2.025, 0.0, -2.025]
    domain_size = [12.15, 12.15, 12.15]

    end_time = 10.0

    tracer_coordinates = [
        [0.000, 0.0, 0.693],
        [0.000, 0.0, 5.543],
        [0.000, 0.0, 10.392],
        [0.490, 0.0, 0.490],
        [3.919, 0.0, 3.919],
        [7.348, 0.0, 7.3480],
        [0.577, 0.0, 0.384],
        [4.612, 0.0, 3.075],
        [8.647, 0.0, 5.7640],
    ]

    def initial_conditions(self):
        return """
        Q[Shortcuts::rho] = 2.7;
        Q[Shortcuts::cp]  = 6.0;
        Q[Shortcuts::cs]  = 3.464;
"""
