// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/CompilerSpecificSettings.h"
#include "tarch/plotter/FileWriter.h"
#include "tarch/plotter/Format.h"

namespace exahype::plotter {
  class ParticlePlotter;
} // namespace exahype::plotter

/**
 * Writes the particles of a rank into the snapshots of a plot series, one plot point per particle.
 */
class exahype::plotter::ParticlePlotter final {
public:
  INLINE_METHOD explicit ParticlePlotter(std::string filename);
  ParticlePlotter(const ParticlePlotter& other)            = delete;
  ParticlePlotter(ParticlePlotter&& other)                 = delete;
  ParticlePlotter& operator=(const ParticlePlotter& other) = delete;
  ParticlePlotter& operator=(ParticlePlotter&& other)      = delete;
  ~ParticlePlotter()                                       = default;

  template <typename Particles>
  INLINE_METHOD void plot(
    Particles&             particles,
    double                 timeStamp,
    tarch::plotter::Format format,
    const std::string&     outputDirectory
  );

private:
  static constexpr const char* OutputSubdirectory = "particle/";

  std::string                                 _filename;
  std::unique_ptr<tarch::plotter::FileWriter> _fileWriter{};
};

#include "exahype/plotter/ParticlePlotter.cpph"
