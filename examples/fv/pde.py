# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
compute_primitive_variables = r"""
  const auto inverseDensity = 1.0 / Q[Shortcuts::rho];
  const auto u0 = Q[Shortcuts::rhoU + 0] * inverseDensity;
  const auto u1 = Q[Shortcuts::rhoU + 1] * inverseDensity;
#if DIMENSIONS == 3
  const auto u2 = Q[Shortcuts::rhoU + 2] * inverseDensity;
#endif

#if DIMENSIONS == 3
  const auto velocitySquared = tarch::la::sumOfSquaresInOrderOfMagnitude(u0, u1, u2);
#else
  const auto squareOfU0      = tarch::la::productRoundedOnce(u0, u0);
  const auto squareOfU1      = tarch::la::productRoundedOnce(u1, u1);
  const auto velocitySquared = squareOfU0 + squareOfU1;
#endif

  const auto normalVelocity = Q[Shortcuts::rhoU + normal] * inverseDensity;
  const auto internalEnergy = Q[Shortcuts::rhoE] - 0.5 * Q[Shortcuts::rho] * velocitySquared;
  const auto p = (GAMMA - 1.0) * internalEnergy;
"""

max_eigenvalue = rf"""
  {compute_primitive_variables}
  const auto soundSpeed = std::sqrt(GAMMA * p * inverseDensity);
  auto result = std::fmax(0.0, std::fabs(normalVelocity - soundSpeed));
  result = std::fmax(result, std::fabs(normalVelocity + soundSpeed));
  return result;
"""

flux = rf"""
  {compute_primitive_variables}

  F[Shortcuts::rho] = Q[Shortcuts::rhoU + normal];

  F[Shortcuts::rhoU + 0] = Q[Shortcuts::rhoU + 0] * normalVelocity;
  F[Shortcuts::rhoU + 1] = Q[Shortcuts::rhoU + 1] * normalVelocity;
#if DIMENSIONS == 3
  F[Shortcuts::rhoU + 2] = Q[Shortcuts::rhoU + 2] * normalVelocity;
#endif

  F[Shortcuts::rhoU + normal] += p;

  F[Shortcuts::rhoE] = (Q[Shortcuts::rhoE] + p) * normalVelocity;
"""

source_term = r"""
  S[Shortcuts::rho]       = 0.0;
  S[Shortcuts::rhoU + 0]  = 0.0;
  S[Shortcuts::rhoU + 1]  = -Q[Shortcuts::rho] * GRAVITY;
#if DIMENSIONS == 3
  S[Shortcuts::rhoU + 2]  = 0.0;
#endif
  S[Shortcuts::rhoE]      = -Q[Shortcuts::rhoU + 1] * GRAVITY;
"""
