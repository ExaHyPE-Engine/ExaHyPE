// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#include "Error.h"

void
tarch::instrumentation::Log::errorWithScopeName(std::string_view scopeName, std::string_view message) {
  const auto context = createContext();
  writeMessage(
    "Error",
    context.timestampNanoseconds,
    context.rank,
    context.threadId,
    scopeName,
    message,
    ConsoleStream::Cerr,
    true
  );
}
