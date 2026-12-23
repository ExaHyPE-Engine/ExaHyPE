# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import os
import sys

from .scenario import Scenario

sys.path.insert(0, os.path.abspath("../equations"))
from equations import NavierStokes


class NavierStokesBubbles(Scenario):
    """Sets up cloud formations of the compressible Navier-Stokes equations
    (https://doi.org/10.1007/978-3-030-43229-4_27).
    """

    _dimensions = 2
    _offset = -500.0
    _domain_size = 1000.0
    _periodic_bc = False
    _end_time = 100

    cv = 1 / (1.4 - 1) * 287.058
    _equation = NavierStokes(
        dimensions=2,
        use_advection=False,
        use_background_state=True,
        use_gravity=True,
        gamma=1.4,
        cv=cv,
        gas_constant=287.058,
        reference_viscosity=0.01,
        prandtl_number=0.71,
    )

    _reference_pressure = 100000.0
    _background_potential_temperature = 300.0

    def __init__(self):
        return

    def evaluate_perturbation(self):
        raise NotImplementedError(
            "Terminated because the scenario calls the perturbation of the generic "
            "bubble setup. Define the perturbation in a subclass"
        )

    def evaluate_hydrostatic_pressure(self):
        return """
  const auto pressure = std::pow(
    (1 - 1 / AdiabaticIndex) *
        (std::pow(std::pow(AdiabaticIndex, AdiabaticIndex / (AdiabaticIndex - 1)) *
                      ReferencePressure,
                  (AdiabaticIndex - 1) / AdiabaticIndex) /
            (AdiabaticIndex - 1) -
        Gravity * std::pow(ReferencePressure, GasConstant / IsobaricHeatCapacity) *
            (x[DIMENSIONS-1] - DomainOffset[DIMENSIONS-1]) /
            (GasConstant * BackgroundPotentialTemperature)),
    AdiabaticIndex / (AdiabaticIndex - 1)
  );
"""

    def initial_conditions(self):
        return (
            """

  constexpr auto AdiabaticIndex = 1.4;
  constexpr auto GasConstant = 287.058;
  constexpr auto IsobaricHeatCapacity = AdiabaticIndex / (AdiabaticIndex - 1) * GasConstant;
  constexpr auto ReferencePressure = """
            + str(self._reference_pressure)
            + """;
  constexpr auto BackgroundPotentialTemperature = """
            + str(self._background_potential_temperature)
            + """;
  constexpr auto Gravity = 9.81;
  constexpr auto HeatRelease = 0;

  """
            + self.evaluate_perturbation()
            + """

  const auto potentialTemperature = BackgroundPotentialTemperature + perturbation;

  std::fill_n(Q, NumberOfUnknowns+NumberOfAuxiliaryVariables, 0);

  // Computes the state from the perturbed potential temperature. """
            + (self.evaluate_hydrostatic_pressure())
            + """
  const auto temperature = potentialTemperature *
    std::pow((pressure / ReferencePressure), GasConstant / IsobaricHeatCapacity
  );

  const auto rho = pressure / (GasConstant * temperature);
  const auto height = x[DIMENSIONS-1] - DomainOffset[DIMENSIONS-1];
  Q[Shortcuts::rho] = rho;
  Q[Shortcuts::height] = height;

  const auto* const j = &Q[Shortcuts::j];
  const auto Z = perturbation;
  """
            + self._equation.evaluate_energy()
            + """

  Q[Shortcuts::E] = E;

  // Computes the background state from the unperturbed potential temperature.
  const auto backgroundTemperature = BackgroundPotentialTemperature *
    std::pow((pressure / ReferencePressure), GasConstant / IsobaricHeatCapacity
  );
  const auto backgroundRho = pressure / (GasConstant * backgroundTemperature);
  Q[Shortcuts::backgroundstate+0] = backgroundRho;
  Q[Shortcuts::backgroundstate+1] = pressure;
"""
        )

    def boundary_conditions(self):
        return (
            """
  constexpr auto AdiabaticIndex = 1.4;
  constexpr auto GasConstant = 287.058;
  constexpr auto IsobaricHeatCapacity = AdiabaticIndex / (AdiabaticIndex - 1) * GasConstant;
  constexpr auto ReferencePressure = """
            + str(self._reference_pressure)
            + """;
  constexpr auto BackgroundPotentialTemperature = """
            + str(self._background_potential_temperature)
            + """;
  constexpr auto Gravity = 9.81;
  constexpr auto HeatRelease = 0;

  for (int value = 0; value < NumberOfUnknowns + NumberOfAuxiliaryVariables; value++) {
    Qoutside[value] = Qinside[value];
  }

  // Mirrors the normal momentum, because the normal velocity is zero at the wall.
  Qoutside[Shortcuts::j+normal] = -Qinside[Shortcuts::j+normal];

  // Sets the outside density and pressure to the hydrostatic background state. """
            + (self.evaluate_hydrostatic_pressure())
            + """
  const auto temperature = BackgroundPotentialTemperature *
    std::pow((pressure / ReferencePressure), GasConstant / IsobaricHeatCapacity);

  const auto rho = pressure / (GasConstant * temperature);
  const auto height = Qoutside[Shortcuts::height];
  const auto* const j = &Qoutside[Shortcuts::j];

  Qoutside[Shortcuts::rho] = rho;
  Qoutside[Shortcuts::backgroundstate+0] = Qoutside[Shortcuts::rho];
  Qoutside[Shortcuts::backgroundstate+1] = pressure;

  const auto Z = 0;
  """
            + self._equation.evaluate_energy()
            + """
  Qoutside[Shortcuts::E] = E;
"""
        )

    # Plots the potential temperature, because the bubbles hardly show in the conserved variables.
    def mapQuantities(self):
        return (
            """
void examples::exahype2::aderdg::ADERDGSolver::mapQuantities(
  [[maybe_unused]] const double* const NOALIAS  Q,
  [[maybe_unused]] double* const NOALIAS  outputQuantities
){
  constexpr auto AdiabaticIndex = 1.4;
  constexpr auto GasConstant = 287.058;
  constexpr auto IsobaricHeatCapacity = AdiabaticIndex / (AdiabaticIndex - 1) * GasConstant;
  constexpr auto ReferencePressure = """
            + str(self._reference_pressure)
            + """;
  constexpr auto Gravity = 9.81;
  constexpr auto HeatRelease = 0;

  const auto* const j = &Q[Shortcuts::j];
  const auto E = Q[Shortcuts::E];
  const auto rho = Q[Shortcuts::rho];
  const auto height = Q[Shortcuts::height];

  const auto Z = 0;
  """
            + self._equation.evaluate_pressure()
            + """

  outputQuantities[Shortcuts::rho] = rho;
  outputQuantities[Shortcuts::j+0] = Q[Shortcuts::j+0]/rho;
  outputQuantities[Shortcuts::j+1] = Q[Shortcuts::j+1]/rho;
#if DIMENSIONS == 3
  outputQuantities[Shortcuts::j+2] = Q[Shortcuts::j+2]/rho;
#endif
  outputQuantities[Shortcuts::E] = pressure;

  const auto temperature = pressure/(GasConstant * rho);
  const auto potentialTemperature = temperature / std::pow((pressure / ReferencePressure), (GasConstant / IsobaricHeatCapacity));

  outputQuantities[Shortcuts::height] = potentialTemperature;
}
"""
        )


