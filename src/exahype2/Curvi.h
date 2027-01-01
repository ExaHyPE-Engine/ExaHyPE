// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/CompilerSpecificSettings.h"
#include "tarch/la/Vector.h"

namespace exahype2 {
  class Curvi;
} // namespace exahype2

/**
 * Maps the Cartesian domain onto a curvilinear one, so the cells follow surfaces such as a topography.
 */
class exahype2::Curvi final {
public:
  using Point        = tarch::la::Vector<DIMENSIONS, double>;
  using Mapping      = std::function<Point(Point)>;
  using Perturbation = std::function<double(Point)>;

  INLINE_METHOD Curvi(const Point& domainOffset, const Point& domainSize, const Point& cellSize);

  Curvi(const Curvi& other)            = delete;
  Curvi(Curvi&& other)                 = delete;
  Curvi& operator=(const Curvi& other) = delete;
  Curvi& operator=(Curvi&& other)      = delete;

  ~Curvi() = default;

  void applyPerturbation(int faceIndex, Perturbation perturbation);
  double split(int normal, int index, double position, Perturbation perturbation);
  INLINE_METHOD double split(int normal, double position, Perturbation perturbation);

  INLINE_METHOD Point operator()(const Point& x) const;
  INLINE_METHOD Point invertProjection(const Point& x) const;

private:
  Mapping _positionFunction{[](Point x) { return x; }};
  Mapping _inversePositionFunction{[](Point x) { return x; }};

  const Point _domainOffset;
  const Point _domainSize;
  const Point _cellSize;

  bool _axisIsTransformed[DIMENSIONS]{};

  void reserveAxis(int normal);
};

#include "exahype2/Curvi.cpph"
