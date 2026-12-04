#!/bin/bash
# Installs the build tools, Intel MPI, libraries and Python packages of the CI jobs on a GitHub-hosted Windows runner.
# The later steps of the job inherit the environment of the Visual Studio developer prompt and of Intel MPI, with the
# clang-cl of Visual Studio first in the path.
# Usage: .github/scripts/prepare-windows.sh

set -euo pipefail

CcacheVersion=4.14.4
HDF5Version=1.14.6
IntelMPIInstaller=https://registrationcenter-download.intel.com/akdlm/IRC_NAS/8fd05348-8fd1-40e4-ba04-35bdb2ae9252/intel-mpi-2021.18.0.742_offline.exe
NetCDFVersion=4.9.3
PythonVersion=3.14
ZlibVersion=1.3.1

temporary=$(cygpath --unix "${RUNNER_TEMP}")
sources="${temporary}/sources"
prefix="${temporary}/dependencies"
mkdir -p "${sources}"

# Sets a variable in this script and in the later steps of the job.
exportVariable() {
  export "$1=$2"
  echo "$1=$2" >>"${GITHUB_ENV}"
}

# Puts a folder first in the path of this script and of the later steps of the job.
prependPath() {
  PATH="$(cygpath --unix "$1"):${PATH}"
  cygpath --windows "$1" >>"${GITHUB_PATH}"
}

# Downloads a file into the source folder and unpacks it there if it is an archive.
fetch() {
  local file="${sources}/${1##*/}"
  curl --fail --silent --show-error --location --retry 5 --output "${file}" "$1"
  case "${file}" in
    *.zip) 7z x -y -o"$(cygpath --windows "${sources}")" "$(cygpath --windows "${file}")" >/dev/null ;;
    *.tar.gz) tar -xzf "${file}" -C "${sources}" ;;
  esac
}

# Configures, builds and installs a CMake project with cl into the dependency prefix.
buildDependency() {
  local source
  source=$(cygpath --mixed "$1")
  shift
  cmake -S "${source}" -B "${source}/build" -GNinja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=cl \
    -DCMAKE_CXX_COMPILER=cl -DCMAKE_INSTALL_PREFIX="$(cygpath --mixed "${prefix}")" \
    -DCMAKE_PREFIX_PATH="$(cygpath --mixed "${prefix}")" "$@"
  cmake --build "${source}/build"
  cmake --install "${source}/build"
}

fetch "${IntelMPIInstaller}"
"${sources}/${IntelMPIInstaller##*/}" -s -x -f "$(cygpath --windows "${sources}/intel-mpi")"
"${sources}/intel-mpi/bootstrapper.exe" -s --action install --eula=accept --log-dir="$(cygpath --windows "${sources}")"

