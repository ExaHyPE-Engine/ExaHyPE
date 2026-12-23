// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

/**
 * @namespace tarch
 *
 * tarch denotes the technical architecture. It calls only its own functions and third-party
 * libraries.
 */
namespace tarch {
  struct InitConfiguration {
    double mpiTimeoutWarning{0.0};
    double mpiDeadlockTimeout{0.0};
    bool   mpiRequestTrackingEnabled{false};
    bool   communicationThreadEnabled{false};
  };

  void init(int* argc, char*** argv, const tarch::InitConfiguration& configuration);
  void shutdown();
} // namespace tarch
