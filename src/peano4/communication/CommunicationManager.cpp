// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "CommunicationManager.h"

#include "tarch/Assertions.h"
#include "tarch/Termination.h"
#include "tarch/mpi/AbstractCommunicationManager.h"
#include "tarch/mpi/Collectives.h"
#include "tarch/mpi/Handles.h"
#include "tarch/mpi/Rank.h"

peano4::communication::CommunicationManager peano4::communication::CommunicationManager::_singleton;

peano4::communication::CommunicationManager&
peano4::communication::CommunicationManager::getInstance() {
  return _singleton;
}

void
peano4::communication::CommunicationManager::init() {
  int* rawMaxTag      = nullptr;
  int  attributeFound = 0;
  tarch::mpi::getAttribute(
    tarch::mpi::Rank::getInstance().getCommunicator(),
    MPI_TAG_UB,
    static_cast<void*>(&rawMaxTag),
    &attributeFound
  );
  if (attributeFound == 0 or rawMaxTag == nullptr) {
    tarch::terminateWithError("Terminated because the largest message tag of the MPI library cannot be read");
  }

  const int localMaxTag = *rawMaxTag;
  tarch::mpi::allreduce(&localMaxTag, &_maxTag, 1, MPI_INT, MPI_MIN, tarch::mpi::Rank::getInstance().getCommunicator());
  _nextTag = 0;

  tarch::mpi::duplicateCommunicator(tarch::mpi::Rank::getInstance().getCommunicator(), &_exchangeCommunicator);

  auto& progressManager = tarch::mpi::AbstractCommunicationManager::getInstance();
  progressManager.registerPoller([]() { return getInstance().pollInFlightTransfers(); });
  progressManager.start();
}

void
peano4::communication::CommunicationManager::shutdown() {
  auto& progressManager = tarch::mpi::AbstractCommunicationManager::getInstance();
  progressManager.finishPendingWork();
  progressManager.stop();

  // Waits before and after the release, because another rank may still use the communicator.
  tarch::mpi::barrier(tarch::mpi::Rank::getInstance().getCommunicator());

  if (_exchangeCommunicator != MPI_COMM_NULL) {
    tarch::mpi::freeCommunicator(&_exchangeCommunicator);
  }

  tarch::mpi::barrier(tarch::mpi::Rank::getInstance().getCommunicator());
}

MPI_Comm
peano4::communication::CommunicationManager::getCommunicator() const {
  ASSERTION(_exchangeCommunicator != MPI_COMM_NULL);
  return _exchangeCommunicator;
}

int
peano4::communication::CommunicationManager::reserveTag() {
  ASSERTION(_exchangeCommunicator != MPI_COMM_NULL);
  if (_nextTag > _maxTag) {
    tarch::terminateWithError(
      "Terminated because the next message tag " + std::to_string(_nextTag) + " exceeds the largest message tag "
      + std::to_string(_maxTag) + " of the MPI library"
    );
  }
  // Counts the tags without communication, so every rank has to reserve its tags in the same order.
  return _nextTag++;
}

void
peano4::communication::CommunicationManager::registerInFlightTransfer(std::function<bool()> pollTransfer) {
  ASSERTION(static_cast<bool>(pollTransfer));
  auto* const transfer = new InFlightTransfer{std::move(pollTransfer), nullptr};
  transfer->next       = _newInFlightTransfers.load(std::memory_order_relaxed);
  while (not _newInFlightTransfers
               .compare_exchange_weak(transfer->next, transfer, std::memory_order_release, std::memory_order_relaxed)) {
  }
}

bool
peano4::communication::CommunicationManager::pollInFlightTransfers() {
  auto* newTransfers = _newInFlightTransfers.exchange(nullptr, std::memory_order_acquire);
  while (newTransfers != nullptr) {
    auto* const next = newTransfers->next;
    _transfersBeingPolled.emplace_back(newTransfers);
    newTransfers = next;
  }

  std::erase_if(_transfersBeingPolled, [](const std::unique_ptr<InFlightTransfer>& transfer) {
    return transfer->poll();
  });

  return _transfersBeingPolled.empty() and _newInFlightTransfers.load(std::memory_order_relaxed) == nullptr;
}
