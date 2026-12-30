// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "LimiterTestData.h"

#include "tarch/Assertions.h"

namespace {
  const double QuadraturePoints[exahype2::dg::limiting::unittests::StubLayout::NodesPerAxis] = {
    0.5 - 0.5 / std::sqrt(3.0),
    0.5 + 0.5 / std::sqrt(3.0)
  };

  double getBasisValue(const double x, const int node) {
    const int other = 1 - node;
    return (x - QuadraturePoints[other]) / (QuadraturePoints[node] - QuadraturePoints[other]);
  }

  /**
   * Makes the tables symmetric to the last bit, because the limiter reads only half of their entries.
   */
  void averageMirrorPairs(std::vector<double>& table, const int numberOfRows, const int numberOfColumns) {
    ASSERTION(
      table.size() == static_cast<std::size_t>(numberOfRows) * numberOfColumns,
      table.size(),
      numberOfRows,
      numberOfColumns
    );
    for (int row = 0; row < numberOfRows; row++) {
      for (int column = 0; column < numberOfColumns; column++) {
        const std::size_t entry = static_cast<std::size_t>(row) * numberOfColumns + column;
        const std::size_t mirror =
          static_cast<std::size_t>(numberOfRows - 1 - row) * numberOfColumns + (numberOfColumns - 1 - column);
        const double mean = 0.5 * (table[entry] + table[mirror]);
        table[entry]      = mean;
        table[mirror]     = mean;
      }
    }
  }
} // namespace

exahype2::dg::limiting::unittests::SubcellProjections::SubcellProjections() {
  constexpr int NodesPerAxis    = StubLayout::NodesPerAxis;
  constexpr int SubcellsPerAxis = StubLayout::SubcellsPerAxis;
  for (int node = 0; node < NodesPerAxis; node++) {
    quadraturePoints[static_cast<std::size_t>(node)] = QuadraturePoints[node];

    const int subcellOfNode = static_cast<int>(QuadraturePoints[node] * SubcellsPerAxis);
    for (int subcell = 0; subcell < SubcellsPerAxis; subcell++) {
      nodesToSubcells[static_cast<std::size_t>(node) * SubcellsPerAxis + subcell] =
        getBasisValue((subcell + 0.5) / SubcellsPerAxis, node);
      subcellsToNodes[static_cast<std::size_t>(subcell) * NodesPerAxis + node] = subcell == subcellOfNode ? 1.0 : 0.0;
    }
    nodesToLobatto[static_cast<std::size_t>(node) * NodesPerAxis]     = getBasisValue(0.0, node);
    nodesToLobatto[static_cast<std::size_t>(node) * NodesPerAxis + 1] = getBasisValue(1.0, node);
  }
  averageMirrorPairs(nodesToSubcells, NodesPerAxis, SubcellsPerAxis);
  averageMirrorPairs(subcellsToNodes, SubcellsPerAxis, NodesPerAxis);
  averageMirrorPairs(nodesToLobatto, NodesPerAxis, NodesPerAxis);
}
