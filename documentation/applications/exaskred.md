# ExaSkred

Simulate natural hazards with ExaSkred: Tsunamis, meteotsunamis and the waves of landslides. The
name follows the Norwegian word *jordskred* for landslide. ExaSkred is developed in the European
Centre of Excellence ChEESE-2P.

## Structure

Every ExaSkred application builds on one model and adds its own physics to it. Read the layers from
the three kinds of applications at the top down to the engine:

::::{grid} 1 3 3 3
:gutter: 2

:::{grid-item-card} Tsunami
Tōhoku 2011 and Chile 2010.
:::

:::{grid-item-card} Meteotsunami
Gulf of Mexico. Adds the atmospheric forcing.
:::

:::{grid-item-card} Landslide Tsunami
Tafjord 1934. Adds the granular slide layer.
:::

:::{grid-item-card} Shallow-Water Equations
:columns: 12

The model of every application.
:::

:::{grid-item-card} Well-Balanced Riemann Solvers
:columns: 12

A Rusanov solver on the ADER-DG faces and an augmented-state solver in the limited cells.
:::

:::{grid-item-card} ExaHyPE
:columns: 12

ADER-DG, subcell limiting, adaptive meshes, MPI, OpenMP and GPUs.
:::
::::

- **Equations:** The depth-averaged shallow-water equations. The bathymetry is an unknown that
  stays constant in time.
- **Scheme:** ADER-DG with a posteriori limiting. The finite-volume scheme of a limited cell uses
  an augmented-state Riemann solver.
- **Properties:** The scheme preserves the lake at rest, keeps the water depth non-negative and
  floods dry land.
- **Atmospheric forcing:** A meteotsunami adds pressure, friction and rotation to the water.
- **Granular slide layer:** A landslide tsunami adds a second layer below the water. Slide and
  water are unknowns of one PDE system.

## Folders

You find the applications in `applications/exaskred`. Each subfolder contains the scripts, the
PDE terms, the runtime parameters and the data of its scenarios:

| Folder | Scenarios |
|---|---|
| `tsunami` | Tsunamis from a prescribed initial disturbance, and benchmarks: `artificial`, `chile`, `oscillating-lake`, `solitary-wave`, `three-mounds-channel`, `tohoku` |
| `meteotsunami` | Long waves that the atmosphere forces: `gulf-of-mexico`, `r1` |
| `landslide` | A granular slide on its own: `tafjord` |
| `coupled` | A slide and the tsunami that it generates: `impulse-wave`, `tafjord` |

The folder itself contains the code that more than one application uses:

| Files | Content |
|---|---|
| `ShallowWater` | Flux, non-conservative product and eigenvalues of the shallow-water equations |
| `WellBalancedRusanov`, `AugmentedState` | The Riemann solvers of the ADER-DG faces and of the limited cells |
| `Limiting` | The tests that send a cell to the limiter |
| `Forcing`, `AlbersEqualArea` | Bottom friction and rotation of the Earth, and the map projection of the meteotsunami scenarios |
| `Landslide`, `LandslideLimiting`, `Coupled` | The slide layer, its limiter tests and its coupling to the water |

The bathymetry, displacement and topography files are Git LFS files. Download them with
`git lfs pull`.

For results of the coupled model, see [Tafjord 1934: A Landslide and Its Tsunami](../showcases/tafjord.md).
