# Installation

Build the ExaHyPE libraries once with CMake and install the Python package `exahype`. For each
application, you then generate C++ code with Python and compile it against the libraries.

## Requirements

| Software | Version | Purpose |
|---|---|---|
| C++ and C compiler | C++20 and C17 | Tested with GCC, LLVM Clang, Intel oneAPI, NVIDIA HPC SDK, AMD ROCm and Apple Clang |
| CMake | 3.31 or newer | Configures and builds the libraries and the applications |
| Python | 3.11 or newer | Runs the code generator of the applications |
| MPI | With `MPI_THREAD_MULTIPLE` | Required |
| OpenMP | 5.0 or newer | Required for multithreading |
| HDF5 | With parallel I/O | Optional and on by default. Required for writing VTKHDF and HDF5 snapshots |
| NetCDF | NetCDF-4 with HDF5 and parallel I/O | Optional and on by default. Required for reading and writing NetCDF files |
| zlib | Any | Optional and on by default. Compresses the VTU snapshots |
| Git LFS | Any | Downloads the scenario data of some applications |

We test ExaHyPE on Linux (x86 and ARM), macOS and Windows. To skip the setup of the dependencies, use
one of our images: [Containers and Spack](containers.md).

## Get the Code

```bash
git clone https://github.com/ExaHyPE-Engine/ExaHyPE.git
cd ExaHyPE
```

Some applications keep large scenario files in Git LFS. To clone without them, run
`GIT_LFS_SKIP_SMUDGE=1 git clone ...`. Download them later with `git lfs pull`.

## Configure and Build the Libraries

```bash
mkdir build
cd build
cmake ..
make -j$(getconf _NPROCESSORS_ONLN)
```

If you prefer Ninja, run `cmake .. -GNinja` and then `ninja`. One build gives you every library in
three build modes, each in 2D and 3D:

| Library | Content |
|---|---|
| `TarchRelease`, `TarchDebug`, `TarchAsserts` | Technical architecture: Logging, MPI, tasking, file writers, accelerator interface |
| `PeanoRelease2D`, ..., `PeanoAsserts3D` | Spacetree, cell connectivity, halo exchange, space-filling curves |
| `ExaHyPERelease2D`, ..., `ExaHyPEAsserts3D` | Solver families, tracers, runner |

| Build mode | Effect |
|---|---|
| `Release` | Optimised code, assertions and debug messages compiled out |
| `Asserts` | Optimised code with debug symbols and assertions |
| `Debug` | Unoptimised code with assertions and debug messages |

To save build time, restrict the build to one mode with `-DSUPPORTED_BUILD_TYPES=Release` and to one
dimension with `-DSUPPORTED_DIMENSIONS=2`. You choose the mode of an application later, when you
generate its code.

Run `ccmake ..` to browse every option with its documentation. These are the main ones:

| Option | Default | Effect |
|---|---|---|
| `EXAHYPE_WITH_GPU_BACKEND` | `none` | GPU backend: `none`, `native` (CUDA, HIP or SYCL), `kokkos`, `acpp` (AdaptiveCpp) or `ompt` (OpenMP target) |
| `EXAHYPE_WITH_GPU_ARCH` | `none` | Device architecture, such as `sm_80`, `gfx90a` or `spir64` |
| `EXAHYPE_WITH_CPU_ARCH` | `native` | Instruction set of the host code |
| `EXAHYPE_WITH_HDF5` | `ON` | HDF5 support |
| `EXAHYPE_WITH_NETCDF` | `ON` | NetCDF support |
| `EXAHYPE_WITH_ZLIB` | `ON` | Compression of VTU snapshots with zlib |
| `EXAHYPE_WITH_FPE` | `OFF` | Traps on floating-point exceptions |
| `EXAHYPE_WITH_SANITIZER` | `none` | `address`, `undefined`, `address+undefined` or `thread` |
| `EXAHYPE_WITH_SPACE_FILLING_CURVE` | `Peano` | `Peano` (three children per axis) or `Hilbert` (two children per axis) |
| `BUILD_TESTING` | `OFF` | Builds the unit tests |

## Compilers and GPU Backends

Choose the compiler with `CC` and `CXX` (or `CMAKE_C_COMPILER` and `CMAKE_CXX_COMPILER`). Choose the
GPU backend and the device with two CMake options:

```bash
CC=clang CXX=clang++ cmake .. -DEXAHYPE_WITH_GPU_BACKEND=ompt -DEXAHYPE_WITH_GPU_ARCH=sm_80
```

- `EXAHYPE_WITH_GPU_BACKEND` is `none`, `native`, `kokkos`, `acpp` or `ompt`.
- `EXAHYPE_WITH_GPU_ARCH` is an NVIDIA architecture (`sm_75` to `sm_121`), an AMD architecture
  (`gfx906` to `gfx950`) or `spir64` for Intel GPUs.

That is all you set. CMake works out the offloading flags and passes them on to your applications.

### Tested Combinations

We build all of these in our CI, in all three build modes. You find the Linux toolchains in our images:
[Containers and Spack](containers.md).

