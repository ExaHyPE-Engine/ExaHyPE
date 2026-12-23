// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/instrumentation/Log.h"

#define LOG_INFO(logMacroMessageStream) \
  do { \
    if (tarch::instrumentation::Log::isInfoOutputEnabled()) { \
      std::ostringstream conv; \
      conv << logMacroMessageStream; \
      tarch::instrumentation::Log::infoWithScopeName(TARCH_INSTRUMENTATION_SCOPE_NAME, conv.str()); \
    } \
  } while (false)
