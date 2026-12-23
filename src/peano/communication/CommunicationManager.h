// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include <mpi.h>

namespace peano::communication {
  class CommunicationManager;
} // namespace peano::communication

/**
 * Owns the communicator of the halo and migration messages, reserves their tags and polls the
 * posted transfers. Every rank calls init() at the same time.
 */
class peano::communication::CommunicationManager final {
public:
  CommunicationManager(const CommunicationManager&)            = delete;
  CommunicationManager(CommunicationManager&&)                 = delete;
  CommunicationManager& operator=(const CommunicationManager&) = delete;
  CommunicationManager& operator=(CommunicationManager&&)      = delete;
  ~CommunicationManager()                                      = default;

  static peano::communication::CommunicationManager& getInstance();

  void init();
  void shutdown();

  [[nodiscard]] MPI_Comm getCommunicator() const;
  [[nodiscard]] int reserveTag();

  void registerInFlightTransfer(std::function<bool()> pollTransfer);

private:
  CommunicationManager() = default;

  bool pollInFlightTransfers();

  struct InFlightTransfer final {
    std::function<bool()> poll{};
    InFlightTransfer*     next{nullptr};
  };

  static peano::communication::CommunicationManager _singleton;

  MPI_Comm _exchangeCommunicator{MPI_COMM_NULL};

  int _tagUpperBound{0};

  int _nextTag{0};

  std::atomic<InFlightTransfer*> _newInFlightTransfers{nullptr};

  std::vector<std::unique_ptr<InFlightTransfer>> _transfersBeingPolled{};
};
