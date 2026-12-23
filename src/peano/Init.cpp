// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#include "Init.h"

#include "peano/Spacetree.h"
#include "peano/communication/CommunicationManager.h"

void
peano::init(
  const tarch::la::Vector<DIMENSIONS, double>& offset,
  const tarch::la::Vector<DIMENSIONS, double>& width,
  const std::bitset<DIMENSIONS>&               periodicBoundaries
) {
  peano::communication::CommunicationManager::getInstance().init();
  peano::Spacetree::getInstance().init(offset, width, periodicBoundaries);
}

void
peano::shutdown() {
  peano::Spacetree::getInstance().shutdown();
  peano::communication::CommunicationManager::getInstance().shutdown();
}
