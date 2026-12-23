// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#ifdef EXAHYPE_WITH_NETCDF

namespace tarch::reader {
  class NetCDFFileReader;
} // namespace tarch::reader

class tarch::reader::NetCDFFileReader final {
public:
  int open(const std::string& filename);
  int close(int ncid);
  std::size_t getDimension(int ncid, const char* key);
  int readVariable(int ncid, const char* key, double* values);
};

#endif
