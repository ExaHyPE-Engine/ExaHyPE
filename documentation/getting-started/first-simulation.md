# First Simulation

Run your first example: A Gaussian density bell moves through a periodic unit square, computed with the
compressible Euler equations. You need the libraries and the Python API from
[Installation](installation.md).

## Generate and Build

```bash
cd examples/fv
python3 gaussian_bell.py
```

Open `gaussian_bell.py` to see how you describe the domain, a finite-volume solver and the PDE terms.
Its last line, `project.generate_and_build()`, gives you:

1. The C++ classes in `GaussianBell.generated`.
2. The CMake build tree in `GaussianBell.build`.
3. The executable `ExaHyPE` next to the script.

Pass these options to any ExaHyPE Python script:

| Option | Effect |
|---|---|
| `--dimensions 3` | Generates the 3D variant |
| `--build-mode Debug` | Links the `Debug` libraries. The other modes are `Asserts` and `Release` (default) |
| `--generate-only` | Writes the C++ code and skips the compilation |
| `-j 8` | Compiles with eight jobs |
| `--verbose` | Prints the debug messages of the generator |
| `--help` | Prints all options of the script and exits |

The examples and the applications add options of their own. You find these in nearly all of them:

| Option | Effect |
|---|---|
| `--end-time 0.1` | Sets the default end time of the executable |
| `--grid-levels 3` | Sets the default grid levels of the executable |
| `--degrees-of-freedom 8` | Sets the volumes per axis of a patch, or the nodes per axis of a cell for a discontinuous Galerkin solver |

To add options to a script of your own, see [The Project](../user-guide/project.md).

## Run

```bash
./ExaHyPE --gridLevels 3
```

Three grid levels give you $27^2$ cells with $16^2$ volumes each. You see the configuration first,
then one report per time step and a summary at the end.

Without options, you get the defaults of the script: End time 0.5, six grid levels and ten
snapshots.

Change the end time and the number of snapshots on the command line:

```bash
./ExaHyPE --gridLevels 3 --endTime 1 --numberOfSnapshots 20
```

Start several ranks with `mpirun`, here two ranks with four threads each:

```bash
OMP_NUM_THREADS=4 mpirun --bind-to none -np 2 ./ExaHyPE --gridLevels 3
```

### Runtime Settings

Pass these options to any ExaHyPE executable. Run `./ExaHyPE --help` to see them with the defaults
of your application.

| Option | Effect |
|---|---|
| `-l, --gridLevels <n>` | Sets the coarsest and the finest grid level to `n` |
| `-lmin, --minGridLevels <n>` | Sets the coarsest grid level |
| `-lmax, --maxGridLevels <n>` | Sets the finest grid level. A value above the coarsest level switches adaptive mesh refinement on |
| `-et, --endTime <t>` | Advances the whole domain to the time `t` |
| `-tmin, --minTerminalTime <t>` | Stops the run once every solver has reached the time `t` |
| `-tmax, --maxTerminalTime <t>` | Stops the run once one solver has reached the time `t` |
| `-nt, --numberOfTimeSteps <n>` | Stops the run after `n` time steps. A value of zero or below removes the limit |
| `-ns, --numberOfSnapshots <n>` | Writes `n` snapshots. A value of zero or below switches the output off |
| `-nsv, --numberOfVolumeSnapshots <n>` | Writes `n` snapshots of the cells, or the number of `-ns` if you leave this option out. A value of zero or below switches them off |
| `-nsf, --numberOfFaceSnapshots <n>` | Writes `n` snapshots of the faces that you select with `plot_faces` in the Python script, or the number of `-ns` if you leave this option out. A value of zero or below switches them off |
| `-nsp, --numberOfParticleSnapshots <n>` | Writes `n` snapshots of the particles, such as tracers, or the number of `-ns` if you leave this option out. A value of zero or below switches them off |
| `-fpt, --firstPlotTimeStamp <t>` | Writes the first snapshot at the time `t` |
| `-o, --outputPath <path>` | Writes the snapshots into the folder `path` |
| `-pf, --plotFormat <format>` | Selects the file format of the snapshots: `vtu`, `hdf5`, `netcdf` or `vtkhdf` |
| `-pdp, --plotDoublePrecision` | Writes the snapshots in double precision |
| `-li, --timeStepLogInterval <seconds>` | Waits at least this long between two time step reports |
| `-cf, --configFile <path>` | Reads the settings from a JSON file. The executable reads `./config.json` if it exists |
| `-ct, --communicationThread` | Runs the MPI communication on a thread of its own. Set `OMP_NUM_THREADS` below the number of cores of a rank |
| `-dlb, --disableLoadBalancing` | Keeps the rank partition of the initial grid when the grid changes |
| `--timeoutWarning <seconds>` | Warns when a rank waits longer than this for a message. Zero switches the warning off |
| `--deadlockTimeout <seconds>` | Stops the run when a rank waits longer than this for a message. Zero switches the check off |
| `-v, --verbose` | Prints the time stamp, the core and the scope in front of every log line |
| `-h, --help` | Prints all options and exits |

Add options of your own with `add_runtime_parameter` in the Python script. They show up in the same
help text, and your PDE terms read them as `parameters.<name>`.

### Debug Messages

Build your application with `--build-mode Debug` to get debug messages. Pick the ones you want to see
at run time with the environment variable `PEANO_LOG_DEBUG`:

```bash
PEANO_LOG_DEBUG=exahype2::dg,tarch::mpi ./ExaHyPE
```

You select them by scope: The namespace, the class and the function that the message comes from. Run
with `--verbose` to see it.

| Value | Effect |
|---|---|
| Unset, empty, `0`, `false`, `off` or `no` | Hides every debug message |
| `1`, `true`, `on`, `yes`, `all` or `*` | Shows every debug message |
| A comma-separated list of prefixes | Shows the messages whose scope starts with one of the prefixes |

A prefix can be a namespace (`exahype2::dg`), a class (`peano4::Spacetree`) or a single
function.

## Look at the Result

Open `GaussianBell.output/volume/MUSCLHancockSolver.vtkhdf` in ParaView to see the snapshots. To
render them into images instead, use the postprocessing package:

```bash
render-solution MUSCLHancockSolver --field rho --output-dir frames
```

Find the L1, L2 and Linf errors against the analytical solution over time in
`GaussianBell.output/Error.csv`. Plot them into `GaussianBell.output/Error.png`:

```bash
plot-error-norms GaussianBell.output/Error.csv
```

## Next Steps

- [Running the Tutorials](../tutorials/setup.md): Learn the solvers step by step in Jupyter notebooks.
- Examples: Browse the folder `examples` for further finite-volume, ADER-DG and Runge-Kutta DG
  scenarios.
