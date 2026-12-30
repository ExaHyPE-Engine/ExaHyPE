// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

/**
 * @namespace tarch
 *
 * Contains the technical architecture, the layer that depends on third-party libraries alone.
 */
namespace tarch {
  struct InitConfiguration final {
    double mpiTimeoutWarning{0.0};
    double mpiDeadlockTimeout{0.0};
    bool   mpiRequestTrackingEnabled{false};
    bool   communicationThreadEnabled{false};
  };

  void init(int* argc, char*** argv, const tarch::InitConfiguration& configuration);
  void shutdown();
} // namespace tarch
