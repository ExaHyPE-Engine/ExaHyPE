# Unit Tests

Put the unit tests of a file into `src/unittests`, in the same folder as the file has below `src`.
The tests of `src/tarch/la/Scalar.h` are in `src/unittests/tarch/la/ScalarTest.cpp`. A test file is
one `.cpp` file without a header. Configure with `-DBUILD_TESTING=ON` to build the tests. You get one
executable per build mode and dimension, such as `UnitTestsRelease2D`.

## Writing a Unit Test

Include the code under test and `tarch/testing/UnitTest.h`. Write one unit test for every property
that you check:

```cpp
UNIT_TEST("The power with the exponent one half is the square root of the base") {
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

The report prints the descriptions after "Given:", "When:" and "Then:". For their wording, see
[Text Conventions](text-conventions.md#messages).

The test starts from the top again for every innermost block, so blocks next to each other never
affect each other.

Check results with four macros:

| Macro | Fails when |
|---|---|
| `VALIDATE(condition, ...)` | The condition is false |
| `VALIDATE_EQUALS(actual, expected, ...)` | `actual == expected` is false. Two integers compare by value whatever their signedness |
| `VALIDATE_NUMERICAL_EQUALS(actual, expected, ...)` | The values differ by more than `tarch::testing::NumericalTolerance` |
| `VALIDATE_NUMERICAL_BUFFERS_EQUALS(actual, expected, ...)` | The buffers differ in size or an entry differs by more than `tarch::testing::MaxUnitsInTheLastPlace` units in the last place of the largest magnitude of expected |

When a check fails, you see the open blocks, the file, the line, the statement and all values. It then
returns from the function it is in:

- In the body of a unit test, this return ends the run.
- In a helper function, the caller continues after the return.

You can use the checks in helper functions, lambdas, tasks and parallel loops. The macros evaluate
every operand once. Exceptions count as failures too.

Your test already runs inside an OpenMP parallel region. To spread its work, use
`tarch::accelerator::parallelFor` or tasks.

All ranks run every unit test and go through the same blocks together. For tests with MPI, this means:

- Never put a block inside a branch that depends on the rank.
- Call collectives in the `GIVEN` and `WHEN` blocks, and check the results in the `THEN` blocks after
  them. Otherwise, one rank fails a check and leaves, and the others hang in the collective.

## Running the Tests

Run all tests with `make test` or `ctest`. You get one entry per build mode, dimension, library and
rank layout, for example `UnitTestsRelease2D-peano4-3Ranks`. Run the entries of one layer with
`ctest -R exahype2`. The executable itself takes three options:

| Option | Effect |
|---|---|
| `--filter pattern` | Runs the unit tests whose name matches the pattern. A `*` matches any text and a `?` one character. The name of a unit test is the path of its file below `src/unittests` without the extension, a slash and its description. Several filters add up |
| `--list` | Lists the names of the selected unit tests without running them |
| `--junit file` | Writes a JUnit report |

Rank 0 prints the report:

- One line per test file with its number of unit tests, checks and run time.
- The failures of all ranks, with the ranks that report them and the open blocks.
- The unit tests without a check, if their file contains checks elsewhere.
- A summary.

## Test Conventions

- Test only the public interface of the code: Call the public functions that an application calls.
- Write the inputs of a test as `constexpr` and the results of the code under test as `const`.
- Put a `static_assert` at the top of the test file, outside of the unit tests. Use it for facts about a
  type, such as its size, its layout or whether it is trivially copyable.
- Check everything that the code computes with the four macros, also the result of a `constexpr`
  function. A `static_assert` never runs the code that an application runs.
- Describe a grid through `peano4::sfc::ActiveCurve::SubdivisionFactor`. Your change also has to pass
  the tests of a build with `-DPEANO_WITH_SPACE_FILLING_CURVE=Hilbert`.
- Compare host and device results with `VALIDATE_NUMERICAL_BUFFERS_EQUALS`.
- Write files into the folder that `tarch::testing::getWritableTestDirectory` returns and delete them
  in the same test. Start the name of a file or an output folder with the name of the test file and add
  what it contains, such as `HDF5FileWriterTestParticles`. For a `SolverTest.cpp`, put the solver family
  in front, such as `FVSolverTestFaces`. If every rank writes its own file, append `-rank-` and the rank.
  Otherwise, the ranks overwrite each other's files.
