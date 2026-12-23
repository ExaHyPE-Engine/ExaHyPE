// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

namespace tarch {
  [[noreturn]] void terminateWithError(
    std::string_view     message,
    int                  errorCode = -1,
    std::source_location location  = std::source_location::current()
  );
} // namespace tarch
