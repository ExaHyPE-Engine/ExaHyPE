// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

namespace tarch::instrumentation {
  class Measurement;
} // namespace tarch::instrumentation

class tarch::instrumentation::Measurement final {
public:
  double getAverageValue() const;
  double getAccumulatedValue() const;
  void addValue(double value);
  int getNumberOfMeasurements() const;

private:
  double _accumulatedValue{0.0};
  int    _numberOfMeasurements{0};
};
