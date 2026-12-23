// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "exahype/plotter/PatchPlotter.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/plotter/FileWriter.h"
#include "tarch/plotter/Format.h"

namespace peano {
  class CellConnectivity;
} // namespace peano

namespace tarch::accelerator {
  template <typename T>
  class ChunkedMemoryPool;
} // namespace tarch::accelerator

namespace exahype::plotter {
  class FacePlotter;
} // namespace exahype::plotter

/**
 * Writes the two halves of every selected face of a rank into the snapshots of a plot series.
 * Every field becomes one point field of the lower and one of the upper cell.
 */
class exahype::plotter::FacePlotter final {
public:
  FacePlotter(std::string filename, std::vector<exahype::plotter::DataField> fields);
  FacePlotter(const FacePlotter& other)            = delete;
  FacePlotter(FacePlotter&& other)                 = delete;
  FacePlotter& operator=(const FacePlotter& other) = delete;
  FacePlotter& operator=(FacePlotter&& other)      = delete;
  ~FacePlotter()                                   = default;

  template <int NodesPerAxis, int ValuesPerNode, typename Precision, typename Predicate>
  INLINE_METHOD void plot(
    const peano::CellConnectivity&                          cellConnectivity,
    const tarch::accelerator::ChunkedMemoryPool<Precision>& values,
    const double*                                           quadratureNodes,
    double                                                  timeStamp,
    tarch::plotter::Format                                  format,
    const std::string&                                      outputDirectory,
    const Predicate&                                        plotsFace
  );

private:
  static constexpr const char* OutputSubdirectory = "face/";

  [[nodiscard]] static std::vector<int> getPlottedFaces(const peano::CellConnectivity& cellConnectivity);

  std::string                                 _filename;
  std::vector<exahype::plotter::DataField>   _fields;
  std::unique_ptr<tarch::plotter::FileWriter> _fileWriter{};
};

#include "exahype/plotter/FacePlotter.cpph"
