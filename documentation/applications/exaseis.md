# ExaSeis

ExaSeis simulates seismic wave propagation and earthquakes with dynamically adaptive discontinuous
Galerkin solvers. It targets the scattering of linear elastic waves in heterogeneous, isotropic and
anisotropic Earth models with complex free-surface topography, and it avoids a separate mesh
generation.

ExaSeis solves the elastic wave equation in curvilinear form. The computational coordinates
$(q, r, s) \in [0,1]^3$ map smoothly onto the physical coordinates $(x, y, z)$:

$$
(x(q, r, s), y(q, r, s), z(q, r, s)) \leftrightarrow (q(x, y, z), r(x, y, z), s(x, y, z)).
$$

The computational grid stays Cartesian, and the mapping fits the physical free surface, such as the
mountains of the Zugspitze scenario. On this grid, ExaSeis splits the spatial operator into
conservative fluxes and non-conservative products:

$$
\textbf{Flux}(\bar{Q}) := \sum_{\xi = q,r,s} H_\xi^{-1} \left( \textbf{e}_\xi(0)\left[\textbf{J}\sqrt{\xi_x^2 + \xi_y^2 + \xi_z^2}\,\textbf{FL}(\bar{Q}(t))\right]\Big|_{\xi=0} + \textbf{e}_\xi(1)\left[\textbf{J}\sqrt{\xi_x^2 + \xi_y^2 + \xi_z^2}\,\textbf{FR}(\bar{Q}(t))\right]\Big|_{\xi=1} \right).
$$

The antisymmetric split form gives provably stable discretisations on curvilinear meshes with
complex geometries and strongly varying material properties. ExaSeis replaces the Rusanov flux of
ExaHyPE by a physics-based numerical flux with the Jacobian and the metric terms of the mapping.
The flux then treats free surfaces and material interfaces correctly.

## Applications

| Folder | Content | Scenarios (`--scenario`) |
|---|---|---|
| `cartesian` | Elastic waves on a Cartesian grid | Always LOH.1 |
| `curvilinear` | Elastic waves on a curvilinear grid with topography | `LOH1`, `Zugspitze` |
| `pml` | The curvilinear solver with perfectly matched layers | `LOH1`, `Zugspitze` |
| `dynamic-rupture` | Earthquake sources on faults with friction laws | `TPV5`, `TPV6`, `TPV16`, `TPV26`, `TPV28`, `TPV29`, `TPV34`, `Husavik` |
| `pml-dynamic-rupture` | Dynamic rupture with perfectly matched layers | The scenarios of `dynamic-rupture` |

Find the scenario descriptions in `scenario` and the elastic and the dynamic rupture Riemann solvers
in `riemann-solvers`. Dynamic rupture places the faults through the curvilinear mapping and aligns
them with the cell faces. Its Riemann solvers model friction laws, cohesion and the build-up and
release of stress. Perfectly matched layers damp the outgoing waves in the outer region of the
domain and approximate the radiation into an unbounded Earth. Some scenarios read their material
data from Git LFS files. Download these files with `git lfs pull`.

## ExaSeis on a Cartesian Grid

Linear elastodynamics describes waves in elastic heterogeneous media through the velocities and the
stresses. The equations of motion read

$$
\frac{\partial}{\partial t}
\begin{pmatrix} \sigma \\ \rho v \end{pmatrix}
+ \begin{pmatrix} E(\lambda, \mu) & 0 \\ 0 & 0 \end{pmatrix} \cdot \nabla
\begin{pmatrix} v \\ \sigma \end{pmatrix}
+ \nabla \cdot \begin{pmatrix} 0 \\ \sigma \end{pmatrix}
= 0,
$$

with the mass density $\rho$, the velocity $v$, the stress tensor
$\sigma = (\sigma_{xx}, \sigma_{yy}, \sigma_{zz}, \sigma_{xy}, \sigma_{xz}, \sigma_{yz})$ and the
material matrix $E(\lambda, \mu)$ of the two Lamé parameters. These equations describe seismic
waves, such as those that earthquakes radiate.

Run the layer over halfspace benchmark LOH.1 of Day et al. with `cartesian.py`. LOH.1 is a reference
benchmark for seismic wave propagation codes. A hexahedral domain contains two materials stacked on
top of each other, and the upper one has a lower density and smaller wave speeds. A point source 2 km
below the surface at the centre of the domain sends waves through the material interface.

![The geometry of the LOH.1 benchmark](loh1-geometry.png)

```bash
cd applications/exaseis/cartesian
python3 cartesian.py --degrees-of-freedom 5 --grid-levels 3 --precision float
```

Select the Gauss-Lobatto nodes with `--lobatto` and switch the receivers off with `--no-use-tracers`.

## Reference

```bibtex
@article{Duru:2022:ExaSeis,
  title   = {A stable discontinuous Galerkin method for linear elastodynamics in 3D geometrically complex elastic solids using physics based numerical fluxes},
  journal = {Computer Methods in Applied Mechanics and Engineering},
  volume  = {389},
  pages   = {114386},
  year    = {2022},
  doi     = {10.1016/j.cma.2021.114386},
  author  = {Kenneth Duru and Leonhard Rannabauer and Alice-Agnes Gabriel and On Ki Angel Ling and Heiner Igel and Michael Bader},
}
```