class NavierStokesCosineBubble(NavierStokesBubbles):
    """Sets up a single warm bubble that rises and diffuses in a homogeneous domain."""

    def evaluate_perturbation(self):
        return """
  const tarch::la::Vector<DIMENSIONS, double> bubbleCentre = {
    0, -150
#if DIMENSIONS == 3
    ,-150
#endif
  };

  constexpr double BubbleRadius = 250;
  constexpr auto TemperatureDifference = 0.5;

  const auto distance = tarch::la::norm2(x-bubbleCentre);
  const auto perturbation = distance <= BubbleRadius ?
    TemperatureDifference / 2 * (1 + std::cos((std::numbers::pi * distance) / BubbleRadius))
    : 0;
"""


class NavierStokesTwoBubbles(NavierStokesBubbles):
    """Sets up a warm bubble beneath a cold bubble that collide and mix."""

    def evaluate_perturbation(self):
        return """
  const tarch::la::Vector<DIMENSIONS, double> hotBubbleCentre = {
    0, -200
#if DIMENSIONS == 3
    ,-200
#endif
  };

  const tarch::la::Vector<DIMENSIONS, double> coldBubbleCentre = {
    60, 140
#if DIMENSIONS == 3
    ,140
#endif
  };

  constexpr double DecayLength               = 50.;
  constexpr double HotBubbleRadius           = 150;
  constexpr double ColdBubbleRadius          = 0;
  constexpr double HotTemperatureDifference  = 0.5;
  constexpr double ColdTemperatureDifference = -0.15;

  const auto hotBubbleDistance = tarch::la::norm2(x-hotBubbleCentre) - HotBubbleRadius;
  auto perturbation = hotBubbleDistance <= 0 ? HotTemperatureDifference
    : HotTemperatureDifference * std::exp(-(hotBubbleDistance * hotBubbleDistance) / (DecayLength * DecayLength));

  const auto coldBubbleDistance = tarch::la::norm2(x-coldBubbleCentre) - ColdBubbleRadius;
  perturbation += ColdTemperatureDifference * std::exp(-(coldBubbleDistance * coldBubbleDistance) / (DecayLength * DecayLength));
"""
