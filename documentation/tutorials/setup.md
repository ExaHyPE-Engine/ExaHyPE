# Running the Tutorials

Learn ExaHyPE step by step with the five Jupyter notebooks in the folder `tutorials` of the
repository. In each notebook, you generate, build, run and visualise one application. You find its
C++ file next to the notebook. Read the notebooks here, or work through them yourself: Start
JupyterLab with one of the two routes below and open a notebook.

| Part | Notebook | Content |
|---|---|---|
| 1 | `01-acoustic/AcousticWaves.ipynb` | A complete linear ADER-DG solver with a point source, and the loop of build, run and visualisation |
| 2 | `02-shallow-water/ShallowWater.ipynb` | A non-linear ADER-DG solver to complete yourself, a non-conservative product and static mesh refinement |
| 3 | `03-euler/Euler.ipynb` | A finite-volume solver for compressible flow around an airfoil with a bow shock |
| 4 | `04-limiting/EulerShock.ipynb` | A 2D Riemann problem with the a posteriori subcell limiter, and the same run without it |
| 5 | `05-elastic/ElasticWaves.ipynb` | 3D elastic waves, a slice viewer and the OpenMP strong scaling of the solver |

## Route A: The Tutorials Container

Pull the image `ghcr.io/exahype-engine/tutorials` from the
[GitHub Container Registry](https://github.com/orgs/ExaHyPE-Engine/packages).
You get the compiled libraries, the notebooks and a JupyterLab server:

```bash
docker pull ghcr.io/exahype-engine/tutorials
docker run -p 8888:8888 ghcr.io/exahype-engine/tutorials
```

Open <http://localhost:8888> in a browser and start with `01-acoustic/AcousticWaves.ipynb`. On a Mac
with Apple silicon, run the image through emulation with
`docker run --platform linux/amd64 -p 8888:8888 ghcr.io/exahype-engine/tutorials`.

## Route B: A Build from Source

You need a C++20 compiler, CMake 3.31 or newer, Python 3.11 or newer, MPI and a parallel HDF5.
Install them with the package manager of your system.

On Ubuntu and Debian, the parallel NetCDF lives beside the system libraries, so CMake needs its path:

```bash
sudo apt-get install build-essential cmake python3-venv libopenmpi-dev libhdf5-openmpi-dev libnetcdf-mpi-dev
export NETCDF_DIR=/usr/lib/$(dpkg-architecture -qDEB_HOST_MULTIARCH)/netcdf/mpi
```

On Fedora and RHEL:

```bash
sudo dnf install gcc-c++ cmake openmpi-devel hdf5-openmpi-devel netcdf-openmpi-devel
```

On macOS with Homebrew:

```bash
brew install cmake libomp open-mpi hdf5-mpi
```

Homebrew builds NetCDF against its serial HDF5. On macOS, replace `cmake ..` below with
`cmake .. -DEXAHYPE_WITH_NETCDF=OFF -DOpenMP_ROOT=$(brew --prefix libomp)`.

Then clone, build and start JupyterLab in the same terminal:

```bash
GIT_LFS_SKIP_SMUDGE=1 git clone --depth 1 https://github.com/ExaHyPE-Engine/ExaHyPE.git
cd ExaHyPE
mkdir build && cd build
cmake ..
make -j$(getconf _NPROCESSORS_ONLN)
cd ..
python3 -m venv venv
source venv/bin/activate
pip install -r requirements.txt
pip install -e .
cd tutorials
jupyter lab
```

The notebooks use the Python API of the checkout and the libraries in `build`. After a new login,
run `source venv/bin/activate` in the checkout before `jupyter lab`. For the build options, see
[Installation](../getting-started/installation.md).

```{note}
You can run every tutorial on a GPU. Build the libraries with a GPU backend from
[Compilers and GPU Backends](../getting-started/installation.md#compilers-and-gpu-backends) and run
the same notebooks.
```
