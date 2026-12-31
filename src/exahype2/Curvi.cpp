// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "Curvi.h"

#include "tarch/Assertions.h"
#include "tarch/la/ScalarOperations.h"

void
exahype2::Curvi::reserveAxis(const int normal) {
  ASSERTION(
    normal >= 0 and normal < DIMENSIONS,
    "Expected a curvilinear transformation along an axis of the domain",
    normal,
    DIMENSIONS
  );
  ASSERTION(not _axisIsTransformed[normal], "Expected at most one curvilinear transformation per axis", normal);
  _axisIsTransformed[normal] = true;
}

void
exahype2::Curvi::applyPerturbation(const int faceIndex, const Perturbation perturbation) {
  ASSERTION(
    faceIndex >= 0 and faceIndex < 2 * DIMENSIONS,
    "Expected a perturbation on a face of the domain",
    faceIndex,
    DIMENSIONS
  );

  const int  normal      = faceIndex % DIMENSIONS;
  const bool isUpperFace = faceIndex >= DIMENSIONS;

  reserveAxis(normal);

  // Takes the Cartesian bounds, because this transformation is the only one along its normal.
  const double lowerBound = _domainOffset[normal];
  const double upperBound = _domainOffset[normal] + _domainSize[normal];

  // Evaluates the perturbation on the face, so both maps read the same offset.
  const double measurementPosition = isUpperFace ? upperBound : lowerBound;

  const Mapping oldPositionFunction = _positionFunction;

  _positionFunction =
    [normal, isUpperFace, perturbation, oldPositionFunction, lowerBound, upperBound, measurementPosition](
      const Point& x
    ) {
      Point solution = oldPositionFunction(x);

      Point measurementPoint   = solution;
      measurementPoint[normal] = measurementPosition;
      const double perturb     = perturbation(measurementPoint);

      const double a = isUpperFace ? (upperBound + perturb - lowerBound) / (upperBound - lowerBound)
                                   : (upperBound - lowerBound - perturb) / (upperBound - lowerBound);
      ASSERTION(
        tarch::la::greater(a, 0.0),
        "Expected a perturbation that keeps the domain size positive",
        a,
        perturb,
        normal
      );

      if (isUpperFace) {
        solution[normal] = lowerBound + (solution[normal] - lowerBound) * a;
      } else {
        solution[normal] = lowerBound + perturb + (solution[normal] - lowerBound) * a;
      }

      return solution;
    };

  const Mapping oldInversePositionFunction = _inversePositionFunction;

  _inversePositionFunction =
    [normal, isUpperFace, perturbation, oldInversePositionFunction, lowerBound, upperBound, measurementPosition](
      const Point& x
    ) {
      Point solution = x;

      Point measurementPoint   = solution;
      measurementPoint[normal] = measurementPosition;
      const double perturb     = perturbation(measurementPoint);

      const double a = isUpperFace ? (upperBound + perturb - lowerBound) / (upperBound - lowerBound)
                                   : (upperBound - lowerBound - perturb) / (upperBound - lowerBound);
      ASSERTION(
        tarch::la::greater(a, 0.0),
        "Expected a perturbation that keeps the domain size positive",
        a,
        perturb,
        normal
      );

      if (isUpperFace) {
        solution[normal] = (solution[normal] - lowerBound) / a + lowerBound;
      } else {
        solution[normal] = (solution[normal] - lowerBound - perturb) / a + lowerBound;
      }

      return oldInversePositionFunction(solution);
    };
}

double
exahype2::Curvi::split(const int normal, const int index, const double position, const Perturbation perturbation) {
  reserveAxis(normal);

  // Takes the Cartesian bounds, because this transformation is the only one along its normal.
  const double lowerBound    = _domainOffset[normal];
  const double upperBound    = _domainOffset[normal] + _domainSize[normal];
  const double splitPosition = lowerBound + _cellSize[normal] * index;

  ASSERTION(index >= 1, "Expected an interface strictly inside the domain", index, normal);
  ASSERTION(
    tarch::la::smaller(splitPosition, upperBound),
    "Expected an interface strictly inside the domain",
    splitPosition,
    upperBound,
    normal
  );

  const Mapping oldPositionFunction = _positionFunction;

  _positionFunction =
    [normal, position, splitPosition, lowerBound, upperBound, oldPositionFunction, perturbation](const Point& x) {
      Point solution = oldPositionFunction(x);

      // Evaluates the perturbation on the interface, so both maps read the same offset.
      Point measurementPoint   = solution;
      measurementPoint[normal] = splitPosition;
      const double target      = position + perturbation(measurementPoint);

      if (solution[normal] <= splitPosition) {
        const double a   = (target - lowerBound) / (splitPosition - lowerBound);
        const double b   = lowerBound * (1 - a);
        solution[normal] = a * solution[normal] + b;
      } else {
        const double a   = (upperBound - target) / (upperBound - splitPosition);
        const double b   = target - a * splitPosition;
        solution[normal] = a * solution[normal] + b;
      }

      return solution;
    };

  const Mapping oldInversePositionFunction = _inversePositionFunction;

  _inversePositionFunction =
    [normal, position, splitPosition, lowerBound, upperBound, oldInversePositionFunction, perturbation](
      const Point& x
    ) {
      Point solution = x;

      Point measurementPoint   = solution;
      measurementPoint[normal] = splitPosition;
      const double target      = position + perturbation(measurementPoint);

      if (solution[normal] <= target) {
        const double a   = (target - lowerBound) / (splitPosition - lowerBound);
        const double b   = lowerBound * (1 - a);
        solution[normal] = (solution[normal] - b) / a;
      } else {
        const double a   = (upperBound - target) / (upperBound - splitPosition);
        const double b   = target - a * splitPosition;
        solution[normal] = (solution[normal] - b) / a;
      }

      return oldInversePositionFunction(solution);
    };

  return splitPosition;
}
