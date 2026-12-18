# LOH.1: Seismic Waves in Layered Ground

The layer over halfspace benchmark LOH.1 of Day et al. is a reference test for codes of seismic
wave propagation. A point source 2 km below the surface sends seismic waves through a soft layer of
1 km on top of stiffer rock. The waves reflect at the free surface and at the material interface.
The block of ground is 9 km wide and 9 km deep. [ExaSeis](../applications/exaseis) solves the
equations of linear elasticity for this setup.

```{raw} html
<figure class="showcase-video only-light">
  <video controls preload="none" playsinline poster="../_static/loh1/loh1-light.jpg" width="720">
    <source src="../_static/loh1/loh1-light.mp4" type="video/mp4">
  </video>
</figure>
<figure class="showcase-video only-dark">
  <video controls preload="none" playsinline poster="../_static/loh1/loh1-dark.jpg" width="720">
    <source src="../_static/loh1/loh1-dark.mp4" type="video/mp4">
  </video>
</figure>
```

In the video, you see the speed of the ground in colour. The surface rises and falls with the ground
motion, exaggerated. The block is cut open to show the waves inside. The wave fronts glow in the
open corner. The run used ExaHyPE on one GPU, with finer cells around the source.

The scaling runs solve LOH.1 with ADER-DG of order 7 in double precision on a small grid of $81^3$
cells and a large grid of $243^3$ cells. The problem stays fixed while the number of nodes grows. In every
plot, the left panel shows the simulation throughput compared with ideal scaling (dashed). The right
panel shows the parallel efficiency.

## CPUs: SuperMUC-NG Phase 1

Two Intel Xeon Skylake processors with 48 cores per node, without a GPU backend.

```{figure} ../results/loh1/loh1-scaling-supermuc-ng-phase1-light.png
:name: fig-loh1-scaling-supermuc-ng-phase1
:alt: Strong scaling and parallel efficiency of LOH.1 on SuperMUC-NG Phase 1
:width: 100%
:figclass: only-light

LOH.1 on SuperMUC-NG Phase 1.
```

```{figure} ../results/loh1/loh1-scaling-supermuc-ng-phase1-dark.png
:alt: Strong scaling and parallel efficiency of LOH.1 on SuperMUC-NG Phase 1
:width: 100%
:figclass: only-dark

LOH.1 on SuperMUC-NG Phase 1.
```

## AMD GPUs: LUMI

Four AMD Instinct MI250X per node with the native HIP backend. The system shows them as eight GPUs.

```{figure} ../results/loh1/loh1-scaling-lumi-g-light.png
:name: fig-loh1-scaling-lumi-g
:alt: Strong scaling and parallel efficiency of LOH.1 on LUMI-G
:width: 100%
:figclass: only-light

LOH.1 on LUMI-G with the native HIP backend.
```

```{figure} ../results/loh1/loh1-scaling-lumi-g-dark.png
:alt: Strong scaling and parallel efficiency of LOH.1 on LUMI-G
:width: 100%
:figclass: only-dark

LOH.1 on LUMI-G with the native HIP backend.
```

## Intel GPUs: SuperMUC-NG Phase 2

Four Intel Data Center GPU Max 1550 per node with the native SYCL backend. The system shows them as
eight GPUs.

```{figure} ../results/loh1/loh1-scaling-supermuc-ng-phase2-light.png
:name: fig-loh1-scaling-supermuc-ng-phase2
:alt: Strong scaling and parallel efficiency of LOH.1 on SuperMUC-NG Phase 2
:width: 100%
:figclass: only-light

LOH.1 on SuperMUC-NG Phase 2 with the native SYCL backend.
```

```{figure} ../results/loh1/loh1-scaling-supermuc-ng-phase2-dark.png
:alt: Strong scaling and parallel efficiency of LOH.1 on SuperMUC-NG Phase 2
:width: 100%
:figclass: only-dark

LOH.1 on SuperMUC-NG Phase 2 with the native SYCL backend.
```

## NVIDIA GPUs: Leonardo

Four NVIDIA A100 per node, with the native CUDA backend.

```{figure} ../results/loh1/loh1-scaling-leonardo-light.png
:name: fig-loh1-scaling-leonardo
:alt: Strong scaling and parallel efficiency of LOH.1 on Leonardo
:width: 100%
:figclass: only-light

LOH.1 on Leonardo with the native CUDA backend.
```

```{figure} ../results/loh1/loh1-scaling-leonardo-dark.png
:alt: Strong scaling and parallel efficiency of LOH.1 on Leonardo
:width: 100%
:figclass: only-dark

LOH.1 on Leonardo with the native CUDA backend.
```
