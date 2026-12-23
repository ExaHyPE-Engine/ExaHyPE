<!-- SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org> -->
<!-- SPDX-License-Identifier: BSD-3-Clause -->

<div align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="./documentation/branding/exahype-logo-dark.png">
    <source media="(prefers-color-scheme: light)" srcset="./documentation/branding/exahype-logo-light.png">
    <img src="./documentation/branding/exahype-logo-light.png" alt="ExaHyPE" width="600">
  </picture>
</div>

<p align="center">
  <a href="https://github.com/ExaHyPE-Engine/ExaHyPE/actions/workflows/ci.yml?query=branch%3Amain"><img src="https://img.shields.io/github/check-runs/ExaHyPE-Engine/ExaHyPE/main?nameFilter=CPU%20Result&label=CPU" alt="CPU"></a>
  <a href="https://github.com/ExaHyPE-Engine/ExaHyPE/actions/workflows/ci.yml?query=branch%3Amain"><img src="https://img.shields.io/github/check-runs/ExaHyPE-Engine/ExaHyPE/main?nameFilter=GPU%20Result&label=GPU" alt="GPU"></a>
  <a href="https://github.com/ExaHyPE-Engine/ExaHyPE/actions/workflows/ci.yml?query=branch%3Amain"><img src="https://img.shields.io/github/check-runs/ExaHyPE-Engine/ExaHyPE/main?nameFilter=Sanitizers%20Result&label=Sanitizers" alt="Sanitizers"></a>
  <a href="https://github.com/ExaHyPE-Engine/ExaHyPE/actions/workflows/ci.yml?query=branch%3Amain"><img src="https://img.shields.io/github/check-runs/ExaHyPE-Engine/ExaHyPE/main?nameFilter=Static%20Checks%20Result&label=Static%20Checks" alt="Static Checks"></a>
  <br>
  <a href="https://doi.org/10.5281/zenodo.14536563"><img src="https://zenodo.org/badge/DOI/10.5281/zenodo.14536563.svg" alt="DOI"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-BSD--3--Clause-blue.svg" alt="License: BSD-3-Clause"></a>
</p>

<p align="center">
  <b>An open-source engine for adaptive, high-order simulations of hyperbolic PDEs on CPUs and GPUs</b>
</p>

<p align="center">
  <a href="#overview">Overview</a> ·
  <a href="#features">Features</a> ·
  <a href="#quick-start">Quick Start</a> ·
  <a href="#showcases-and-results">Showcases and Results</a> ·
  <a href="#get-help">Get Help</a> ·
  <a href="#citation">Citation</a>
</p>

## Overview

ExaHyPE is an open-source engine for solving hyperbolic partial differential equations with
high-order methods on dynamically adaptive meshes. You describe your model in a short Python script
and get optimised C++ code that runs on anything from a laptop to a GPU supercomputer.

