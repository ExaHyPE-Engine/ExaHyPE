// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "Measurement.h"

double
tarch::instrumentation::Measurement::getAccumulatedValue() const {
  return _accumulatedValue;
}

double
tarch::instrumentation::Measurement::getAverageValue() const {
  return _numberOfMeasurements == 0 ? 0.0 : _accumulatedValue / static_cast<double>(_numberOfMeasurements);
}

void
tarch::instrumentation::Measurement::addValue(const double value) {
  _accumulatedValue += value;
  _numberOfMeasurements++;
}

int
tarch::instrumentation::Measurement::getNumberOfMeasurements() const {
  return _numberOfMeasurements;
}
