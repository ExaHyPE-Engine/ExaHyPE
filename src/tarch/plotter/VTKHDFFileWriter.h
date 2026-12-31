// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/plotter/FileWriter.h"

#ifdef PEANO_WITH_HDF5

namespace tarch::plotter {
  class VTKHDFFileWriter;
} // namespace tarch::plotter

/**
 * Writes all snapshots of a series into a single VTKHDF file.
 */
class tarch::plotter::VTKHDFFileWriter final : public tarch::plotter::FileWriter {
public:
  VTKHDFFileWriter()                                         = default;
  VTKHDFFileWriter(const VTKHDFFileWriter& other)            = delete;
  VTKHDFFileWriter(VTKHDFFileWriter&& other)                 = delete;
  VTKHDFFileWriter& operator=(const VTKHDFFileWriter& other) = delete;
  VTKHDFFileWriter& operator=(VTKHDFFileWriter&& other)      = delete;
  ~VTKHDFFileWriter() override                               = default;

  void write(
    const tarch::plotter::Mesh& mesh,
    const std::string&          outputDirectory,
    const std::string&          fileName,
    double                      timeStamp
  ) override;

  [[nodiscard]] tarch::plotter::Format getFormat() const override;

private:
  std::set<std::string> _createdFiles{};
};

#endif
