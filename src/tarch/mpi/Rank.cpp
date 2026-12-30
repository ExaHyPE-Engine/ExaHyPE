// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "Rank.h"

#include "tarch/Assertions.h"
#include "tarch/instrumentation/Error.h"
#include "tarch/instrumentation/Warning.h"
#include "tarch/mpi/Diagnostics.h"

namespace {
  std::atomic<int> errorCodeOfAbort{EXIT_FAILURE};
} // namespace

int tarch::mpi::Rank::_maxTag      = -1;
int tarch::mpi::Rank::_nextFreeTag = 0;

tarch::mpi::Rank tarch::mpi::Rank::_singleton;

int
tarch::mpi::Rank::reserveFreeTag(const std::string& fullQualifiedMessageName, const int numberOfTags) {
  ASSERTION(numberOfTags >= 1, fullQualifiedMessageName, numberOfTags);
  const int firstReservedTag = _nextFreeTag;
  _nextFreeTag += numberOfTags;

  validateReservedTagsAreSupported();

  return firstReservedTag;
}

bool
tarch::mpi::Rank::isInitialised() const {
  return _initIsCalled;
}

void
tarch::mpi::Rank::shutdown() {
  ASSERTION(_rank != -1);

  const int errorCode = MPI_Finalize();
  if (errorCode != MPI_SUCCESS) {
    LOG_ERROR("Cannot shut down the MPI library. " << tarch::mpi::mpiReturnValueToString(errorCode));
  }

  _rank         = -1;
  _initIsCalled = false;
}

int
tarch::mpi::Rank::getGlobalMasterRank() {
  return 0;
}

bool
tarch::mpi::Rank::isGlobalMaster() const {
  ASSERTION(_initIsCalled);
  return getRank() == getGlobalMasterRank();
}

void
tarch::mpi::Rank::validateReservedTagsAreSupported() {
  const int maxReservedTag = _nextFreeTag - 1;
  if (_maxTag >= 0 and maxReservedTag > _maxTag) {
    LOG_WARNING(
      "Detected reserved message tags up to " << maxReservedTag << ", above the largest message tag " << _maxTag
                                              << " of the MPI library"
    );
  }
}

bool
tarch::mpi::Rank::init(int* const argc, char*** const argv) {
  int mpiResult = MPI_Init_thread(argc, argv, MPI_THREAD_MULTIPLE, &_providedThreadLevelSupport);
  if (mpiResult == MPI_SUCCESS and _providedThreadLevelSupport != MPI_THREAD_MULTIPLE) {
    std::cerr << "Terminated because the MPI library supports calls from one thread at a time. Use an MPI library that "
                 "supports calls from several threads at once"
              << std::endl;
    MPI_Abort(MPI_COMM_WORLD, -1);
    return false;
  }

  if (mpiResult != MPI_SUCCESS) {
    std::cerr << "Cannot start the MPI library. " + tarch::mpi::mpiReturnValueToString(mpiResult) << std::endl;
    return false;
  }

  mpiResult = MPI_Comm_size(MPI_COMM_WORLD, &_numberOfRanks);
  if (mpiResult != MPI_SUCCESS) {
    std::cerr << "Cannot read the number of ranks from the MPI library. "
        + tarch::mpi::mpiReturnValueToString(mpiResult)
              << std::endl;
    return false;
  }

  mpiResult = MPI_Comm_rank(MPI_COMM_WORLD, &_rank);
  if (mpiResult != MPI_SUCCESS) {
    std::cerr << "Cannot read the rank of this process from the MPI library. "
        + tarch::mpi::mpiReturnValueToString(mpiResult)
              << std::endl;
    return false;
  }

  // Reads the upper tag bound through a pointer, because MPI returns a pointer to it.
  int   attributeFound{0};
  void* rawMaxTag{nullptr};
  MPI_Comm_get_attr(MPI_COMM_WORLD, MPI_TAG_UB, static_cast<void*>(&rawMaxTag), &attributeFound);
  if (attributeFound != 0) {
    _maxTag = *static_cast<int*>(rawMaxTag);
  } else {
    std::cerr << "Cannot read the largest message tag of the MPI library" << std::endl;
    return false;
  }

  MPI_Comm_set_errhandler(MPI_COMM_WORLD, MPI_ERRORS_RETURN);

  MPI_Comm nodeCommunicator{MPI_COMM_NULL};
  MPI_Comm_split_type(MPI_COMM_WORLD, MPI_COMM_TYPE_SHARED, _rank, MPI_INFO_NULL, &nodeCommunicator);
  int nodeRank{0};
  MPI_Comm_rank(nodeCommunicator, &nodeRank);
  MPI_Comm_size(nodeCommunicator, &_numberOfRanksOnNode);
  MPI_Comm_free(&nodeCommunicator);
  _rankOnNode              = nodeRank;
  _isNodeMaster            = (nodeRank == 0);
  const int nodeMasterFlag = _isNodeMaster ? 1 : 0;
  MPI_Allreduce(&nodeMasterFlag, &_numberOfNodes, 1, MPI_INT, MPI_SUM, MPI_COMM_WORLD);

  _initIsCalled = true;
  return true;
}

int
tarch::mpi::Rank::getNumberOfNodes() const {
  return _numberOfNodes;
}

int
tarch::mpi::Rank::getNumberOfRanksOnNode() const {
  return _numberOfRanksOnNode;
}

int
tarch::mpi::Rank::getRankOnNode() const {
  return _rankOnNode;
}

bool
tarch::mpi::Rank::isNodeMaster() const {
  return _isNodeMaster;
}

int
tarch::mpi::Rank::getRank() const {
  return _rank;
}

int
tarch::mpi::Rank::getNumberOfRanks() const {
  ASSERTION(_initIsCalled);
  return _numberOfRanks;
}

tarch::mpi::Rank&
tarch::mpi::Rank::getInstance() {
  return _singleton;
}

MPI_Comm
tarch::mpi::Rank::getCommunicator() const {
  ASSERTION(_initIsCalled);
  return _communicator;
}

void
tarch::mpi::abort(const int errorCode) {
  std::cout.flush();
  std::cerr.flush();
  errorCodeOfAbort.store(errorCode);
  // Registers an exit handler, because MPI may end the process itself and the destructors of static objects could then
  // hang.
  if (std::atexit(tarch::mpi::endRankWithErrorCodeOfAbort) != 0) {
    std::_Exit(errorCode);
  }
  int mpiInitialised{0};
  MPI_Initialized(&mpiInitialised);
  if (mpiInitialised != 0) {
    int mpiFinalised{0};
    MPI_Finalized(&mpiFinalised);
    if (mpiFinalised == 0) {
      MPI_Abort(MPI_COMM_WORLD, errorCode);
    }
  }
  std::_Exit(errorCode);
}

void
tarch::mpi::endRankWithErrorCodeOfAbort() {
  std::cout.flush();
  std::cerr.flush();
  std::_Exit(errorCodeOfAbort.load());
}
