# General Conventions

Follow these conventions when you add a file or choose a name in ExaHyPE. To check and submit your
change, see [Contributing](contributing.md).

## Files and Namespaces

Put one class into one file and one namespace into one folder below `src`. Split the code of a
namespace over three kinds of files:

- Declare classes and functions in the header `.h`.
- Define them in the matching `.cpp`.
- Define inline functions and templates in the matching `.cpph`. Include it at the end of the header.

Give every folder a lowercase name. Separate its words with a dash or write them together, such as
`fv-static-amr` or `unittests`. Never use snake_case for a folder.

The name of a file depends on its kind. Check the upper and lower case with care: Windows and macOS
ignore a wrong letter, but the include or the import fails on Linux.

| Kind of File | Style | Example |
|---|---|---|
| C++ files, [templates](jinja2-conventions.md#name-a-template), CMake modules and notebooks | PascalCase | `FixedPointSum.h` |
| Python files | snake_case | `radial_advection.py` |
| Shell scripts, YAML files, pages, data files, images and videos | Lowercase with dashes | `build-image.sh` |

Standard files such as `README.md` keep their uppercase names. In the name of an image or a video, the
subject comes first, and the variant `light` or `dark` comes last, such as `exahype-logo-dark.png`.

Add every file without the executable bit (mode `100644`). Call a script through its interpreter,
such as `bash .github/scripts/retry.sh`.

Start every file with the licence header of the repository. Continue a `.h` with `#pragma once` and one
blank line, a `.cpp` with the include of its own header, and a `.cpph` or a CMake file with one blank
line. For Python, see [Python Conventions](python-conventions.md).

## Names

A name says what a variable or a function is. These rules apply to all code: Constants, template
arguments, parameters, local variables, members, functions, tests, templates and Python scripts. The
language decides only the upper and lower case and the underscores. `NodesPerAxis`, `nodesPerAxis` and
`nodes_per_axis` are the same name.

- Give one thing one name. Use that name in its definition, its callers, its tests and the
  documentation. Search the code for the thing before you choose a new name.
- Give one name one meaning. If two values differ, their names differ as well.
- Store the result of a getter under the name of the getter: `getNodesPerCell()` returns
  `nodesPerCell`. If you need two results at the same time, put the difference in front:
  `localNumberOfCells` and `globalNumberOfCells`.
- Use a plural alone, such as `cells`, for the objects themselves and never for their number. Only an
  amount of memory or time takes its unit as its name, such as `allocatedBytes`.
- Use the words of this table, so that one thing never has two names. The words in the last column are
  fine wherever they mean something else:

| You Describe | Write | Example | Instead of |
|---|---|---|---|
| A total | `numberOf` and the plural | `numberOfCells` | `cells`, `cellCount`, `num_cells` |
| A count per something | The plural, `Per` and the singular | `nodesPerAxis` | `numberOfNodesPerAxis` |
| All cells of a run with their levels | `grid` | `maxGridLevels` | `mesh` |
| One element of the grid | `cell` | `cellCentre` | `patch` |
| The finite volumes inside one cell | `patch` | `volumesPerPatch` | `cell` |
| The subcells of the limiter inside one DG cell | `subgrid` | `projectSubgridOntoFaces` | `patch` |
| The points and cells in a file | `mesh` | `meshCellsPerFace` | `grid` |
| The size of a DG cell or a finite volume, whichever the solver uses | `meshSize` | `minMeshSize` | `cellSize` for both |
| The unknowns and the auxiliary variables together | `numberOfData` | `numberOfData` | `numberOfVariables` |
| Numbers stored for a cell or a face | `Values` | `stateValuesPerCell` | `Elements`, `Cardinality` |
| Numbers stored for both sides of a face | `PerFace` | `stateValuesPerFace` | |
| Numbers stored for one side of a face | `PerHalfFace` | `stateValuesPerHalfFace` | `PerFace`, `PerHalf`, `PerFaceSide` |
| Pointers to one side of every face of a cell | `Halves` | `fluxHalves` | `faceFluxes` |
| The finite volumes along one axis of a patch | `volumesPerAxis` | `volumesPerAxis` | `patchSize` |
| A node of a DG cell or face | `node` | `nodesPerAxis` | `dofsPerAxis` |
| The nodes or the subcells along one axis, whichever a projection reads or writes | `DOFsPerAxis` | `InputDOFsPerAxis` | `nodesPerAxis` for both |
| The positions of the nodes along one axis, from 0 to 1 | `quadraturePoints` | `quadraturePoints` | `quadratureNodes` |
| The length of the domain, a cell, a face or a volume | `Size` | `domainSize`, `cellSize` | `Width`, `Extent` |
| A bound | `max` or `min` in front | `maxLevel` | `maximumLevel` |
| Any coordinate axis | `axis` | `cellSize(axis)` | `direction`, `dimension`, `d` |
| The axis perpendicular to a face | `normal` | `faceCentre(normal)` | `direction` |
| The integer position of a cell, a face or a vertex on its grid level | `lattice` | `cellLattice` | `latticeIndex` |
| A point in time | `timeStamp` | `maxTimeStamp` | `timestamp` |
| The time at which a run ends | `endTime` | `maxEndTime` | `terminalTime` |

The vectors and matrices of `tarch::la` keep the usual template arguments `Size`, `Rows` and `Cols`. In a
text, "adaptive mesh refinement" and "adaptive meshes" stay, because they are the usual terms of the field.

## Blank Lines

Separate two blocks of code with one blank line, and end every file with exactly one newline. Two blank
lines in a row are allowed only around the functions and classes of a Python module. For the rules of
one language, see [C++](cpp-conventions.md#blank-lines), [Python](python-conventions.md) and
[Jinja2](jinja2-conventions.md#write-optional-code).

The CI pipeline finds most violations. Check these places yourself when you write or review a change,
because our scripts skip them:

- Groups of C++ declarations, and declarations that span several lines
- Generated files
- Shell scripts, workflows, pages, notebooks and the templates of build files