visualStudio=$("/c/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' \
  -requires Microsoft.VisualStudio.Component.VC.Llvm.Clang -property installationPath | tr -d '\r')
mpiVariables=$(printf '%s\n' "/c/Program Files (x86)/Intel/oneAPI/mpi/"2*/env/vars.bat | sort --version-sort | tail -1)
printf '@call "%s\\VC\\Auxiliary\\Build\\vcvars64.bat" >nul\r\n@call "%s" >nul\r\n@set\r\n' "${visualStudio}" \
  "$(cygpath --windows "${mpiVariables}")" >"${sources}/environment.bat"
cmd //c set | tr -d '\r' | LC_ALL=C sort >"${sources}/environment-before.txt"
cmd //c "$(cygpath --windows "${sources}/environment.bat")" | tr -d '\r' | LC_ALL=C sort \
  >"${sources}/environment-after.txt"

# Windows compares variable names and folders without regard to case.
pathEntries() {
  grep --ignore-case --max-count=1 '^path=' "$1" | cut -d= -f2- | tr ';' '\n' | sed '/^$/d'
}
declare -A knownEntries=()
while IFS= read -r entry; do
  knownEntries["${entry,,}"]=1
done < <(pathEntries "${sources}/environment-before.txt")
addedEntries=()
while IFS= read -r entry; do
  if [ -z "${knownEntries["${entry,,}"]:-}" ]; then
    knownEntries["${entry,,}"]=1
    addedEntries+=("${entry}")
  fi
done < <(pathEntries "${sources}/environment-after.txt")
for ((index = ${#addedEntries[@]} - 1; index >= 0; index--)); do
  prependPath "${addedEntries[index]}"
done
while IFS= read -r line; do
  name="${line%%=*}"
  if [[ "${name}" =~ ^[A-Za-z_][A-Za-z0-9_]*$ ]] && [ "${name^^}" != PATH ]; then
    exportVariable "${name}" "${line#*=}"
  fi
done < <(LC_ALL=C comm -13 "${sources}/environment-before.txt" "${sources}/environment-after.txt")
if [ -z "${VCINSTALLDIR:-}" ] || [ -z "${I_MPI_ROOT:-}" ]; then
  echo "The developer prompt of Visual Studio or the environment of Intel MPI failed." >&2
  exit 1
fi
prependPath "${VCINSTALLDIR}Tools\\Llvm\\x64\\bin"

fetch "https://github.com/ccache/ccache/releases/download/v${CcacheVersion}/ccache-${CcacheVersion}-windows-x86_64.zip"
prependPath "${sources}/ccache-${CcacheVersion}-windows-x86_64"

# The dependencies stay out of the compiler cache of the job.
unset CMAKE_C_COMPILER_LAUNCHER CMAKE_CXX_COMPILER_LAUNCHER
fetch "https://github.com/madler/zlib/releases/download/v${ZlibVersion}/zlib-${ZlibVersion}.tar.gz"
buildDependency "${sources}/zlib-${ZlibVersion}" -DZLIB_BUILD_EXAMPLES=OFF
fetch "https://github.com/HDFGroup/hdf5/releases/download/hdf5_${HDF5Version}/hdf5-${HDF5Version}.tar.gz"
buildDependency "${sources}/hdf5-${HDF5Version}" -DBUILD_SHARED_LIBS=ON -DBUILD_STATIC_LIBS=OFF -DBUILD_TESTING=OFF \
  -DHDF5_BUILD_EXAMPLES=OFF -DHDF5_BUILD_TOOLS=OFF -DHDF5_BUILD_UTILS=OFF -DHDF5_BUILD_HL_LIB=ON \
  -DHDF5_ENABLE_PARALLEL=ON -DHDF5_ENABLE_Z_LIB_SUPPORT=ON -DHDF5_ENABLE_SZIP_SUPPORT=OFF
fetch "https://github.com/Unidata/netcdf-c/archive/refs/tags/v${NetCDFVersion}.tar.gz"
buildDependency "${sources}/netcdf-c-${NetCDFVersion}" -DNETCDF_ENABLE_PARALLEL4=ON -DNETCDF_ENABLE_DAP=OFF \
  -DNETCDF_ENABLE_NCZARR=OFF -DNETCDF_ENABLE_PLUGINS=OFF -DNETCDF_ENABLE_TESTS=OFF -DNETCDF_ENABLE_EXAMPLES=OFF \
  -DNETCDF_BUILD_UTILITIES=OFF
exportVariable CMAKE_PREFIX_PATH "$(cygpath --windows "${prefix}")"
exportVariable NETCDF_DIR "$(cygpath --windows "${prefix}")"
prependPath "${prefix}/bin"

pythons=("$(cygpath --unix "${RUNNER_TOOL_CACHE}")/Python/${PythonVersion}."*/x64/python.exe)
python=$(printf '%s\n' "${pythons[@]}" | sort --version-sort | tail -1)
"${python}" -m venv "$(cygpath --windows "${temporary}/venv")"
"${temporary}/venv/Scripts/python.exe" -m pip install --quiet --requirement requirements.txt
# The CI scripts start the interpreter as python3. A Windows installation provides python.exe only.
printf '#!/bin/bash\nexec python "$@"\n' >"${temporary}/venv/Scripts/python3"
prependPath "${temporary}/venv/Scripts"
