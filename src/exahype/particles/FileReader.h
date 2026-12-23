// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "tarch/la/Vector.h"

namespace exahype::particles {
  class FileReader;
} // namespace exahype::particles

/**
 * Stores particle coordinates read from a whitespace-separated text file.
 */
class exahype::particles::FileReader final {
public:
  void readDatFile(const std::string& filename, double scale);

  std::list<tarch::la::Vector<DIMENSIONS, double>> getParticlesWithinVoxel(
    const tarch::la::Vector<DIMENSIONS, double>& x,
    const tarch::la::Vector<DIMENSIONS, double>& h,
    bool                                         remove
  );

  bool empty() const;

private:
  std::list<tarch::la::Vector<DIMENSIONS, double>> _data{};
};
