# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import os
import sys

from .scenario import Scenario

sys.path.insert(0, os.path.abspath("../equations"))
from equations import Elastic


class ElasticRickerPulse(Scenario):
    """Reproduces the Ricker pulse of Käser, Herrmann & de la Puente,
    https://doi.org/10.1111/j.1365-246X.2008.03781.x (section 2.2, p. 992).
    """

    _offset = 0.0
    _domain_size = 30.0
    _periodic_bc = True
    _dimensions = 2

    def __init__(self, iterations=1):
        self._end_time = self._domain_size * iterations
        self._equation = Elastic(dimensions=2)

    def initial_conditions(self):
        return """
  constexpr auto ShearModulus       = 1;
  constexpr auto FirstLameParameter = 2;

  constexpr auto Density    = 1;
  constexpr auto PWaveSpeed = 2;
  constexpr auto SWaveSpeed = 1;

  // Adds the periodic image of the pulse, because the pulse in the leftmost cell reaches across the left edge.
  const auto tau  = 1.25*std::numbers::pi*(x[0]-h[0]/2);
  const auto tau2 = 1.25*std::numbers::pi*(x[0]-DomainSize[0]-h[0]/2);
  const auto amplitudeX = (1-2*tau*tau)*std::exp(-tau*tau) + (1-2*tau2*tau2)*std::exp(-tau2*tau2);
  constexpr auto AmplitudeY = 0.;

  // Orders the three stress entries as xx, yy and xy.
  Q[Shortcuts::sigma+0] = -amplitudeX*(FirstLameParameter+2*ShearModulus) + AmplitudeY*FirstLameParameter;
  Q[Shortcuts::sigma+1] = -amplitudeX*FirstLameParameter + AmplitudeY*(FirstLameParameter+2*ShearModulus);
  Q[Shortcuts::sigma+2] = 0;

  Q[Shortcuts::v+0] = amplitudeX*PWaveSpeed;
  Q[Shortcuts::v+1] = AmplitudeY*PWaveSpeed;

  Q[Shortcuts::rho] = Density;
  Q[Shortcuts::cp]  = PWaveSpeed;
  Q[Shortcuts::cs]  = SWaveSpeed;
"""

    def analytical_solution(self):
        # Needs at least four grid levels with four nodes per axis, because the quadrature points
        # of a coarser grid miss the narrow pulse.
        return """
  constexpr auto PWaveSpeed = 2;

  // Computes the cell size of the finest level, because the pulse starts at the centre of the leftmost cell.
  double h = DomainSize[0];
  for (int level = 0; level < parameters.maxGridLevels; level++) {
    h /= peano4::SubdivisionFactor;
  }

  auto distance = x[0] - PWaveSpeed*t - h/2;
  // Measures the distance to the closest periodic image of the pulse.
  distance -= DomainSize[0] * std::round(distance / DomainSize[0]);
  const auto tau  = 1.25*std::numbers::pi*(distance);
  const auto amplitudeX = (1-2*tau*tau)*std::exp(-tau*tau);

  solution[Shortcuts::sigma+0] = Q[Shortcuts::sigma+0];
  solution[Shortcuts::sigma+1] = Q[Shortcuts::sigma+1];
  solution[Shortcuts::sigma+2] = Q[Shortcuts::sigma+2];

  solution[Shortcuts::v+0] = amplitudeX*PWaveSpeed;
  solution[Shortcuts::v+1] = Q[Shortcuts::v+1];
"""
