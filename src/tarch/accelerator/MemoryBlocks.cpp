// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "MemoryBlocks.h"

#include "tarch/Termination.h"
#include "tarch/instrumentation/Debug.h"
#include "tarch/instrumentation/Info.h"
#include "tarch/instrumentation/Warning.h"
#include "tarch/mpi/Rank.h"

tarch::accelerator::MemoryBlocks&
tarch::accelerator::MemoryBlocks::getInstance() {
  static MemoryBlocks instance;
  return instance;
}

void
tarch::accelerator::MemoryBlocks::clear() {
  const std::scoped_lock lock(_memoryBlockMutex);
  _memoryBlockTable.clear();
}

void
tarch::accelerator::MemoryBlocks::checkForMemoryLeaks() {
#if PEANO_DEBUG
  const std::scoped_lock lock(_memoryBlockMutex);

  if (not _memoryBlockTable.empty()) {
    LOG_WARNING(
      "Detected " << _memoryBlockTable.size() << " unfreed memory blocks on rank "
                  << tarch::mpi::Rank::getInstance().getRank() << " at the end of the run"
    );
  } else {
    LOG_INFO("Freed all memory blocks on rank " << tarch::mpi::Rank::getInstance().getRank());
  }

  for (const auto& [memoryBlock, size] : _memoryBlockTable) {
    LOG_DEBUG("Found an unfreed memory block at " << memoryBlock << " with " << size << " bytes");
  }
#endif
}

void
tarch::accelerator::MemoryBlocks::bookmarkMemoryBlock(void* memoryBlock, std::size_t size) {
#if PEANO_DEBUG
  LOG_DEBUG("Bookmarked the memory block at " << memoryBlock << " with " << size << " bytes");
  const std::scoped_lock lock(_memoryBlockMutex);
  _memoryBlockTable[memoryBlock] = size;
#endif
}

void
tarch::accelerator::MemoryBlocks::removeMemoryBlock(void* memoryBlock) {
#if PEANO_DEBUG
  const std::scoped_lock lock(_memoryBlockMutex);
  const auto             memoryBlockEntry = _memoryBlockTable.find(memoryBlock);
  if (memoryBlockEntry == _memoryBlockTable.end()) {
    std::ostringstream message;
    message << "Terminated because the program frees the unregistered memory block at " << memoryBlock;
    tarch::terminateWithError(message.str());
  }
  LOG_DEBUG("Removed the memory block at " << memoryBlock);
  _memoryBlockTable.erase(memoryBlockEntry);
#endif
}

std::size_t
tarch::accelerator::MemoryBlocks::getSizeOfMemoryBlock(void* memoryBlock) const {
#if PEANO_DEBUG
  const std::scoped_lock lock(_memoryBlockMutex);
  const auto             memoryBlockEntry = _memoryBlockTable.find(memoryBlock);
  if (memoryBlockEntry == _memoryBlockTable.end()) {
    std::ostringstream message;
    message << "Terminated because the program queries the size of the unregistered memory block at " << memoryBlock;
    tarch::terminateWithError(message.str());
  }
  return memoryBlockEntry->second;
#else
  return 0;
#endif
}
