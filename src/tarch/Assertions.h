// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/CompilerSpecificSettings.h"

#if PEANO_ASSERTIONS
#include "tarch/accelerator/CompileTarget.h"
#include "tarch/accelerator/accelerator.h"

namespace tarch {
  // Omits the noreturn attribute, because GCC reports a function as infinite recursion when its assertion message calls
  // it and the failure handler never returns.
  /*[[noreturn]]*/ void triggerAssertion(const std::string& assertionMessage);
} // namespace tarch

#define TARCH_ASSERTION_STRINGIFY_IMPLEMENTATION(x) #x
#define TARCH_ASSERTION_STRINGIFY(x) TARCH_ASSERTION_STRINGIFY_IMPLEMENTATION(x)

#if defined(__INTEL_LLVM_COMPILER)
// Leaves the marker empty, because the Intel compiler miscompiles or crashes on an OpenMP region without optimisation
// if a path of the region ends in an unreachable marker.
#define TARCH_ASSERTION_UNREACHABLE
#elif defined(__NVCOMPILER)
// Leaves the marker empty, because the NVIDIA compiler miscompiles an optimised loop body that inlines several
// assertions whose failed branch never returns.
#define TARCH_ASSERTION_UNREACHABLE
#else
// Ends the host branch in an unreachable marker, because GCC reports out-of-bounds accesses on the path after a failed
// assertion otherwise.
#define TARCH_ASSERTION_UNREACHABLE __builtin_unreachable();
#endif

// clang-format off
#define ASSERTION(expr, ...) \
  if (not static_cast<bool>(expr)) { \
    COMPILE_IF_ON_HOST( \
      [&]() __attribute__((noinline)) { \
        std::ostringstream assertionMessage; \
        assertionMessage << std::scientific << std::setprecision(20) << "Terminated because the assertion in file " \
                         << __FILE__ << ", line " << __LINE__ << " failed: " << #expr; \
        auto assertionAppendParameters = \
          [&](const auto&... parameters) { \
            if constexpr (sizeof...(parameters) > 0) { \
              assertionMessage << "\nParameters:"; \
              assertionMessage << "\n  " << std::left << std::setw(8) << "Index" << " | Value"; \
              assertionMessage << "\n  " << std::left << std::setw(8) << "-----" << " | -----"; \
              int  parameterNumber          = 0; \
              auto assertionAppendParameter = [&](const auto& parameter) { \
                assertionMessage << "\n  " << std::left << std::setw(8) << parameterNumber++ << " | " << parameter; \
              }; \
              (assertionAppendParameter(parameters), ...); \
            } \
          }; \
        assertionAppendParameters(__VA_ARGS__); \
        tarch::triggerAssertion(assertionMessage.str()); \
      }(); \
      TARCH_ASSERTION_UNREACHABLE \
    ) \
    COMPILE_IF_ON_DEVICE( \
      tarch::accelerator::abort( \
        "Terminated because the assertion in file " __FILE__ \
        ", line " TARCH_ASSERTION_STRINGIFY(__LINE__) " failed: " #expr \
        "\n" __VA_OPT__("  Parameters: " #__VA_ARGS__ "\n") \
      ); \
    ) \
  }
// clang-format on
#else
#define ASSERTION(...)
#endif
