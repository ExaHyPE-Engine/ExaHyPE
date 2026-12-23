// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#include "MemoryLocation.h"

std::string
tarch::toString(tarch::MemoryLocation value) {
  switch (value) {
  case tarch::MemoryLocation::Heap:
    return "Heap";
  case tarch::MemoryLocation::Device:
    return "Device";
  case tarch::MemoryLocation::Pinned:
    return "Pinned";
  }
  return "<undef>";
}
