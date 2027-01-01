// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "MemoryLocation.h"

std::string
tarch::toString(const tarch::MemoryLocation value) {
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
