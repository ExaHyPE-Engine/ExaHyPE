// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "Runtime.h"

#include "tarch/CompilerSpecificSettings.h"
#include "tarch/EnvironmentVariables.h"
#include "tarch/instrumentation/Debug.h"
#include "tarch/mpi/Rank.h"

#include <omp.h>

#ifdef COMPILER_HAS_SYSINFO
#include <sched.h>
#endif

#ifdef __GLIBC__
#include <malloc.h>
#endif

std::string
tarch::tasking::printUnmaskedThreads() {
  std::ostringstream output;
  output << "(";
#ifdef COMPILER_HAS_SYSINFO
  cpu_set_t mask{};
  if (sched_getaffinity(0, sizeof(cpu_set_t), &mask) == 0) {
    const auto numberOfProcessors =
      std::min(static_cast<unsigned int>(CPU_SETSIZE), std::thread::hardware_concurrency());
    for (auto processorIndex = 0U; processorIndex < numberOfProcessors; processorIndex++) {
      if (CPU_ISSET(processorIndex, &mask) != 0) {
        output << "x";
      } else {
        output << "o";
      }
    }
  } else {
    output << " -- not available -- ";
  }
#else
  output << " -- not available -- ";
#endif
  output << ")";
  return output.str();
}

int
tarch::tasking::getNumberOfUnmaskedThreads() {
#ifdef COMPILER_HAS_SYSINFO
  cpu_set_t mask{};
  if (sched_getaffinity(0, sizeof(cpu_set_t), &mask) != 0) {
    return std::max(1, omp_get_num_procs());
  }

  int result = 0;
  for (auto processorIndex = 0; processorIndex < CPU_SETSIZE; processorIndex++) {
    if (CPU_ISSET(processorIndex, &mask) != 0) {
      result++;
    }
  }

  return result;
#else
  return static_cast<int>(std::thread::hardware_concurrency());
#endif
}

bool
tarch::tasking::oversubscribesNode() {
  const int numberOfUnmaskedThreads = tarch::tasking::getNumberOfUnmaskedThreads();
  int       threadsPerRank          = numberOfUnmaskedThreads;
  if (const auto variable = tarch::getEnvironmentVariable("OMP_NUM_THREADS"); variable.has_value()) {
    const std::string_view value(*variable);
    int                    requestedThreadsPerRank = 0;
    const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), requestedThreadsPerRank);
    if (error == std::errc() and requestedThreadsPerRank > 0) {
      threadsPerRank = requestedThreadsPerRank;
    }
  }
  const int processorsPerNode =
    std::max(static_cast<int>(std::thread::hardware_concurrency()), numberOfUnmaskedThreads);
  return threadsPerRank > numberOfUnmaskedThreads
    or tarch::mpi::Rank::getInstance().getNumberOfRanksOnNode() * threadsPerRank > processorsPerNode;
}

tarch::tasking::Runtime&
tarch::tasking::Runtime::getInstance() {
  static tarch::tasking::Runtime instance{};
  return instance;
}

bool
tarch::tasking::Runtime::init() {
#ifdef __GLIBC__
  // Sets a large top padding, so the arena growth of glibc and its serialised page protection calls leave the first
  // parallel region.
  if (mallopt(M_TOP_PAD, 128 * 1024 * 1024) == 0) {
    LOG_DEBUG("Continuing without the top padding because the allocator rejected it");
  }
#endif
  // Lets the teams of an oversubscribed node sleep while they wait, because a team thread that spins at a barrier takes
  // the core of another rank.
  if (tarch::tasking::oversubscribesNode() and not tarch::getEnvironmentVariable("OMP_WAIT_POLICY").has_value()) {
    tarch::setEnvironmentVariable("OMP_WAIT_POLICY", "passive");
#ifdef KMP_VERSION_MAJOR
    // Sets the policy through the LLVM runtime too, because a log line may have started the runtime before this call.
    kmp_set_library_throughput();
    kmp_set_blocktime(0);
#endif
  }
  const int maxNumberOfThreads = std::min(omp_get_num_procs(), omp_get_max_threads());
  omp_set_num_threads(maxNumberOfThreads);
  _numberOfThreads = omp_get_max_threads();

  if (_numberOfThreads > tarch::tasking::getNumberOfUnmaskedThreads()) {
    LOG_DEBUG(
      "Configured more threads (" << _numberOfThreads << ") than the unmasked threads provide ("
                                  << tarch::tasking::getNumberOfUnmaskedThreads() << ")"
    );
    LOG_DEBUG("Unmasked threads: " << tarch::tasking::printUnmaskedThreads());
  }

  return tarch::tasking::Runtime::isInitialised();
}

bool
tarch::tasking::Runtime::isInitialised() const {
  return _numberOfThreads > 0;
}

int
tarch::tasking::Runtime::getNumberOfThreads() const {
  return _numberOfThreads;
}

int
tarch::tasking::Runtime::getThreadNumber() const {
  return omp_get_thread_num();
}

int
tarch::tasking::Runtime::getCoreNumber() const {
#ifdef COMPILER_HAS_SYSINFO
  return sched_getcpu();
#else
  return 0;
#endif
}
