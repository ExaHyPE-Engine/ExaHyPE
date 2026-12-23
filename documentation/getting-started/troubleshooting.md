# Troubleshooting

Something does not build or run? Find your symptom below and apply the fix. Have a different
problem? Open an [issue](https://github.com/ExaHyPE-Engine/ExaHyPE/issues).

## Building the Libraries

**CMake warns `Disabling EXAHYPE_WITH_HDF5 because CMake cannot find an HDF5 installation`.**

You can still build, but without HDF5 output, and the option stays off in the CMake cache. Install
HDF5 with parallel I/O, tell CMake where it is and switch the option on again:

```bash
cmake .. -DEXAHYPE_WITH_HDF5=ON -DHDF5_ROOT=/path/to/hdf5
```

**CMake stops with `Cannot offload with EXAHYPE_WITH_GPU_BACKEND=ompt and GNU`.**

Use Clang, the NVIDIA HPC SDK or the Intel compiler for the OpenMP target backend, for example with
`-DCMAKE_CXX_COMPILER=clang++`.

**`make` or `ninja` runs for a very long time.**

Without a target, you build everything six times: `Release`, `Debug` and `Asserts`, each in 2D and 3D.
Build only the library that your application links:

```bash
cmake --build . --target ExaHyPERelease2D --parallel 8
```

## Compilers and GPU Backends

**Clang picks an old standard library.**

Clang takes the standard library from a GCC installation, and so do the Intel and AMD compilers. Run
`clang++ -v` to see which one. To pick a newer one, add
`--gcc-install-dir=/path/to/gcc/lib/gcc/x86_64-linux-gnu/14` to `EXAHYPE_EXTRA_CXX_FLAGS` and
`EXAHYPE_EXTRA_LINK_FLAGS`. On a module system, load the newer GCC module after the compiler module.

**Intel MPI calls the wrong compiler.**

The wrapper `mpiicpc` calls `icpc` by default. Switch it to `icpx`:

```bash
export I_MPI_CXX=icpx
```

**The MPI wrappers of the NVIDIA HPC SDK fail to find MPI.**

You see this in a container without a GPU driver when `NVHPC_CUDA_HOME` is set. Set
`NVCOMPILER_COMM_LIBS_HOME` to the `comm_libs/<version>` folder that HDF5 links. For `prterun` of
HPC-X, install the package `libnl-route-3-200`.

**CUDA 13 rejects your GCC.**

Use GCC 15 or older with CUDA 13.0. From NVIDIA's apt repository, you need only
`cuda-nvcc-13-<minor>`, `cuda-cudart-dev-13-<minor>`, `libcublas-dev-13-<minor>` and
`cuda-cccl-13-<minor>`. Install them with `--no-install-recommends`.

**A CUDA build fails with Clang as the CUDA compiler.**

Use nvcc as the CUDA compiler: Configure with `-DCMAKE_CUDA_COMPILER=<path>/nvcc`. Your C++
compiler becomes the host compiler of nvcc automatically. The build passes nvcc's `-Xcompiler` flags
to every CUDA source.

**Clang links the OpenMP runtime of another compiler.**

Give Clang the LLVM `libomp.so` of a matching version. Point CMake to it with
`-DOpenMP_omp_LIBRARY=/path/to/libomp.so` and put it first in `LD_LIBRARY_PATH`. With the OpenMP
runtime of the NVIDIA HPC SDK, the symbol `kmp_set_blocktime` stays undefined. The LLVM 18 runtime
aborts under ExaHyPE's task graph.

**AdaptiveCpp does not build with an LLVM release archive.**

The archive ships neither `libLLVM.so` nor `LLVMgold.so`. Build AdaptiveCpp with
`ACPP_COMPILER_FEATURE_PROFILE=minimal` and link ExaHyPE with
`-DEXAHYPE_EXTRA_LINK_FLAGS=-fuse-ld=lld`.

**An Intel GPU does not initialise.**

You see `UR_RESULT_ERROR_UNINITIALIZED` when your oneAPI is newer than the GPU driver of the node.
Use an older oneAPI on such nodes.

## Building an Application

**Python stops with `ModuleNotFoundError: No module named 'exahype'`.**

Activate the virtual environment that you created during the [Installation](installation.md), or
add the folder `api` of the checkout to the search path:

```bash
export PYTHONPATH=/path/to/ExaHyPE/api
```

**The script stops with `Terminated because a CMake build directory with the file 'ExaHyPEConfig.cmake' cannot be found`.**

Is your script outside the checkout? Point it to the build directory of the libraries:

```bash
export EXAHYPE_BUILD_DIR=/path/to/ExaHyPE/build
```

Do you see `Terminated because the file '<path>/ExaHyPEConfig.cmake' cannot be found` instead? Then
`EXAHYPE_BUILD_DIR` points to a folder that CMake has not configured. Correct the path. For the
details, see [Select a Build Directory](installation.md#select-a-build-directory).

**The script stops with `ninja: error: '.../libExaHyPEAsserts2D.a', needed by '.../ExaHyPE', missing`.**

With `make`, the message is `No rule to make target '.../libExaHyPEAsserts2D.a'`. You have not
built this library yet. Read the build mode and the dimension from the file name, build the library
in the build directory and run the script again:

```bash
cmake --build . --target ExaHyPEAsserts2D --parallel 8
```

## Running a Simulation

**A rank starts fewer threads than `OMP_NUM_THREADS`.**

Open MPI binds every rank to a few cores by default, and you then get only one thread per core. Switch
the binding off and check the thread count in the line `OpenMP` at the start of the output:

```bash
OMP_NUM_THREADS=4 mpirun --bind-to none -np 2 ./ExaHyPE
```

**The run stops with `Terminated because the simulation is unstable: The time step size is not finite or at most 1e-10`.**

Your solution blew up. The next line, `Received the time step size ...`, shows the time step size, the
maximum eigenvalue and the time. A run with snapshots (`-ns` above 0) also writes a final snapshot.
Open it to find the cells where it happened, then check these points:

- Does your maximum eigenvalue bound every wave speed of your PDE?
- Does your initial condition set every variable, the auxiliary variables included?
- Do your boundary conditions set every variable of the outer state?
- Is the factor of `exahype.TimeStepping.Adaptive` too large? Most finite-volume examples use 0.5.

Do you see `Terminated because the maximum eigenvalue is not finite or negative in a cell` instead? Then
your solution or your maximum eigenvalue became invalid, for example NaN. Check the same points.

Does your ADER-DG solver fail at a shock or a steep front? Add the subcell limiter. It finds the
cells where the new solution is unphysical or oscillates, and recomputes them with a finite-volume
scheme on subcells:

```python
solver.add_subcell_limiter(exahype.fv.Godunov(), number_of_dmp_observables=1)
solver.set_pde_terms(physical_admissibility=True, dmp_observables=True)
```

You then write two more functions in C++: `isPhysicallyAdmissible` rejects a state, for example
one with a negative density. `mapDMPObservables` selects the quantities that the limiter checks for
new extrema. Work through a complete example in the tutorial
[Part 4 - A 2D Euler Shock with A Posteriori Limiting](../tutorials/04-limiting/EulerShock.ipynb).

**Where are the debug messages?**

You only get them from a `Debug` build, and only if you ask for them. Build your application with
`--build-mode Debug` and switch them on at run time:

```bash
EXAHYPE_LOG_DEBUG=1 ./ExaHyPE
```

To select the messages of single components, read
[Debug Messages](first-simulation.md#debug-messages).
