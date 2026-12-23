// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

namespace tarch {
  struct StackSizeLimit {
    bool               detected  = false;
    bool               unlimited = false;
    unsigned long long bytes     = 0;

    static StackSizeLimit detect();
  };

  std::string detectStackSizeLimit();
} // namespace tarch
