// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/instrumentation/Log.h"

#if EXAHYPE_DEBUG
#define LOG_DEBUG(logMacroMessageStream) \
  do { \
    tarch::instrumentation::Log::debugIfEnabled( \
      TARCH_LOGGING_FUNCTION_SIGNATURE, \
      TARCH_LOGGING_FUNCTION_NAME, \
      __FILE__, \
      [&]() -> std::string { \
        std::ostringstream conv; \
        conv << logMacroMessageStream; \
        return conv.str(); \
      } \
    ); \
  } while (false)
#else
#define LOG_DEBUG(logMacroMessageStream) \
  do { \
  } while (false)
#endif