Find more information on the [ExaHyPE Website](https://exahype.org).

## Features

- High-order ADER discontinuous Galerkin, Runge-Kutta discontinuous Galerkin and finite-volume solvers
- A posteriori subcell limiting for solutions with shocks
- Static and dynamic adaptive mesh refinement on a spacetree
- Dynamic load balancing
- Hybrid parallel execution with MPI and OpenMP
- One application code for CPUs and for NVIDIA, AMD and Intel GPUs
- Native GPU backends (CUDA, HIP, SYCL) and portable backends (Kokkos, AdaptiveCpp, OpenMP target)
- Support for particle tracers and point sources
- Parallel solution output in VTKHDF, HDF5, NetCDF and VTU
- A Python API that generates, builds and configures an application

## Quick Start

New to ExaHyPE? Start here:

- [Installation](https://exahype.readthedocs.io/en/latest/getting-started/installation.html): Build ExaHyPE from source.
- [Containers and Spack](https://exahype.readthedocs.io/en/latest/getting-started/containers.html): Use a ready-made environment with all dependencies.
- [First Simulation](https://exahype.readthedocs.io/en/latest/getting-started/first-simulation.html): Generate, build and run your first example.
- [Running the Tutorials](https://exahype.readthedocs.io/en/latest/tutorials/setup.html): Learn the solvers and features step by step in Jupyter notebooks.
- [Examples](examples): Browse further scenarios for each solver.
- [User Guide](https://exahype.readthedocs.io/en/latest/user-guide/project.html): Read about solvers, meshes and features in depth.
- [Python API](https://exahype.readthedocs.io/en/latest/reference/python-api.html) and [C++ API](https://exahype.readthedocs.io/en/latest/reference/cpp-api.html): Look up the API.

## Showcases and Results

<table>
  <tr>
    <td width="50%" valign="top">
      <a href="https://exahype.readthedocs.io/en/latest/showcases/loh1.html">
        <picture>
          <source media="(prefers-color-scheme: dark)" srcset="./documentation/results/loh1/loh1-card-play-dark.jpg">
          <source media="(prefers-color-scheme: light)" srcset="./documentation/results/loh1/loh1-card-play-light.jpg">
          <img src="./documentation/results/loh1/loh1-card-play-light.jpg" alt="Seismic waves of the LOH.1 benchmark in a block of layered ground" width="100%">
        </picture>
      </a>
      <br>
      <b>Seismic Waves</b>
      <br>
      Seismic waves from a point source in layered ground (LOH.1 benchmark), scaled across four HPC systems.
      <br>
      <a href="https://exahype.readthedocs.io/en/latest/showcases/loh1.html">Watch the video</a>
    </td>
    <td width="50%" valign="top">
      <a href="https://exahype.readthedocs.io/en/latest/showcases/tafjord.html">
        <img src="./documentation/results/tafjord/tafjord-card-play.jpg" alt="Free-surface elevation of the tsunami in the Tafjord" width="100%">
      </a>
      <br>
      <b>Landslide and Tsunami</b>
      <br>
      The 1934 Tafjord landslide and the tsunami it triggered, in one coupled simulation.
      <br>
      <a href="https://exahype.readthedocs.io/en/latest/showcases/tafjord.html">Watch the video</a>
    </td>
  </tr>
</table>

## Get Help

Have a question or found a bug? Open an [issue](https://github.com/ExaHyPE-Engine/ExaHyPE/issues).
For common setup problems, see [Troubleshooting](https://exahype.readthedocs.io/en/latest/getting-started/troubleshooting.html).

## Contribute

Want to contribute? Read [Contributing to ExaHyPE](CONTRIBUTING.md) and the
[Contributor Covenant Code of Conduct](CODE_OF_CONDUCT.md) first.

## Citation

If you use ExaHyPE in your research, please cite it. Find the citation data in
[`CITATION.cff`](CITATION.cff).

## License

ExaHyPE is available under the [BSD 3-Clause License](LICENSE). The repository follows the
[REUSE specification](https://reuse.software): Every file states its copyright and licence in an SPDX
header or in [REUSE.toml](REUSE.toml). Find all licence texts in [LICENSES](LICENSES).

## Acknowledgements

ExaHyPE originated from the [Peano framework](https://github.com/peano-framework/peano)
(www.peano-framework.org), developed at the Technical University of Munich and Durham University. We
thank all Peano developers for this foundation. The parts derived from Peano remain subject to the
original Peano licence, see [NOTICE](NOTICE). Find everyone who contributed to ExaHyPE in
[AUTHORS.md](AUTHORS.md).

## Funding

ExaHyPE received funding from the European Union's Horizon 2020 research and innovation programme
under grant agreement No 671698 (ExaHyPE). Further development received funding from the ExCALIBUR
programme of the UK and from the European High Performance Computing Joint Undertaking (JU) under
grant agreement No 101093038 (ChEESE-2P).

<p>
  <img src="./documentation/branding/funding-logos.png" alt="Logos of the European Union, ExCALIBUR and ChEESE" height="90">
</p>

## Software Quality

ExaHyPE achieved the silver badge of Software Quality Assurance as a Service (SQAaaS).

<p>
  <a href="https://api.eu.badgr.io/public/assertions/uhyUShBWT1Wfd0Vx3EoMrQ" title="SQAaaS silver badge achieved"><img src="https://github.com/EOSC-synergy/SQAaaS/raw/master/badges/badges_150x116/badge_software_silver.png" alt="SQAaaS silver badge" height="116"></a>
</p>
