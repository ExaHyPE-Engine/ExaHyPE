// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

namespace tarch::plotter {
  class FileWriter;

  /**
   * Lists the file formats of the plots.
   */
  enum class Format { VTU, HDF5, NetCDF, VTKHDF };

  [[nodiscard]] tarch::plotter::Format parseFormat(const std::string& name);
  [[nodiscard]] std::string toString(tarch::plotter::Format format);
  [[nodiscard]] bool isAvailable(tarch::plotter::Format format);
  [[nodiscard]] tarch::plotter::Format getDefaultFormat();
  [[nodiscard]] std::unique_ptr<tarch::plotter::FileWriter> createFileWriter(tarch::plotter::Format format);
} // namespace tarch::plotter
