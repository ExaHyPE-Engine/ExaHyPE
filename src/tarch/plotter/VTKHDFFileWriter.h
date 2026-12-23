// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/plotter/FileWriter.h"

namespace tarch::plotter {
  class VTKHDFFileWriter;
} // namespace tarch::plotter

/**
 * Appends one step to a file of the VTKHDF format
 * (https://docs.vtk.org/en/latest/vtk_file_formats/vtkhdf_file_format) per call of write(). The
 * meshes of all ranks form one part of the step.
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
    const std::string&          filename,
    double                      time
  ) override;

  [[nodiscard]] tarch::plotter::Format getFormat() const override;

private:
  std::set<std::string> _createdFiles{};
};
