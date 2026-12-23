#!/bin/bash
# SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
# SPDX-License-Identifier: BSD-3-Clause

# Installs the build tools, libraries and Python packages of the CI jobs on a macOS runner, because these jobs run outside our images.
# Usage: bash .github/scripts/prepare-macos.sh

set -euo pipefail

Scripts="$(dirname "$0")"
NetCDFVersion=4.10.1

bash "${Scripts}/retry.sh" brew install ccache cmake hdf5-mpi libomp ninja open-mpi python@3.14

Sources="${RUNNER_TEMP}/netcdf-c-${NetCDFVersion}"
bash "${Scripts}/retry.sh" curl --fail --silent --show-error --location --output "${Sources}.tar.gz" \
  "https://github.com/Unidata/netcdf-c/archive/refs/tags/v${NetCDFVersion}.tar.gz"
tar -xzf "${Sources}.tar.gz" -C "${RUNNER_TEMP}"
cmake -S "${Sources}" -B "${Sources}/build" -GNinja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=mpicc \
  -DCMAKE_INSTALL_PREFIX="${RUNNER_TEMP}/netcdf" -DNETCDF_ENABLE_PARALLEL4=ON -DNETCDF_ENABLE_DAP=OFF \
  -DNETCDF_ENABLE_NCZARR=OFF -DNETCDF_ENABLE_PLUGINS=OFF -DNETCDF_ENABLE_TESTS=OFF -DNETCDF_BUILD_UTILITIES=OFF
cmake --build "${Sources}/build"
cmake --install "${Sources}/build"

python3.14 -m venv "${RUNNER_TEMP}/venv"
bash "${Scripts}/retry.sh" "${RUNNER_TEMP}/venv/bin/pip" install --quiet --requirement requirements.txt

{
  echo "NETCDF_DIR=${RUNNER_TEMP}/netcdf"
  echo "OpenMP_ROOT=$(brew --prefix libomp)"
} >>"${GITHUB_ENV}"
echo "${RUNNER_TEMP}/venv/bin" >>"${GITHUB_PATH}"
