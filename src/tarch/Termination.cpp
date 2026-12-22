// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "Termination.h"

#include "tarch/instrumentation/Log.h"
#include "tarch/mpi/Rank.h"

namespace {
  enum class TerminationOutputState { Pending, Writing };

  [[noreturn]] void terminateAfterUncaughtException() {
    tarch::terminateWithError(tarch::getDescriptionOfException(std::current_exception()));
  }
} // namespace

/**
 * Returns the error message for an exception that reaches std::terminate(). An empty pointer stands
 * for a call of std::terminate() without an exception.
 */
std::string
tarch::getDescriptionOfException(const std::exception_ptr& exception) {
  if (not exception) {
    return "std::terminate() ends the program without an exception.";
  }
  try {
    std::rethrow_exception(exception);
  } catch (const std::exception& caughtException) {
    return std::string("An uncaught exception ends the program: ") + caughtException.what();
  } catch (...) {
    return "An uncaught exception of an unknown type ends the program.";
  }
}

/**
 * Lets std::terminate() end the program through terminateWithError(). An uncaught exception then
 * writes its message to the log and stops every rank.
 */
void
tarch::installTerminateHandler() {
  std::set_terminate(terminateAfterUncaughtException);
}

/**
 * Logs the first fatal message with the location of its caller, flushes the output streams and
 * calls tarch::mpi::abort(). Only the first caller writes and aborts. Every later caller yields
 * until the process ends. A call from inside the first one, such as a failing assertion in the
 * logger, writes its message to std::cerr and aborts at once.
 */
[[noreturn]] void
tarch::terminateWithError(const std::string_view message, const int errorCode, const std::source_location location) {
  static std::atomic<TerminationOutputState> outputState{TerminationOutputState::Pending};
  thread_local bool                          terminating{false};
  if (terminating) {
    std::cerr << message << '\n';
    tarch::mpi::abort(errorCode);
  }
  terminating = true;

  auto expectedState = TerminationOutputState::Pending;
  if (outputState.compare_exchange_strong(expectedState, TerminationOutputState::Writing)) {
    try {
      std::cout.flush();
      std::cerr.flush();
      const auto scopeName = tarch::instrumentation::Log::makeScopeName(
        location.function_name(),
        location.function_name(),
        location.file_name()
      );
      tarch::instrumentation::Log::errorWithScopeName(scopeName, message);
      tarch::instrumentation::Log::flushBeforeAssertion();
    } catch (...) {
      std::cerr << message << '\n';
      std::cerr.flush();
    }
    tarch::mpi::abort(errorCode);
  }

  while (true) {
    std::this_thread::yield();
  }
}