| Toolchain | `CC` | `CXX` | GPU backends |
|---|---|---|---|
| GCC | `gcc` | `g++` | `native` (CUDA); `kokkos` (with `CXX=nvcc_wrapper`) |
| LLVM | `clang` | `clang++` | `native` (CUDA); `ompt`; `kokkos`; `acpp` |
| Intel oneAPI | `icx` | `icpx` | `native` (SYCL); `ompt`; `kokkos`; `acpp` (with the Clang of AdaptiveCpp) |
| NVIDIA HPC SDK | `nvc` | `nvc++` | CPU only |
| GCC 14 on ARM Linux | `gcc-14` | `g++-14` | CPU only |
| Clang 19 on ARM Linux | `clang-19` | `clang++-19` | CPU only |
| Apple Clang on macOS | `clang` | `clang++` | CPU only |
| LLVM Clang on Windows | `clang-cl` | `clang-cl` | CPU only |
| AMD ROCm | `amdclang` | `amdclang++` | `native` (HIP); `ompt`; `kokkos` (with `CXX=hipcc`); `acpp` |

### Backends

`native`
: The vendor language of the device. With an `sm_*` architecture you get CUDA, built with the CUDA
  toolkit and your C++ compiler as host compiler. With a `gfx*` architecture you get HIP. With
  `spir64` you get SYCL, built with `icpx` and `-fsycl -fsycl-targets=spir64`.

`ompt`
: OpenMP target offloading. Use Clang for `sm_*`, `gfx*` and `spir64`, the NVIDIA HPC SDK for `sm_*`
  (it compiles with `-mp=gpu -gpu=ccXX`) or the Intel compilers for `spir64`. GCC is not supported.

`kokkos`
: Kokkos with its CUDA, HIP or SYCL backend. To use your own Kokkos, pass `-DKokkos_DIR=...`.
  Otherwise CMake downloads Kokkos and builds it for your architecture. Compile the CUDA build
  with `CXX=nvcc_wrapper` and the HIP build with `CXX=hipcc`.

`acpp`
: AdaptiveCpp, a SYCL implementation. To use your own AdaptiveCpp, pass `-DAdaptiveCpp_DIR=...`.
  Otherwise CMake downloads AdaptiveCpp and builds it. CMake picks the target from the
  architecture: `cuda:sm_XX`, `hip:gfxXXX` or `generic` for `spir64`.

CMake downloads Kokkos and AdaptiveCpp during the configuration. On a machine without internet
access, install the library first and point CMake to it.

### Host Architecture

By default, ExaHyPE optimises the host code for the CPU you compile on. If you run on a different one,
set the target yourself, for example with `-DEXAHYPE_WITH_CPU_ARCH=znver3`.

### Further Compiler Flags

Add your own flags to every target with `EXAHYPE_EXTRA_CXX_FLAGS`, `EXAHYPE_EXTRA_C_FLAGS`,
`EXAHYPE_EXTRA_CUDA_FLAGS`, `EXAHYPE_EXTRA_HIP_FLAGS`, `EXAHYPE_EXTRA_DEFINITIONS` and
`EXAHYPE_EXTRA_LINK_FLAGS`. Separate several flags with semicolons:

```bash
cmake .. -DEXAHYPE_EXTRA_CXX_FLAGS="-ffast-math;-g" -DEXAHYPE_EXTRA_LINK_FLAGS="-ltbb"
```

A compiler or a GPU backend fails to build? See
[Compilers and GPU Backends](troubleshooting.md#compilers-and-gpu-backends).

## Run the Unit Tests

Build and run the tests of every build mode, dimension and layer, on one rank and on several ranks:

```bash
cmake .. -DBUILD_TESTING=ON
make -j$(getconf _NPROCESSORS_ONLN)
ctest --output-on-failure
```

## Install the Python API

Install the code generator, a Python package, into a virtual environment from the root of the
checkout:

```bash
python3 -m venv venv
source venv/bin/activate
pip install -r requirements.txt
pip install -e .
```

You get the packages `exahype` and `postprocessing` in editable mode, so your changes in the checkout
take effect right away.

Does your project still import `exahype2`, the former name of the package? This works for now and prints
a warning. Replace `exahype2` with `exahype` in your imports, because a future release removes the old
name.

## Select a Build Directory

Place your application inside the checkout, and its Python script finds the build directory of the
libraries on its own. It searches the folder you run it in and all parent folders, each with its
direct subfolders.

If you have several build directories, for example one for the CPU and one for a GPU, pick one with
`EXAHYPE_BUILD_DIR`. You also need this when your application is outside the checkout:

```bash
export EXAHYPE_BUILD_DIR=/path/to/ExaHyPE/build-cuda
```

## Install the Libraries

```bash
cmake .. -DCMAKE_INSTALL_PREFIX=/path/to/install
make -j$(getconf _NPROCESSORS_ONLN) install
```

You find the libraries, the headers, the Python API and `ExaHyPEConfig.cmake` in the installation
directory. To build an application against it, set `EXAHYPE_BUILD_DIR=/path/to/install`.
