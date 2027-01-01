# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
from .scenario import Scenario


class PointSourceScenario(Scenario):
    """Collects the parameters that every scenario with a point source sets."""

    source_location = (0.0, 2.0, 0.0)

    def point_source(self):
        return """
  ASSERTION(n == 0, n);

  constexpr double PeakTime      = 0.1;
  constexpr double SeismicMoment = 1000.0;
  forceVector             = {};
  forceVector.sigma(0, 2) = -SeismicMoment * t / (PeakTime * PeakTime) * std::exp(-t / PeakTime);
  forceVector.sigma(0, 2) /= Q.jacobian;
"""

    def init_point_source(self):
        x, y, z = self.source_location
        return f"""
  location[0] = _curvi->invertProjection({{{x}, {y}, {z}}});
"""
