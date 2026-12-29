// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

/**
 * @file
 * Records a failure and lets the run continue, so every rank can still write its state before it stops.
 */
namespace tarch {
  void triggerNonCriticalAssertion(const std::string& requirement, const std::string& values);
  bool hasNonCriticalAssertionBeenViolated();
  int getNonCriticalAssertionRank();
  void adoptNonCriticalAssertionRank(int rank);
  void resetNonCriticalAssertion();
} // namespace tarch
