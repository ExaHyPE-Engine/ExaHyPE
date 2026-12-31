// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "Info.h"

void
tarch::instrumentation::Log::infoWithScopeName(const std::string_view scopeName, const std::string_view message) {
  const auto context = createContext();
  // Flushes every line, because a redirected output would otherwise show it only when its buffer is full.
  writeMessage(
    "Info",
    context.timeStampInNanoseconds,
    context.rank,
    context.threadId,
    scopeName,
    message,
    ConsoleStream::Cout,
    true
  );
}
