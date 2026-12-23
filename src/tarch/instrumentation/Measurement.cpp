// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#include "Measurement.h"

#include "tarch/Assertions.h"

double
tarch::instrumentation::Measurement::getAccumulatedValue() const {
  return _accumulatedValue;
}

/**
 * Returns the sum of the values divided by their count, and 0 before the first setValue() call.
 */
double
tarch::instrumentation::Measurement::getAverageValue() const {
  if (_numberOfMeasurements == 0) {
    ASSERTION((_accumulatedValue) == (0.0), _accumulatedValue, 0.0);
    return 0.0;
  } else {
    return _accumulatedValue / static_cast<double>(_numberOfMeasurements);
  }
}

void
tarch::instrumentation::Measurement::setValue(const double& value) {
  _accumulatedValue += value;
  _numberOfMeasurements += 1;
}

int
tarch::instrumentation::Measurement::getNumberOfMeasurements() const {
  return _numberOfMeasurements;
}
