// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "exahype2/Curvi.h"

#include "peano4/Loop.h"
#include "tarch/Assertions.h"
#include "tarch/la/Vector.h"
#include "tarch/la/VectorVectorOperations.h"
#include "tarch/testing/UnitTest.h"

namespace {
  struct ProjectedPoint final {
    tarch::la::Vector<DIMENSIONS, int>    lattice{};
    tarch::la::Vector<DIMENSIONS, double> cartesianPoint{};
    tarch::la::Vector<DIMENSIONS, double> curvilinearPoint{};
    tarch::la::Vector<DIMENSIONS, double> invertedPoint{};
  };

  std::vector<ProjectedPoint> getProjectedLatticePoints(
    const exahype2::Curvi&                       curvi,
    const tarch::la::Vector<DIMENSIONS, double>& domainOffset,
    const tarch::la::Vector<DIMENSIONS, double>& cellSize,
    const tarch::la::Vector<DIMENSIONS, int>&    cellsPerAxis
  ) {
    for (int axis = 0; axis < DIMENSIONS; axis++) {
      ASSERTION(cellsPerAxis(axis) > 0, cellsPerAxis);
    }
    const auto latticePointsPerAxis = cellsPerAxis + tarch::la::Vector<DIMENSIONS, int>(1);

    std::vector<ProjectedPoint> projectedPoints;
    peano4::dForEach(latticePointsPerAxis, [&](const tarch::la::Vector<DIMENSIONS, int>& lattice) {
      ProjectedPoint& point = projectedPoints.emplace_back();
      point.lattice         = lattice;
      for (int axis = 0; axis < DIMENSIONS; axis++) {
        point.cartesianPoint(axis) = domainOffset(axis) + cellSize(axis) * lattice(axis);
      }
      point.curvilinearPoint = curvi(point.cartesianPoint);
      point.invertedPoint    = curvi.invertProjection(point.curvilinearPoint);
    });
    return projectedPoints;
  }
} // namespace

