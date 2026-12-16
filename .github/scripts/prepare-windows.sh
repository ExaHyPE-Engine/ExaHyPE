#!/bin/bash
# Installs the build tools, Intel MPI, libraries and Python packages of the CI jobs on a GitHub-hosted Windows runner.
# The later steps of the job inherit the environment of the Visual Studio developer prompt and of Intel MPI, with the
# clang-cl of Visual Studio first in the path.
# Usage: .github/scripts/prepare-windows.sh

set -euo pipefail

Scripts="$(dirname "$0")"
CcacheVersion=4.14.4
HDF5Version=1.14.6
IntelMPIInstaller=https://registrationcenter-download.intel.com/akdlm/IRC_NAS/8fd05348-8fd1-40e4-ba04-35bdb2ae9252/intel-mpi-2021.18.0.742_offline.exe
NetCDFVersion=4.9.3
PythonVersion=3.14
ZlibVersion=1.3.1

Temporary=$(cygpath --unix "${RUNNER_TEMP}")
Sources="${Temporary}/sources"
Prefix="${Temporary}/dependencies"
mkdir -p "${Sources}"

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
  local File="${Sources}/${1##*/}"
  bash "${Scripts}/retry.sh" curl --fail --silent --show-error --location --output "${File}" "$1"
  case "${File}" in
    *.zip) 7z x -y -o"$(cygpath --windows "${Sources}")" "$(cygpath --windows "${File}")" >/dev/null ;;
    *.tar.gz) tar -xzf "${File}" -C "${Sources}" ;;
  esac
}

# Configures, builds and installs a CMake project with cl into the dependency prefix.
buildDependency() {
  local Source
  Source=$(cygpath --mixed "$1")
  shift
  cmake -S "${Source}" -B "${Source}/build" -GNinja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=cl \
    -DCMAKE_CXX_COMPILER=cl -DCMAKE_INSTALL_PREFIX="$(cygpath --mixed "${Prefix}")" \
    -DCMAKE_PREFIX_PATH="$(cygpath --mixed "${Prefix}")" "$@"
  cmake --build "${Source}/build"
  cmake --install "${Source}/build"
}

# The dialog of the just-in-time debugger would stop a crashing program until the job reaches its time limit.
for Key in 'HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\AeDebug' \
  'HKLM\SOFTWARE\WOW6432Node\Microsoft\Windows NT\CurrentVersion\AeDebug'; do
  if reg query "${Key}" //v Debugger; then
    reg delete "${Key}" //v Debugger //f
  fi
done
reg add 'HKLM\SOFTWARE\Microsoft\Windows\Windows Error Reporting' //v DontShowUI //t REG_DWORD //d 1 //f

fetch "${IntelMPIInstaller}"
"${Sources}/${IntelMPIInstaller##*/}" -s -x -f "$(cygpath --windows "${Sources}/intel-mpi")"
"${Sources}/intel-mpi/bootstrapper.exe" -s --action install --eula=accept --log-dir="$(cygpath --windows "${Sources}")"

