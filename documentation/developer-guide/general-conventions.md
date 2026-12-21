# General Conventions

Follow these conventions when you add a file to ExaHyPE. Run
`python3 -m postprocessing.check_conventions` to find violations.
To submit your change, see [Contributing](contributing.md).

## Files and Namespaces

Put one class into one file and one namespace into one folder below `src`. Split the code of a
namespace over three kinds of files:

- Declare classes and functions in the header `.h`.
- Define them in the matching `.cpp`.
- Define inline functions and templates in the matching `.cpph`. Include it at the end of the header.

Give every folder a lowercase name. Separate its words with a dash or write them together, such as
`fv-static-amr` or `unittests`. Never use snake_case for a folder.

Name images and videos in the same way, such as `exahype-logo-dark.png`: The subject comes first, and
the variant `light` or `dark` comes last.

Add every file without the executable bit (mode `100644`). Call a script through its interpreter,
such as `bash .github/scripts/retry.sh`.

Start every file with the licence header of the repository. Continue a `.h` with `#pragma once` and one
blank line, a `.cpp` with the include of its own header and a `.cpph` with one blank line.
