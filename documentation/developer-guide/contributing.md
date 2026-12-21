# Contributing

Check and submit your change to ExaHyPE. Read these pages while you write it:

- [General Conventions](general-conventions.md): Name, place and start your files.
- [C++ Conventions](cpp-conventions.md): Write the code of the libraries and the applications.
- [Python Conventions](python-conventions.md): Write the code generator and the scripts.
- [Jinja2 Conventions](jinja2-conventions.md): Write C++ in Jinja2 templates.
- [Text Conventions](text-conventions.md): Write documentation strings, comments and messages.
- [Logging and Assertions](logging-and-assertions.md): Log, assert and stop a run.
- [Unit Tests](unit-tests.md): Write and run the tests of your change.

## Formatting and Static Analysis

Run these scripts from the repository root before you open a pull request. Install the tools once with
`pip install -r requirements.txt`. Build directories, generated code and virtual environments are
skipped:

```bash
python3 -m postprocessing.apply_clang_format
python3 -m postprocessing.apply_black
python3 -m postprocessing.apply_clang_tidy --build-directory build
python3 -m postprocessing.check_conventions
python3 -m postprocessing.check_includes
python3 -m postprocessing.check_imports
python3 -m postprocessing.check_python_lint
python3 -m postprocessing.check_dead_code
```

| Script | Effect |
|---|---|
| `apply_clang_format` | Formats the C and C++ files with `.clang-format` |
| `apply_black` | Formats the Python files |
| `apply_clang_tidy` | Runs `.clang-tidy` on the translation units of the compilation database of a build and on their headers. Add `--fix` to apply the fixes |
| `check_conventions` | Checks names, layout, documentation strings and messages against the conventions of this guide. Pass folders or files to check a part of the repository |
| `check_includes` | Checks the include conventions and, with a compilation database, reports unused and indirect includes |
| `check_imports` | Checks the order of the Python imports, reports unused imports and imports every module in a fresh interpreter |
| `check_python_lint` | Reports syntax errors, undefined names, unused variables and strings that are filled in place without an f-string |
| `check_dead_code` | Reports unused functions, classes and variables |

Add `--check` to a formatting script to list the files that it would change. All scripts exit with
status 1 when they find something. After `pip install -e .`, you can also call them as commands, such
as `apply-clang-format`.

## Version Control

Find the repository at <https://github.com/ExaHyPE-Engine/ExaHyPE>. Start your change on a topic
branch or in a fork, and open a pull request into `main`. You cannot push to `main` directly.

### Branches

Give your branch a short lowercase name with dashes that describes the change, such as
`fix-point-source-sign` or `windows-ci`. Keep one topic per branch.

### Pull Requests

We squash every pull request into one commit on `main`. The commit gets your title, followed by the
number of the pull request:

```text
Fix zero particle acceleration in explicit Euler (#9)
```

Write the title as follows:

- Start with a verb in the imperative, such as "Fix", "Add", "Run", "Make" or "Replace".
- State what the change does in one line. For a fix, state what was wrong: "Fix point sources that
  lie on a cell face".
- Capitalise only the first word and proper names.
- End without a full stop, and leave out prefixes such as `fix:` and ticket numbers.

For a small change, the title is enough. Otherwise, write a description for a reader who does not know
your change:

- State what was wrong or missing, and what the code does now.
- Give the reason for the change when the title does not show it.
- List the fixes when the pull request contains several, one bullet per fix.
- For a change in performance, state what you measured: The case, the machine and the numbers.
- Write full sentences. A few are enough.

An example:

```text
Fix zero snapshots of a run that ends at time zero

When a simulation is run with an end time of 0, the output writers do not plot any snapshots. However,
it might be that someone just wants to print a snapshot of the initial conditions, and this would be
missed. This PR fixes this.
```

### Commits

Your commits disappear in the squash, but the reviewer still reads them. Write their messages like the
title of a pull request: One line, imperative, without a full stop.

### Continuous Integration

We run the static checks, the builds and the tests in `.github/workflows` for every pull request and
every push to `main`. Your pull request has to pass them.

### Large Files

Add scenario data, such as bathymetries and material models, as Git LFS files. To clone without
them, set `GIT_LFS_SKIP_SMUDGE=1`. Download the files of one application with
`git lfs pull --include="<path>"`.
