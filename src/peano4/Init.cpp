// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "Init.h"

#include "peano4/Spacetree.h"
#include "peano4/communication/CommunicationManager.h"

void
peano4::init(
  const tarch::la::Vector<DIMENSIONS, double>& domainOffset,
  const tarch::la::Vector<DIMENSIONS, double>& domainSize,
  const std::bitset<DIMENSIONS>&               periodicBoundaries
) {
  peano4::communication::CommunicationManager::getInstance().init();
  peano4::Spacetree::getInstance().init(domainOffset, domainSize, periodicBoundaries);
}

void
peano4::shutdown() {
  peano4::Spacetree::getInstance().shutdown();
  peano4::communication::CommunicationManager::getInstance().shutdown();
}
