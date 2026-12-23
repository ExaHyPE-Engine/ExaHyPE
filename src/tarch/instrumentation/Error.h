// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/instrumentation/Log.h"

#define LOG_ERROR(logMacroMessageStream) \
  do { \
    std::ostringstream conv; \
    conv << logMacroMessageStream; \
    tarch::instrumentation::Log::errorWithScopeName(TARCH_INSTRUMENTATION_SCOPE_NAME, conv.str()); \
  } while (false)
