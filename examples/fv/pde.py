# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
compute_primitive_variables = r"""
  const auto inverseDensity = 1.0 / Q.rho;
  const auto u0 = Q.rhoU[0] * inverseDensity;
  const auto u1 = Q.rhoU[1] * inverseDensity;
#if DIMENSIONS == 3
  const auto u2 = Q.rhoU[2] * inverseDensity;
#endif

#if DIMENSIONS == 3
  const auto velocitySquared = tarch::la::sumOfSquaresInOrderOfMagnitude(u0, u1, u2);
#else
  const auto squareOfU0      = tarch::la::productRoundedOnce(u0, u0);
  const auto squareOfU1      = tarch::la::productRoundedOnce(u1, u1);
  const auto velocitySquared = squareOfU0 + squareOfU1;
#endif

  const auto normalVelocity = Q.rhoU[normal] * inverseDensity;
  const auto internalEnergy = Q.rhoE - 0.5 * Q.rho * velocitySquared;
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

  F.rho  = Q.rhoU[normal];
  F.rhoU = Q.rhoU * normalVelocity;
  F.rhoU[normal] += p;
  F.rhoE = (Q.rhoE + p) * normalVelocity;
"""

source_term = r"""
  S         = {};
  S.rhoU[1] = -Q.rho * GRAVITY;
  S.rhoE    = -Q.rhoU[1] * GRAVITY;
"""
