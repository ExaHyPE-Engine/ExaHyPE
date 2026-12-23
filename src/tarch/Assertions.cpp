// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#include "Assertions.h"

#if EXAHYPE_ASSERTIONS
#include "tarch/Termination.h"

void
tarch::triggerAssertion(const std::string& assertionMessage) {
  tarch::terminateWithError(assertionMessage);
}
#endif
