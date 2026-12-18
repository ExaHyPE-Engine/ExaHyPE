# Containers and Spack

Use a ready-made environment with all dependencies: A Docker image or a Spack installation. Both
give you the same software stack. In each compiler image you find one compiler toolchain with its MPI
library, the I/O libraries, the Python packages and the GPU libraries of
[Compilers and GPU Backends](installation.md#compilers-and-gpu-backends). You find the recipes in
the folder `utilities` of the repository.

## Docker Images

Pull the images from the
[GitHub Container Registry](https://github.com/orgs/ExaHyPE-Engine/packages).
Find their Dockerfiles in `utilities/docker` and the Spack environments of their dependencies in
`utilities/spack/compilers`.

| Image | Content |
|---|---|
| `ghcr.io/exahype-engine/gcc` | GCC, its MPI, Kokkos for CUDA `sm_75` |
| `ghcr.io/exahype-engine/llvm` | LLVM Clang, its MPI, Kokkos for CUDA `sm_75`, AdaptiveCpp for CUDA |
| `ghcr.io/exahype-engine/intel` | Intel oneAPI, its MPI, Kokkos for SYCL, AdaptiveCpp for Level Zero |
| `ghcr.io/exahype-engine/nvidia` | NVIDIA HPC SDK and its MPI |
| `ghcr.io/exahype-engine/amd` | AMD ROCm, its MPI, Kokkos for `gfx90a`, AdaptiveCpp for HIP |
| `ghcr.io/exahype-engine/arm` | GCC 14, Clang 19, Open MPI, HDF5 and NetCDF of Debian 13 for `linux/arm64` |
| `ghcr.io/exahype-engine/exahype` | The installed ExaHyPE engine and its Python API |
| `ghcr.io/exahype-engine/tutorials` | The `exahype` image with the tutorial notebooks and JupyterLab |
| `ghcr.io/exahype-engine/applications` | The `exahype` image with the applications |

Pick `gcc`, `llvm`, `intel`, `nvidia` or `amd` to build, run and visualise an application. All five
give you the same libraries and Python packages. You need `base` and `spack` only to build the other
images.

### Use an Image

Clone the repository and change into the checkout. Then start a container that mounts the checkout
at `/exahype`:

```bash
docker run -it -v ${PWD}:/exahype --rm --privileged ghcr.io/exahype-engine/<compiler>
docker run -it -v ${PWD}:/exahype --rm --privileged --gpus=all ghcr.io/exahype-engine/<compiler>
docker run -it -v ${PWD}:/exahype --rm --privileged -p 8888:8888 ghcr.io/exahype-engine/<compiler>
```

Use the second line to pass your GPUs into the container. Use the third line for JupyterLab: It
forwards port 8888. Start JupyterLab inside the container with
`jupyter lab --allow-root --port=8888 --no-browser --ip=0.0.0.0`.

The compiler images target `linux/amd64`. On a Mac with Apple silicon, use the native image
`arm`. To run a compiler image there, add `--platform linux/amd64`. Docker Desktop then emulates the
image.

### Build the Images

You rarely need this: A build takes hours and needs root rights. Run the commands in the root of the
checkout:

```bash
docker build -t ghcr.io/exahype-engine/base -f utilities/docker/Dockerfile.base .
docker build -t ghcr.io/exahype-engine/spack -f utilities/docker/Dockerfile.spack .
docker build -t ghcr.io/exahype-engine/gcc -f utilities/docker/Dockerfile.gcc .
docker build -t ghcr.io/exahype-engine/intel -f utilities/docker/Dockerfile.intel .
docker build -t ghcr.io/exahype-engine/nvidia -f utilities/docker/Dockerfile.nvidia .
docker build -t ghcr.io/exahype-engine/amd -f utilities/docker/Dockerfile.amd .
docker build -t ghcr.io/exahype-engine/llvm -f utilities/docker/Dockerfile.llvm .
docker build -t ghcr.io/exahype-engine/arm -f utilities/docker/Dockerfile.arm .
docker build -t ghcr.io/exahype-engine/exahype -f utilities/docker/Dockerfile.exahype .
docker build -t ghcr.io/exahype-engine/tutorials -f utilities/docker/Dockerfile.tutorials .
docker build -t ghcr.io/exahype-engine/applications -f utilities/docker/Dockerfile.applications .
```

Keep this order. Build `base` first and `spack` second. The compiler images and `exahype` build on
`spack`. `arm` builds on Debian 13 alone. `tutorials` and `applications` build on `exahype`.

## Spack

Install ExaHyPE with Spack if you cannot use Docker. Spack builds every package from source and
works without root rights. In the Spack repository `utilities/spack` (namespace `Peano`) you
find:

- The package `exahype2`.
- The packages `adaptivecpp`, `kokkos` and `llvm` that the container images use.
- One Spack environment per compiler image, in `compilers`.

### Set Up the Repository

Install Spack first: [Spack Getting Started](https://spack.readthedocs.io/en/latest/getting_started.html).
Then add the folder as a repository:

```bash
cd /path/to/ExaHyPE/utilities/spack
spack repo add .
spack list exahype2
```

If the last command prints `exahype2`, Spack has found the repository.

### Install ExaHyPE

```bash
spack info exahype2
spack install exahype2
spack install exahype2 +cuda cuda_arch=80 gpu_backend=native
```

You get the branch `main` and the Python packages of `requirements.txt`. Run `spack load exahype2`
before you build an application: The command sets `PEANO_BUILD_DIR` to the installation and puts the
Python API on the `PYTHONPATH`.

| Variant | Default | Effect |
|---|---|---|
| `hdf5` | On | Builds with HDF5 support (`PEANO_WITH_HDF5`) |
| `netcdf` | On | Builds with NetCDF support (`PEANO_WITH_NETCDF`) |
| `cuda` | Off | Builds for an NVIDIA GPU together with `cuda_arch` |
| `gpu_backend` | `native` | The GPU backend of a CUDA build: `native`, `kokkos`, `acpp` or `ompt` |

### Remove the Installation and the Repository

```bash
spack uninstall -y exahype2
spack repo remove Peano
spack gc -y
spack clean -a
```
