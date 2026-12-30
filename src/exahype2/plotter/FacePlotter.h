// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "exahype2/plotter/VolumePlotter.h"
#include "tarch/CompilerSpecificSettings.h"
#include "tarch/plotter/FileWriter.h"
#include "tarch/plotter/Format.h"

namespace peano4 {
  class CellConnectivity;
} // namespace peano4

namespace tarch::accelerator {
  template <typename T>
  class ChunkedMemoryPool;
} // namespace tarch::accelerator

namespace exahype2::plotter {
  class FacePlotter;
} // namespace exahype2::plotter

/**
 * Writes every field twice per selected face, with the suffix L for the lower and R for the upper cell.
 */
class exahype2::plotter::FacePlotter final {
public:
  FacePlotter(std::string fileName, std::vector<exahype2::plotter::DataField> fields);
  FacePlotter(const FacePlotter& other)            = delete;
  FacePlotter(FacePlotter&& other)                 = delete;
  FacePlotter& operator=(const FacePlotter& other) = delete;
  FacePlotter& operator=(FacePlotter&& other)      = delete;
  ~FacePlotter()                                   = default;

  template <int VolumesPerAxis, int HaloSize, int ValuesPerVolume, typename Precision, typename Predicate>
  INLINE_METHOD void plotFaces(
    const peano4::CellConnectivity&                         cellConnectivity,
    const tarch::accelerator::ChunkedMemoryPool<Precision>& values,
    double                                                  timeStamp,
    tarch::plotter::Format                                  format,
    const std::string&                                      outputDirectory,
    const Predicate&                                        plotsFace
  );

  template <int NodesPerAxis, int ValuesPerNode, typename Precision, typename Predicate>
  INLINE_METHOD void plotNodes(
    const peano4::CellConnectivity&                         cellConnectivity,
    const tarch::accelerator::ChunkedMemoryPool<Precision>& values,
    const double*                                           quadraturePoints,
    double                                                  timeStamp,
    tarch::plotter::Format                                  format,
    const std::string&                                      outputDirectory,
    const Predicate&                                        plotsFace
  );

private:
  static constexpr const char* OutputSubdirectory = "face/";

  template <
    bool        WritesPointData,
    int         EntriesPerFace,
    int         ValuesPerEntry,
    std::size_t PointsPerAxis,
    typename Precision,
    typename Predicate
  >
  INLINE_METHOD void plot(
    const peano4::CellConnectivity&                         cellConnectivity,
    const tarch::accelerator::ChunkedMemoryPool<Precision>& values,
    int                                                     firstValue,
    const std::array<double, PointsPerAxis>&                pointPositions,
    double                                                  timeStamp,
    tarch::plotter::Format                                  format,
    const std::string&                                      outputDirectory,
    const Predicate&                                        plotsFace
  );

  [[nodiscard]] static std::vector<int> getPlottedFaces(const peano4::CellConnectivity& cellConnectivity);

  std::string                                 _fileName;
  std::vector<exahype2::plotter::DataField>   _fields;
  std::unique_ptr<tarch::plotter::FileWriter> _fileWriter{};
};

#include "exahype2/plotter/FacePlotter.cpph"
