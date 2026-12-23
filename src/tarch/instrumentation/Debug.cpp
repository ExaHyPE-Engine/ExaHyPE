// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#include "Debug.h"

void
tarch::instrumentation::Log::debugWithScopeName(
  [[maybe_unused]] std::string_view scopeName,
  [[maybe_unused]] std::string_view message
) {
#if EXAHYPE_DEBUG
  const auto context = createContext();
  writeMessage(
    "Debug",
    context.timestampNanoseconds,
    context.rank,
    context.threadId,
    scopeName,
    message,
    ConsoleStream::Cout,
    false
  );
#endif
}
