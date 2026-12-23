// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/instrumentation/Log.h"

#define LOG_WARNING(logMacroMessageStream) \
  do { \
    if (tarch::instrumentation::Log::isWarningOutputEnabled()) { \
      std::ostringstream conv; \
      conv << logMacroMessageStream; \
      tarch::instrumentation::Log::warningWithScopeName(TARCH_INSTRUMENTATION_SCOPE_NAME, conv.str()); \
    } \
  } while (false)
