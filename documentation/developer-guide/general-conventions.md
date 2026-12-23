# General Conventions

Follow these conventions when you add a file to ExaHyPE. To check and submit your change, see
[Contributing](contributing.md).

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
