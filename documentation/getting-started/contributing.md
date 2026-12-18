# Contributing

Check, test and submit your change to ExaHyPE. For the rules of the code itself, see
[Conventions](conventions.md).

## Formatting and Static Analysis

Run these scripts before you open a pull request. Each one checks the source files below the
repository root and skips build directories, generated code and virtual environments. Install the
tools once with `pip install -r requirements.txt`. Then run the scripts from the repository root:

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
| `check_conventions` | Checks names, layout, documentation strings and messages against the [Conventions](conventions.md). Pass folders or files to check a part of the repository |
| `check_includes` | Checks the include conventions and, with a compilation database, reports unused and indirect includes |
| `check_imports` | Checks the order of the Python imports, reports unused imports and imports every module in a fresh interpreter |
| `check_python_lint` | Reports syntax errors, undefined names, unused variables and strings that are filled in place without an f-string |
| `check_dead_code` | Reports unused functions, classes and variables |

Add `--check` to a formatting script to list the files that it would change. A script exits with
status 1 when it reports a finding. After `pip install -e .`, you can also call each script as a
command, such as `apply-clang-format`.

## Version Control

Find the repository at <https://github.com/ExaHyPE-Engine/ExaHyPE>. Start your change on a topic
branch or in a fork, and open a pull request into `main`. The branch `main` accepts changes only
through pull requests.

### Branches

Give your branch a short lowercase name with dashes that describes the change, such as
`fix-point-source-sign` or `windows-ci`. Keep one topic per branch.

### Pull Requests

We squash every pull request into one commit on `main`. Its title becomes the title of that commit,
followed by the number of the pull request:

```text
Fix zero particle acceleration in explicit Euler (#9)
```

Write the title as follows:

- Start with a verb in the imperative, such as "Fix", "Add", "Run", "Make" or "Replace".
- State what the change does in one line. For a fix, state what was wrong: "Fix point sources that
  lie on a cell face".
- Capitalise only the first word and proper names.
- End without a full stop, and leave out prefixes such as `fix:` and ticket numbers.

Write the description for a reader who does not know your change:

- State what was wrong or missing, and what the code does now.
- Give the reason for the change when the title does not show it.
- List the fixes when the pull request contains several, one bullet per fix.
- For a change in performance, state what you measured: The case, the machine and the numbers.
- Write full sentences. A few are enough.

An example:

```text
Fix zero snapshots of a run that ends at time zero

A run with an end time of 0 finished with zero snapshots. The run now writes one snapshot of the
initial condition. You can check an initial condition this way before you start a long run.
```

### Commits

The commits of your branch disappear in the squash. Write their messages like the title of a pull
request all the same: One line, imperative, without a full stop. This keeps the history of your
branch readable for the reviewer.

### Continuous Integration

Every pull request and every push to `main` runs the pipeline in `.github/workflows`: The static
checks, the builds and the tests. Your pull request has to pass it.

### Large Files

Add scenario data, such as bathymetries and material models, as Git LFS files. To clone without
them, set `GIT_LFS_SKIP_SMUDGE=1`. Download the files of one application with
`git lfs pull --include="<path>"`.

## Unit Tests

Put the unit tests of a file into `src/unittests`, in the same folder as the file has below `src`.
The tests of `src/tarch/la/Scalar.h` are in `src/unittests/tarch/la/ScalarTest.cpp`. A test file is
one `.cpp` file without a header. Configure with `-DBUILD_TESTING=ON` to build the tests. You get one
executable per build mode and dimension, such as `UnitTestsRelease2D`.

### Writing a Unit Test

Include the code under test and `tarch/testing/UnitTest.h`. Write one unit test for every property
that you check:

```cpp
UNIT_TEST("The power of a scalar raises its base to the exponent") {
  GIVEN("The base four and the exponent one half") {
    constexpr double Base     = 4.0;
    constexpr double Exponent = 0.5;

    WHEN("The power is taken") {
      const double power = tarch::la::pow(Base, Exponent);

      THEN("The power is two") {
        VALIDATE_NUMERICAL_EQUALS(power, 2.0);
      }
    }
  }
}
```

- Define the inputs in a `GIVEN` block.
- Perform the action in a `WHEN` block and store its results.
- Check the results in a `THEN` block.
- Continue a sequence of actions and checks with `AND_WHEN` and `AND_THEN`.

Write every description as a sentence with a capital first letter. The report prints it after
"Given:", "When:" and "Then:". Test only the public interface of the code.

The body of a unit test runs once for every innermost block. A run enters at most one block per
nesting level. Every innermost block therefore starts from the state that its enclosing blocks set
up, and sibling blocks never see each other's changes.

Check results with four macros:

| Macro | Fails when |
|---|---|
| `VALIDATE(condition, ...)` | The condition is false |
| `VALIDATE_EQUALS(actual, expected, ...)` | `actual == expected` is false. Two integers compare by value whatever their signedness. |
| `VALIDATE_NUMERICAL_EQUALS(actual, expected, ...)` | The values differ by more than `tarch::testing::NumericalTolerance` |
| `VALIDATE_NUMERICAL_BUFFERS_EQUALS(actual, expected, ...)` | The buffers differ in size or an entry differs by more than `tarch::testing::MaxUnitsInTheLastPlace` units in the last place of the largest magnitude of expected |

A failed check records the open blocks, the file, the line, the statement and the values of its
operands. It also prints every further argument with its value. Then it returns from the enclosing
function:

- In the body of a unit test, this return ends the run.
- In a helper function, the caller continues after the return.

You can use the checks in helper functions, lambdas, tasks and parallel loops. The macros evaluate
every operand once. If a unit test throws an exception, the runner reports it as a failure of that
unit test.

The executable runs every test inside one OpenMP parallel region. To spread the work of a test, use
`tarch::accelerator::parallelFor` or tasks inside this region.

Every rank runs every unit test, and the ranks agree on the blocks of the next run. Two rules follow
for tests with MPI:

- Never put a block inside a branch that depends on the rank.
- Call collectives in the `GIVEN` and `WHEN` blocks, and check the results in the `THEN` blocks after
  them. A check that leaves a run on one rank before a collective blocks the other ranks in that
  collective.

### Running the Tests

Run all tests with `make test` or `ctest`. There is one entry per build mode, dimension, library and
rank layout, for example `UnitTestsRelease2D-peano4-3Ranks`. Run the entries of one layer with
`ctest -R exahype2`. The executable itself takes three options:

| Option | Effect |
|---|---|
| `--filter pattern` | Runs the unit tests whose name matches the pattern. A `*` matches any text and a `?` one character. The name of a unit test is the path of its file below `src/unittests` without the extension, a slash and its description. Several filters add up. |
| `--list` | Lists the names of the selected unit tests without running them |
| `--junit file` | Writes a JUnit report |

Rank 0 prints the report:

- One line per test file with its number of unit tests, checks and run time.
- The failures of all ranks, with the ranks that report them and the open blocks.
- The unit tests without a check, if their file contains checks elsewhere.
- A summary.

### Test Conventions

- Call the public functions that an application calls.
- Describe a grid through `peano4::sfc::ActiveCurve::SubdivisionFactor`. Your change also has to pass
  the tests of a build with `-DPEANO_WITH_SPACE_FILLING_CURVE=Hilbert`.
- Compare host and device results with `VALIDATE_NUMERICAL_BUFFERS_EQUALS`.
