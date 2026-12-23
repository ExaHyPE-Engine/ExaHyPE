// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#include "Info.h"

void
tarch::instrumentation::Log::infoWithScopeName(std::string_view scopeName, std::string_view message) {
  const auto context = createContext();
  // A redirected stdout buffers fully. The last argument flushes every info line.
  writeMessage(
    "Info",
    context.timestampNanoseconds,
    context.rank,
    context.threadId,
    scopeName,
    message,
    ConsoleStream::Cout,
    true
  );
}