VisualStudio=$("/c/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' \
  -requires Microsoft.VisualStudio.Component.VC.Llvm.Clang -property installationPath | tr -d '\r')
MPIVariables=$(printf '%s\n' "/c/Program Files (x86)/Intel/oneAPI/mpi/"2*/env/vars.bat | sort --version-sort | tail -1)
printf '@call "%s\\VC\\Auxiliary\\Build\\vcvars64.bat" >nul\r\n@call "%s" >nul\r\n@set\r\n' "${VisualStudio}" \
  "$(cygpath --windows "${MPIVariables}")" >"${Sources}/environment.bat"
cmd //c set | tr -d '\r' | LC_ALL=C sort >"${Sources}/environment-before.txt"
cmd //c "$(cygpath --windows "${Sources}/environment.bat")" | tr -d '\r' | LC_ALL=C sort \
  >"${Sources}/environment-after.txt"

# Windows compares variable names and folders without regard to case.
pathEntries() {
  grep --ignore-case --max-count=1 '^path=' "$1" | cut -d= -f2- | tr ';' '\n' | sed '/^$/d'
}
declare -A KnownEntries=()
while IFS= read -r Entry; do
  KnownEntries["${Entry,,}"]=1
done < <(pathEntries "${Sources}/environment-before.txt")
AddedEntries=()
while IFS= read -r Entry; do
  if [ -z "${KnownEntries["${Entry,,}"]:-}" ]; then
    KnownEntries["${Entry,,}"]=1
    AddedEntries+=("${Entry}")
  fi
done < <(pathEntries "${Sources}/environment-after.txt")
for ((Index = ${#AddedEntries[@]} - 1; Index >= 0; Index--)); do
  prependPath "${AddedEntries[Index]}"
done
while IFS= read -r Line; do
  Name="${Line%%=*}"
  if [[ "${Name}" =~ ^[A-Za-z_][A-Za-z0-9_]*$ ]] && [ "${Name^^}" != PATH ]; then
    exportVariable "${Name}" "${Line#*=}"
  fi
done < <(LC_ALL=C comm -13 "${Sources}/environment-before.txt" "${Sources}/environment-after.txt")
if [ -z "${VCINSTALLDIR:-}" ]; then
  echo "Stopping because the script vcvars64.bat of Visual Studio left VCINSTALLDIR unset." >&2
  exit 1
fi
if [ -z "${I_MPI_ROOT:-}" ]; then
  echo "Stopping because the script ${MPIVariables##*/} of Intel MPI left I_MPI_ROOT unset." >&2
  exit 1
fi
prependPath "${VCINSTALLDIR}Tools\\Llvm\\x64\\bin"

fetch "https://github.com/ccache/ccache/releases/download/v${CcacheVersion}/ccache-${CcacheVersion}-windows-x86_64.zip"
prependPath "${Sources}/ccache-${CcacheVersion}-windows-x86_64"

# The dependencies stay out of the compiler cache of the job.
unset CMAKE_C_COMPILER_LAUNCHER CMAKE_CXX_COMPILER_LAUNCHER
fetch "https://github.com/madler/zlib/releases/download/v${ZlibVersion}/zlib-${ZlibVersion}.tar.gz"
buildDependency "${Sources}/zlib-${ZlibVersion}" -DZLIB_BUILD_EXAMPLES=OFF
fetch "https://github.com/HDFGroup/hdf5/releases/download/hdf5_${HDF5Version}/hdf5-${HDF5Version}.tar.gz"
buildDependency "${Sources}/hdf5-${HDF5Version}" -DBUILD_SHARED_LIBS=ON -DBUILD_STATIC_LIBS=OFF -DBUILD_TESTING=OFF \
  -DHDF5_BUILD_EXAMPLES=OFF -DHDF5_BUILD_TOOLS=OFF -DHDF5_BUILD_UTILS=OFF -DHDF5_BUILD_HL_LIB=ON \
  -DHDF5_ENABLE_PARALLEL=ON -DHDF5_ENABLE_Z_LIB_SUPPORT=ON -DHDF5_ENABLE_SZIP_SUPPORT=OFF
fetch "https://github.com/Unidata/netcdf-c/archive/refs/tags/v${NetCDFVersion}.tar.gz"
buildDependency "${Sources}/netcdf-c-${NetCDFVersion}" -DNETCDF_ENABLE_PARALLEL4=ON -DNETCDF_ENABLE_DAP=OFF \
  -DNETCDF_ENABLE_NCZARR=OFF -DNETCDF_ENABLE_PLUGINS=OFF -DNETCDF_ENABLE_TESTS=OFF -DNETCDF_ENABLE_EXAMPLES=OFF \
  -DNETCDF_BUILD_UTILITIES=OFF
exportVariable CMAKE_PREFIX_PATH "$(cygpath --windows "${Prefix}")"
exportVariable NETCDF_DIR "$(cygpath --windows "${Prefix}")"
prependPath "${Prefix}/bin"

Pythons=("$(cygpath --unix "${RUNNER_TOOL_CACHE}")/Python/${PythonVersion}."*/x64/python.exe)
Python=$(printf '%s\n' "${Pythons[@]}" | sort --version-sort | tail -1)
"${Python}" -m venv "$(cygpath --windows "${Temporary}/venv")"
bash "${Scripts}/retry.sh" "${Temporary}/venv/Scripts/python.exe" -m pip install --quiet --requirement requirements.txt
# The CI scripts start the interpreter as python3. A Windows installation provides python.exe only.
printf '#!/bin/bash\nexec python "$@"\n' >"${Temporary}/venv/Scripts/python3"
prependPath "${Temporary}/venv/Scripts"
