// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include <mpi.h>

/**
 * @namespace peano4::communication
 *
 * Contains the manager that polls the transfers in flight and the kernels that gather, scatter,
 * prolong and restrict.
 */
namespace peano4::communication {
  class CommunicationManager;
} // namespace peano4::communication

class peano4::communication::CommunicationManager final {
public:
  CommunicationManager(const CommunicationManager& other)            = delete;
  CommunicationManager(CommunicationManager&& other)                 = delete;
  CommunicationManager& operator=(const CommunicationManager& other) = delete;
  CommunicationManager& operator=(CommunicationManager&& other)      = delete;
  ~CommunicationManager()                                            = default;

  static peano4::communication::CommunicationManager& getInstance();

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

  static peano4::communication::CommunicationManager _singleton;

  MPI_Comm _exchangeCommunicator{MPI_COMM_NULL};

  int _tagUpperBound{0};

  int _nextTag{0};

  std::atomic<InFlightTransfer*> _newInFlightTransfers{nullptr};

  std::vector<std::unique_ptr<InFlightTransfer>> _transfersBeingPolled{};
};
