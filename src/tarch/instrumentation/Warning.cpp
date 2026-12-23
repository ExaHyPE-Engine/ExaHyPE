// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#include "Warning.h"

void
tarch::instrumentation::Log::warningWithScopeName(std::string_view scopeName, std::string_view message) {
  const auto context = createContext();
  writeMessage(
    "Warning",
    context.timestampNanoseconds,
    context.rank,
    context.threadId,
    scopeName,
    message,
    ConsoleStream::Cerr,
    true
  );
}
