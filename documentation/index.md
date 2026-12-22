---
hide-toc: true
---

# ExaHyPE

```{raw} html
<div class="landing-banner" role="button" tabindex="0" aria-label="Play or pause the ExaHyPE animation">
  <video class="only-light" muted loop playsinline preload="none" poster="_static/logo/exahype-logo-light.jpg">
    <source src="_static/logo/exahype-logo-light.mp4" type="video/mp4">
  </video>
  <video class="only-dark" muted loop playsinline preload="none" poster="_static/logo/exahype-logo-dark.jpg">
    <source src="_static/logo/exahype-logo-dark.mp4" type="video/mp4">
  </video>
</div>
```

```{rst-class} landing-lead
```

An open-source engine for adaptive, high-order simulations of hyperbolic PDEs on CPUs and GPUs

```{raw} html
<p class="landing-actions">
  <a class="landing-button landing-button-primary" href="getting-started/installation.html">Get Started</a>
  <a class="landing-button" href="https://github.com/ExaHyPE-Engine/ExaHyPE">Source Code on GitHub</a>
</p>
```

ExaHyPE is an open-source engine for solving hyperbolic partial differential equations with
high-order methods on dynamically adaptive meshes. You describe your model in a short Python script
and get optimised C++ code that runs on anything from a laptop to a GPU supercomputer.

ExaHyPE solves systems of the form

$$
\frac{\partial Q}{\partial t} + \nabla \cdot F(Q, \nabla Q) + B(Q) \cdot \nabla Q = S(Q) + \sum_{i=1}^{n_{ps}} \delta_i
$$

::::{grid} 1 2 2 2
:gutter: 3
:class-container: landing-features

:::{grid-item-card} High-Order Solvers
ADER-DG, Runge-Kutta DG and finite-volume schemes with a posteriori subcell limiting.
:::

:::{grid-item-card} Adaptive Meshes
Dynamic adaptive mesh refinement on a spacetree that follows the solution.
:::

:::{grid-item-card} Parallel Computing
MPI and OpenMP, with load balancing along a space-filling curve.
:::

:::{grid-item-card} GPUs of Three Vendors
One application code for NVIDIA, AMD and Intel GPUs through CUDA, HIP, SYCL, Kokkos, AdaptiveCpp
and OpenMP target offloading.
:::
::::

## Where to Start

::::{grid} 1 3 3 3
:gutter: 3

:::{grid-item-card} Installation
:link: getting-started/installation
:link-type: doc

Build ExaHyPE from source.
:::

:::{grid-item-card} First Simulation
:link: getting-started/first-simulation
:link-type: doc

Generate, build and run your first example.
:::

:::{grid-item-card} Running the Tutorials
:link: tutorials/setup
:link-type: doc

Learn the solvers step by step in Jupyter notebooks.
:::
::::

```{raw} html
<div class="landing-showcases">
  <a class="landing-showcase" href="showcases/loh1.html">
    <img class="only-light" src="_static/loh1/loh1-card-light.jpg" alt="Seismic waves of the LOH.1 benchmark in a block of layered ground">
    <img class="only-dark" src="_static/loh1/loh1-card-dark.jpg" alt="Seismic waves of the LOH.1 benchmark in a block of layered ground">
    <span class="landing-showcase-text">
      <span class="landing-showcase-label">Showcase</span>
      <span class="landing-showcase-title">Seismic Waves</span>
      <span class="landing-showcase-body">Seismic waves from a point source in layered ground (LOH.1 benchmark), scaled across four HPC systems.</span>
    </span>
  </a>
  <a class="landing-showcase" href="showcases/tafjord.html">
    <img src="_static/tafjord/tafjord-card.jpg" alt="Free-surface elevation of the tsunami in the Tafjord">
    <span class="landing-showcase-text">
      <span class="landing-showcase-label">Showcase</span>
      <span class="landing-showcase-title">Landslide and Tsunami</span>
      <span class="landing-showcase-body">The 1934 Tafjord landslide and the tsunami it triggered, in one coupled simulation.</span>
    </span>
  </a>
</div>
```

```{toctree}
:caption: Showcases and Results
:maxdepth: 1
:hidden:

showcases/loh1
showcases/tafjord
```

```{toctree}
:caption: Getting Started
:maxdepth: 1
:hidden:

getting-started/installation
getting-started/first-simulation
getting-started/containers
getting-started/troubleshooting
```

```{toctree}
:caption: Tutorials
:maxdepth: 1
:hidden:

tutorials/setup
tutorials/01-acoustic/AcousticWaves
tutorials/02-shallow-water/ShallowWater
tutorials/03-euler/Euler
tutorials/04-limiting/EulerShock
tutorials/05-elastic/ElasticWaves
```

```{toctree}
:caption: User Guide
:maxdepth: 1
:hidden:

user-guide/project
user-guide/pde-terms
user-guide/boundary-conditions
user-guide/running
user-guide/time-stepping
user-guide/finite-volumes
user-guide/ader-dg
user-guide/rk-dg
user-guide/limiting
user-guide/mesh-refinement
user-guide/curvilinear-grids
user-guide/tracers
user-guide/coupling
user-guide/performance
user-guide/own-solver
```

```{toctree}
:caption: Applications
:maxdepth: 1
:hidden:

applications/exaseis
applications/exagrype
applications/exaskred
```

```{toctree}
:caption: Machines
:maxdepth: 1
:hidden:

machines/beast
machines/leonardo
machines/lumi
machines/supermuc
```

```{toctree}
:caption: Developer Guide
:maxdepth: 1
:hidden:

developer-guide/contributing
developer-guide/general-conventions
developer-guide/cpp-conventions
developer-guide/python-conventions
developer-guide/jinja2-conventions
developer-guide/text-conventions
developer-guide/logging-and-assertions
developer-guide/unit-tests
```

```{toctree}
:caption: Reference
:maxdepth: 1
:hidden:

reference/cpp-api
reference/python-api
```

## Funding

ExaHyPE received funding from the European Union's Horizon 2020 research and innovation programme
under grant agreement No 671698 (ExaHyPE). Further development received funding from the ExCALIBUR
programme of the UK and from the European High Performance Computing Joint Undertaking (JU) under
grant agreement No 101093038 (ChEESE-2P).

```{image} branding/funding-logos.png
:alt: Logos of the European Union, ExCALIBUR and ChEESE
:width: 420px
```
