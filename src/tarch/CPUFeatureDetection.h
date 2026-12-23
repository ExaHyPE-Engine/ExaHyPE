// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

namespace tarch {
  struct CPUFeatures;

  [[nodiscard]] std::string detectCPUFeatures();
} // namespace tarch

struct tarch::CPUFeatures final {
  bool sse2{false};
  bool avx{false};
  bool avx2{false};
  bool avx512{false};
  bool neon{false};
  bool sve{false};

  [[nodiscard]] static CPUFeatures detect();
};