UNIT_TEST("Splits and a face perturbation move the lattice points linearly and the inverse projection returns them") {
  GIVEN("A block of 5, 7 and 9 cells along the axes at the offset (-1, 0, 1) with the size (1, 10, 100)") {
    static constexpr tarch::la::Vector<DIMENSIONS, double> DomainOffset = {-1., 0., 1.};
    static constexpr tarch::la::Vector<DIMENSIONS, double> DomainSize   = {1., 10., 100.};
    static constexpr tarch::la::Vector<DIMENSIONS, int>    CellsPerAxis = {5, 7, 9};
    static constexpr tarch::la::Vector<DIMENSIONS, double> CellSize     = {
      DomainSize[0] / CellsPerAxis[0],
      DomainSize[1] / CellsPerAxis[1]
#if DIMENSIONS == 3
      ,
      DomainSize[2] / CellsPerAxis[2]
#endif
    };
    exahype2::Curvi curvi(DomainOffset, DomainSize, CellSize);

    WHEN(
      "The curvilinear projection splits the first and in 3D the third axis in the middle and lifts the upper face of "
      "the second axis"
    ) {
      const exahype2::Curvi::Perturbation perturbationX =
        []([[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double> x) { return DomainSize[0] / 20; };
      const double splitPositionX = curvi.split(0, DomainOffset[0] + 0.5 * DomainSize[0], perturbationX);

      const exahype2::Curvi::Perturbation perturbationY =
        []([[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double> x) { return DomainSize[1] / 10; };
      curvi.applyPerturbation(1 + DIMENSIONS, perturbationY);

#if DIMENSIONS == 3
      const exahype2::Curvi::Perturbation perturbationZ = [](const tarch::la::Vector<DIMENSIONS, double> x) {
        return 0.1 * (x[0] + x[1]);
      };
      const double splitPositionZ = curvi.split(2, DomainOffset[2] + 0.5 * DomainSize[2], perturbationZ);
#endif

      AND_WHEN("Every lattice point goes through the projection and its inverse") {
        const std::vector<ProjectedPoint> projectedPoints =
          getProjectedLatticePoints(curvi, DomainOffset, CellSize, CellsPerAxis);

        THEN("Every split lands on a cell boundary and every lattice point moves linearly and maps back") {
          const int numberOfLeftCells = static_cast<int>(std::round(static_cast<double>(CellsPerAxis[0]) * 0.5));
          VALIDATE_NUMERICAL_EQUALS(splitPositionX, (DomainOffset[0] + CellSize[0] * numberOfLeftCells));

#if DIMENSIONS == 3
          const int numberOfBackCells = static_cast<int>(std::round(static_cast<double>(CellsPerAxis[2]) * 0.5));
          VALIDATE_NUMERICAL_EQUALS(splitPositionZ, (DomainOffset[2] + CellSize[2] * numberOfBackCells));
#endif

          const double leftCellSize  = (1.1 * DomainSize[0] / 2) / numberOfLeftCells;
          const double rightCellSize = (0.9 * DomainSize[0] / 2) / (CellsPerAxis[0] - numberOfLeftCells);
          for (const ProjectedPoint& point : projectedPoints) {
            const tarch::la::Vector<DIMENSIONS, int>&    lattice          = point.lattice;
            const tarch::la::Vector<DIMENSIONS, double>& curvilinearPoint = point.curvilinearPoint;
            if (lattice(0) <= numberOfLeftCells) {
              VALIDATE_NUMERICAL_EQUALS(curvilinearPoint[0], (DomainOffset[0] + lattice(0) * leftCellSize), lattice);
            } else {
              VALIDATE_NUMERICAL_EQUALS(
                curvilinearPoint[0],
                (DomainOffset[0] + 1.1 * 0.5 * DomainSize[0] + (lattice(0) - numberOfLeftCells) * rightCellSize),
                lattice
              );
            }

            // Expects the second axis stretched by a tenth, because of the perturbation of the upper face.
            VALIDATE_NUMERICAL_EQUALS(curvilinearPoint[1], (DomainOffset[1] + 1.1 * lattice(1) * CellSize[1]), lattice);

#if DIMENSIONS == 3
            const double perturbation = 0.1 * (curvilinearPoint[0] + curvilinearPoint[1]);
            if (lattice(2) <= numberOfBackCells) {
              const double backCellSize = (0.5 * DomainSize[2] + perturbation) / numberOfBackCells;
              VALIDATE_NUMERICAL_EQUALS(curvilinearPoint[2], (DomainOffset[2] + lattice(2) * backCellSize), lattice);
            } else {
              const double backCellSize = (0.5 * DomainSize[2] - perturbation) / (CellsPerAxis[2] - numberOfBackCells);
              VALIDATE_NUMERICAL_EQUALS(
                curvilinearPoint[2],
                (DomainOffset[2] + 0.5 * DomainSize[2] + perturbation
                 + (lattice(2) - numberOfBackCells) * backCellSize),
                lattice
              );
            }
#endif

            VALIDATE(
              tarch::la::equals(point.invertedPoint, point.cartesianPoint),
              point.invertedPoint,
              point.cartesianPoint
            );
          }
        }
      }
    }
  }
}

UNIT_TEST("The round trip returns every point for a face perturbation that varies along a split axis") {
  GIVEN("A block of five cells per axis at the origin with the size ten") {
    constexpr int                                          CellsPerAxis = 5;
    static constexpr tarch::la::Vector<DIMENSIONS, double> DomainOffset(0.0);
    static constexpr tarch::la::Vector<DIMENSIONS, double> DomainSize(10.0);
    static constexpr tarch::la::Vector<DIMENSIONS, double> CellSize(10.0 / CellsPerAxis);
    exahype2::Curvi                                        curvi(DomainOffset, DomainSize, CellSize);

    WHEN(
      "The curvilinear projection splits the first axis and lifts the upper face of the second axis in proportion to "
      "the first coordinate"
    ) {
      curvi.split(0, 4.0, []([[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double> x) { return 1.0; });

      // Passes this face number, because it selects the upper face along the second axis.
      curvi.applyPerturbation(1 + DIMENSIONS, [](const tarch::la::Vector<DIMENSIONS, double> x) {
        return 0.05 * x[0];
      });

      AND_WHEN("Every lattice point goes through the projection and its inverse") {
        const std::vector<ProjectedPoint> projectedPoints =
          getProjectedLatticePoints(curvi, DomainOffset, CellSize, tarch::la::Vector<DIMENSIONS, int>(CellsPerAxis));

        THEN("The inverse projection returns every lattice point") {
          for (const ProjectedPoint& point : projectedPoints) {
            VALIDATE(
              tarch::la::equals(point.invertedPoint, point.cartesianPoint),
              point.invertedPoint,
              point.cartesianPoint
            );
          }
        }
      }
    }
  }
}

UNIT_TEST("A lower face moves where its perturbation puts it and the round trip returns every point") {
  GIVEN("A block of five cells per axis at the origin with the size ten and the lift two") {
    constexpr int                                          CellsPerAxis = 5;
    constexpr double                                       Lift         = 2.0;
    static constexpr tarch::la::Vector<DIMENSIONS, double> DomainOffset(0.0);
    static constexpr tarch::la::Vector<DIMENSIONS, double> DomainSize(10.0);
    static constexpr tarch::la::Vector<DIMENSIONS, double> CellSize(10.0 / CellsPerAxis);
    exahype2::Curvi                                        curvi(DomainOffset, DomainSize, CellSize);

    WHEN("The lower face of the first axis rises by the lift") {
      // Passes face number 0, because it selects the lower face along the first axis.
      curvi.applyPerturbation(0, []([[maybe_unused]] const tarch::la::Vector<DIMENSIONS, double> x) { return Lift; });

      AND_WHEN("Every lattice point goes through the projection and its inverse") {
        const std::vector<ProjectedPoint> projectedPoints =
          getProjectedLatticePoints(curvi, DomainOffset, CellSize, tarch::la::Vector<DIMENSIONS, int>(CellsPerAxis));

        THEN(
          "The projection spaces the first axis evenly from the lift and keeps the second, and its inverse returns "
          "every point"
        ) {
          // Expects equal cells above the lift, because the lower face sits at the lift.
          const double stretchedCellSize = (DomainSize[0] - Lift) / CellsPerAxis;
          for (const ProjectedPoint& point : projectedPoints) {
            VALIDATE_NUMERICAL_EQUALS(
              point.curvilinearPoint[0],
              (DomainOffset[0] + Lift + point.lattice(0) * stretchedCellSize),
              point.lattice
            );
            VALIDATE_NUMERICAL_EQUALS(point.curvilinearPoint[1], point.cartesianPoint[1], point.lattice);
            VALIDATE(
              tarch::la::equals(point.invertedPoint, point.cartesianPoint),
              point.invertedPoint,
              point.cartesianPoint
            );
          }
        }
      }
    }
  }
}
