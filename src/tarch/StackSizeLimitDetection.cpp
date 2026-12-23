// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "StackSizeLimitDetection.h"

#include "tarch/MemoryUsage.h"
#include "tarch/instrumentation/Debug.h"
#include "tarch/instrumentation/Error.h"
#include "tarch/instrumentation/Warning.h"

#if not defined(_WIN32)
#include <sys/resource.h>

namespace {
  std::string formatMemorySize(unsigned long long bytes) {
    const auto         format = tarch::chooseMemoryUsageFormat(bytes);
    std::ostringstream result;
    result << tarch::convertMemorySize(bytes, format) << " " << tarch::toString(format);
    return result.str();
  }

  const tarch::StackSizeLimit& getCachedStackSizeLimit() {
    static const tarch::StackSizeLimit stackSizeLimit = tarch::StackSizeLimit::detect();
    return stackSizeLimit;
  }
} // namespace
#endif

tarch::StackSizeLimit
tarch::StackSizeLimit::detect() {
  StackSizeLimit result;

#if defined(_WIN32)
  return result;
#else
  struct rlimit stackLimit{};
  if (getrlimit(RLIMIT_STACK, &stackLimit) != 0) {
    return result;
  }

  result.detected  = true;
  result.unlimited = stackLimit.rlim_cur == RLIM_INFINITY;
  if (not result.unlimited) {
    result.bytes = static_cast<unsigned long long>(stackLimit.rlim_cur);
  }
  return result;
#endif
}

std::string
tarch::detectStackSizeLimit() {
#if defined(_WIN32)
  LOG_WARNING("Detected Windows. The run skips the check of the stack size limit");
  return "Unknown";
#else
  const auto& stackSizeLimit = getCachedStackSizeLimit();

  constexpr unsigned long long RecommendedMinimumStackLimitInKiB = 0x200'000ULL;
  constexpr unsigned long long RecommendedMinimumStackLimit      = RecommendedMinimumStackLimitInKiB * tarch::KiB;

  if (not stackSizeLimit.detected) {
    LOG_ERROR("Cannot read the stack size limit");
    return "Unknown";
  }

  if (stackSizeLimit.unlimited) {
    return "Unlimited";
  }

  const auto currentLimitInKiB = stackSizeLimit.bytes / tarch::KiB;
  if (stackSizeLimit.bytes < RecommendedMinimumStackLimit) {
    LOG_DEBUG(
      "Found a stack size of " << currentLimitInKiB << " KiB (=" << formatMemorySize(stackSizeLimit.bytes)
                               << "), below the recommended minimum of " << RecommendedMinimumStackLimitInKiB
                               << " KiB (=" << formatMemorySize(RecommendedMinimumStackLimit)
                               << "). Increase the stack size with the command 'ulimit -Ss unlimited'"
    );
  }
  return std::to_string(currentLimitInKiB) + " KiB (=" + formatMemorySize(stackSizeLimit.bytes) + ")";
#endif
}
