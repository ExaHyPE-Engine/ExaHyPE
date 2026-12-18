# Conventions

Follow these conventions when you write code for ExaHyPE. Run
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

## C++

### Names

- Use PascalCase for types and for the values of an `enum class`. Use camelCase for functions,
  methods and local variables. Start private and protected members with an underscore. Start a
  `constexpr` variable with an uppercase letter. Never use snake_case.
- Keep acronyms uppercase, as in `getCFLFactor()`. Separate two adjacent acronyms with a descriptive
  word. Write `Id`, never `ID`.
- Start getters with `get` and setters with `set`. Keep a suffix that states a relation, as in
  `getGlobalSumOf()`.
- State the relation of the nouns in a name: `facesOfCell`, not `cellFaces`. Call a file or a class
  after the solver quantity or mesh object it serves, such as a wave speed or a level jump. Do not
  call it after its mechanism.
- Give one thing one name. Use that name in its definition, its callers, its tests and the
  documentation.
- Give every formal parameter a name, also in declarations, lambdas, function-pointer types and
  template parameter lists.
- Write dimensions as `2D` and `3D` in prose, identifiers and targets, as in `ExaHyPERelease3D`.

### Layout

- Format every file with the repository's `.clang-format`. It indents with two spaces and ends a
  line at 120 characters. Use the clang-format version that `requirements.txt` pins:
  `pip install -r requirements.txt` installs it into your virtual environment.
- Put every body of an `if`, an `else` and a loop in braces. Open the brace on the line of the
  statement. Put a space after `if`, `for`, `while` and `switch`.
- Write `not`, `and` and `or` in place of `!`, `&&` and `||`, also in preprocessor lines.
- End a file with one newline. Indent with spaces, and end a line without trailing white space.
  Separate two lines by at most one blank line. Start the code directly after an opening brace and
  end it directly before a closing one, also in a namespace.
- Group consecutive one-line declarations of trivial functions, such as getters, `init()` or
  defaulted constructors, without blank lines. Separate two groups with one blank line. Set a
  declaration whose parameters span several lines apart with a blank line above and below.
- Write the same construct in the same way in every file: Same name, same layout, same comment.

### Namespaces, Files and Includes

- Write every name with its full namespace, as `exahype2::runner::BlockIndent`, also inside
  `exahype2::runner`. Use a leading `::` only where an enclosing namespace hides the name.
- Join nested namespaces, as `namespace peano4::grid`.
- Use `using` only for a type alias. Avoid `using namespace` and namespaces called `internal` or
  `detail`. Put the helpers of one translation unit into an anonymous namespace of its `.cpp`.
- Declare a class inside its namespace block in the header. Define it outside the block with its
  full name, as `struct peano4::grid::GridControlEvent {`. Treat free functions in the same way. In a
  `.cpp`, open only an anonymous namespace block.
- Declare an inline function in the `.h` and define it in the matching `.cpph`. Mark both with
  `INLINE_METHOD`, and with `GPU_CALLABLE_METHOD` when a kernel calls the function. A function that
  launches `parallelFor` or `parallelReduce` is such a function.
- Create a `.cpp` only when it defines something.
- Start an include path at `src`, and never use `../`. Only a `.cpp` includes its own header without
  a path.
- Include what a file uses and nothing more. Take the standard headers from `StdAfx.h`. Keep a
  third-party header in the `.cpp` or `.cpph` that uses it. Include a header that only the `.cpph`
  needs in the `.cpph`.
- Forward-declare a type in a `.h` that uses it only through a pointer or a reference.

### Classes

- List `public`, `protected` and `private` once each and in this order.
- Mark a leaf class `final`. Mark an override `override` or `override final`, and never `virtual` as
  well.
- Keep the constructors, assignments and the destructor in one block.
- Write a default constructor as `= default`. `T t{};` then zeroes the padding of an object that
  travels over MPI as raw bytes.
- Give every data member its default value once, as a brace initialiser at its declaration. In the
  initialiser list of a constructor, set only the members that depend on its arguments.
- Getters and setters may be public. Make a helper function that does algorithmic work private, or
  protected when a derived class calls it.
- Never change the access level of a function for a device compiler limit or a unit test. Change the
  design of the code.

### Values and Types

- Write `const` wherever it has an effect: On locals, on both sides of references and pointers, on
  methods and on the by-value parameters of a definition. Leave it out in a declaration.
- Write `constexpr`, `consteval` or `constinit` wherever a value is known at compile time.
- Make a `constexpr` local of array or class type `static constexpr`. Examples are `double Weights[]`,
  a `std::array` and a `tarch::la::Vector`. The program then builds it once at compile time, where a
  plain `constexpr` local is built on every call, and Clang 22 OpenMP offload reads it from the
  correct address space. Keep scalars and constants at namespace scope plain `constexpr`.
- C++20 forbids `static` inside a `constexpr` or `consteval` function. Write `/*static*/ constexpr`
  there. The comment markers go once ExaHyPE moves to C++23.
- Use `auto` where the initialiser shows the type. Keep the explicit type for MPI handles such as
  `MPI_Comm` and `MPI_Request`, since MPICH defines them as integers.
- Use C++20 and efficient data structures. Look a value up once. Allocate only arrays that some code
  reads.
- Keep a polling or traversal path lock-free with atomic flags. If a lock has to stay on a hot path,
  add a comment that says why.
- Design an algorithm that covers its edge cases by construction, without a cascade of special
  cases. Cover the edge cases in the unit tests.

### Failures and Assertions

- Call `tarch::terminateWithError()` from `tarch/Termination.h` on an unrecoverable failure, in place
  of a C++ exception.
- Check every precondition, invariant and postcondition with `ASSERTION` from `tarch/Assertions.h`:
  Index ranges, matching sizes, caller states and finite or non-negative values.
- Run every test and every application in an `Asserts` build. All of them have to pass.

### Layers, Backends and Solver Families

- Let the layers depend only downwards: `tarch`, then `peano4`, then `exahype2`. Never mention a
  higher layer in a lower one, neither in code nor in a comment, an assertion message, a log string
  or a template. Keep `tarch` and `peano4` free of solver and PDE words, such as flux, solver,
  Riemann or time step.
- Never distinguish CPU from GPU builds in an application. Keep it free of `COMPILE_IF_ON_DEVICE`,
  `COMPILE_IF_ON_HOST`, `DEVICE_VARIABLE` and every other switch on the backend. The code generator
  and the library move every value that a kernel reads to the device.
- Keep the code of one GPU backend in its folder below `tarch/accelerator`, together with every
  workaround and macro for that backend.
- Pass the generated solver type and the precisions to a solver family as template arguments. Read
  every other constant from the generated class.
- Write the kernels of one phase as one class template with the name of the phase, such as
  `Predictor` or `FiniteVolumeScheme`, with public static entry points and private static steps.
  Declare only the loop functors in a `Kernels.h`.
- With a GPU backend, copy solution data from the device only for file output.

### C++ in Python Strings and Jinja2 Templates

Apply every rule above to C++ in a Python string or a Jinja2 template as well.

- Write the C++ of the code generator in the Jinja2 templates of `api/exahype2`. Pass numbers,
  names, type names and flags from Python to a template, and never a C++ statement.
  `api/exahype2/pde_terms.py` is the one exception: One table row renders the declaration, the
  definition and the stub of a PDE term.
- Give a template the name of the C++ file it writes, followed by `.jinja2`, such as
  `DynamicRuptureParameters.h.jinja2`. The name follows the C++ rules, wherever the template is.
- Start a template like the file it writes: The licence header, then `#pragma once`, the own include
  or a blank line. Put a Jinja2 `macro` or `set` directly before its first use.
- Insert a block at the indentation of its surrounding code, as `{{X | indent(N)}}`. Put an optional
  block inside `{%- if X %}`.
- Keep the blank-line rules in the generated code. Where the two conflict, the readability of the
  template comes first.

## Python

Follow [PEP 8](https://peps.python.org/pep-0008/): Modules and functions in lowercase with
underscores, classes in CamelCase.

- Start every file with the licence header and continue directly below it, without a blank line:
  With the module docstring if the file has one, otherwise with the first import or statement.
  Leave one blank line after the docstring. Keep two blank lines only where a function or a class
  follows the header.
- Give the scripts of examples and applications snake_case names, such as `free_stream.py`, also
  when they build a C++ class of another name.
- In a tool of `postprocessing`, call the entry point `main` and return its argument parser from
  `build_parser`. In the script of an example or an application, read the options in
  `parse_arguments`.
- Use an f-string for a string that is filled where it is written. Use `str.format` for a template
  that is defined elsewhere, and `%s` only for logging arguments.
- Raise the exception class that describes the failure, such as `ValueError` or `FileNotFoundError`,
  and never the general class `Exception`.

## Dimension-Generic Loops

Write code that runs in 2D and 3D alike. ExaHyPE builds every core library for both, and the
preprocessor macro `DIMENSIONS` is 2 or 3 in the respective build. Use the loops of `peano4/Loop.h`
in place of nested `for` loops:

```cpp
peano4::dForEach(20, [&](const tarch::la::Vector<DIMENSIONS, int>& k) {
  // k is the d-dimensional index of the current entry of the 20^d patch.
  const tarch::la::Vector<DIMENSIONS, double> somePosition =
    offset + tarch::la::convertScalar<double>(k) * h;
  [...]
});
```

| Function | Use it to |
|---|---|
| `peano4::dForEach` | Visit every index of a d-dimensional range. It also takes a vector of per-axis ranges. |
| `peano4::dForEachCorner` | Visit the 2^d corners of a cube together with their linearised index |
| `peano4::dLinearised()` | Convert a d-dimensional index into one integer |
| `peano4::dDelinearised()` | Convert the integer back |
| `peano4::dLinearisedExclusive()`, `peano4::dDelinearisedExclusive()` | Do the same for the indices of a face. These indices skip one dimension. |

The two loops are `constexpr` functions and run where their caller runs. Pass a host lambda in host
code and a device lambda in a kernel.

## Compiler Settings

Keep compiler switches out of the code. Put the settings of compilers and platforms into these files:

| Place | Content |
|---|---|
| The CMake modules in `cmake` | Compiler and linker flags |
| `tarch/CompilerSpecificSettings.h` | Macros for the differences between compilers |
| `tarch/CompilerSpecificSettings.cpp` | Checks of the compiler, the standard library and the platform |
| `tarch/accelerator/CompileTarget.h` | Attributes that a GPU backend needs, such as `GPU_CALLABLE_METHOD` |

### Header `tarch/CompilerSpecificSettings.h`

Use the macros of this header where compilers differ. The header derives them from the predefined
macros of the compiler, such as `__GNUC__`, `__clang__`, `__INTEL_LLVM_COMPILER` or `__NVCOMPILER`:

| Macro | Effect |
|---|---|
| `INLINE_METHOD` | Forces the inlining of a function |
| `SIMD(...)` | `omp simd` with the vector length `PEANO_WITH_SIMDLEN`; empty with floating-point traps and on SPIR-V devices |
| `UNROLL(n)` | The unroll pragma of the compiler |
| `PEANO_ASSERTIONS`, `PEANO_DEBUG` | 0 unless the build mode defines them |

Found a new difference between compilers? Add a macro to this header.

## Documentation Strings and Messages

### Documentation Strings

Give the code names that describe it, and leave the documentation string out. Write a Doxygen block or
a Python docstring only if it says why the code is written this way, or what breaks when somebody
implements it differently. Delete a documentation string that repeats the code below it. Document a
getter or a setter only if you can say what it does beyond its name, and why.

1. Describe the class or the function directly below.
2. Write one sentence and end it with a full stop.
3. Start with a verb in the third person: `Returns` for a result, `Returns whether` for a yes-or-no
   result, the verb of the effect or of the task for everything else.
4. Give the reason in the same sentence, with "because" or ", so".
5. Use plain words in place of the names of the code.
6. Describe what the code does, never what it thinks: A function "receives" or "reads" a value and
   never "sees", "knows" or "wants" it.

| You Describe | Example |
|---|---|
| A function with a result | `Returns a commutative minimum with one quiet NaN representation and a deterministic signed zero, because the standard minimum depends on the order of its arguments.` |
| A function with an effect | `Rounds an observable extremum to fewer mantissa bits, so two mirror-image cells agree bitwise.` |

```cpp
/**
 * Rounds an observable extremum to fewer mantissa bits, so two mirror-image cells agree bitwise.
 */
```

Put `/**` and `*/` on lines of their own. Put a Doxygen block directly above the code that it
describes: Document a declaration in the header and a definition in the `.cpph` or `.cpp` file.

Describe every namespace with one `@namespace` block in the main header of its folder. Start a header
that declares free functions or several types with a `@file` block. Doxygen builds the page of the
namespace and of the file from these two blocks.

### Comments

Ask yourself before you write a comment: Which mistake does a developer make without it? Write the
comment only if you find an answer. Say why the code does something or what breaks after a change:

| You Describe | Example |
|---|---|
| A reason | `Waits for every thread because the next cell of the team overwrites the scratch memory.` |
| What breaks after a change | `Computing both halves separately would break the bitwise symmetry.` |

Write one sentence, start it with a verb and put it directly above the code that it describes. Use plain
words in place of the names of the code, and end the sentence with a full stop. Describe what the
code does, never what it thinks, as in a documentation string.

### Messages

The place of a message decides how it starts:

| Place | Opening | Example |
|---|---|---|
| `static_assert`, `#error` and the text of an assertion | `Expected` | `Expected an ADER-DG order from 0 to 15.` |
| `tarch::terminateWithError`, a non-critical assertion and a Python exception | `Terminated because` | `Terminated because line 7 of the file 'particles.dat' contains 2 numbers. Write 3 numbers per line.` |
| `LOG_ERROR`: An operation failed and the run continues | `Cannot` | `Cannot write the file 'trace.log'.` |
| `LOG_WARNING`: The run continues in a different way than expected | `Detected` | `Detected more snapshots than time steps. The run writes one snapshot per time step.` |
| `LOG_INFO` and `LOG_DEBUG`: A finished step | Past tense | `Read 12 particle positions from the file 'particles.dat'.` |
| `LOG_INFO` and `LOG_DEBUG`: A step that starts now | The -ing form | `Writing the final snapshot.` |

Build a message that stops the run from two sentences:

1. The cause: Say what is wrong and where. Print the file, the line, the option and the value.
2. The remedy: Say what the person has to change. Leave this sentence out if the person cannot
   change anything.

Write for a person who sees only the terminal. Use plain words in place of the names of the code. Use
full sentences, end them with a full stop and write dimensions as `2D` and `3D`. A log message of a
Python script starts like the C++ message of the same severity.

Four kinds of text end without a full stop:

| Text | Form | Example |
|---|---|---|
| A value with its label | `label: value` | `Cells: 71,953` |
| A CMake message | The wording of CMake | `Using OpenMP offloading flags: ...` |
| The help text of an option | A noun phrase with the default for a value, a verb in the third person for a flag | `Resolution in dots per inch (default: 200)` |
| The description of a unit test | A sentence that starts with a capital letter | `The power is two` |

Write the default of an option as one lowercase word or as the value exactly as you type it:
`(default: light)`, `(default: all)`, `(default: 0)`. Describe a computed default in front of the
bracket: `Symmetry centre, the midpoint of the mesh bounding box if omitted (default: midpoint)`.

## Logging and Assertions

Use the tools of the technical architecture `tarch` to log, to assert and to stop a run. Every layer
uses the same ones. You find the headers in `tarch/instrumentation` and `tarch`. For the unit tests,
see [Unit Tests](contributing.md#unit-tests).

### Build Modes

The build mode decides what a build contains. It sets two preprocessor switches:

| Mode | `PEANO_ASSERTIONS` | `PEANO_DEBUG` | Effect |
|---|---|---|---|
| `Release` | 0 | 0 | Assertions and debug messages compile to empty statements |
| `Asserts` | 1 | 0 | Assertions run |
| `Debug` | 1 | 1 | Assertions run, and debug messages compile in |

Information, warnings and errors appear in every mode.

### Log Messages

```cpp
#include "tarch/instrumentation/Info.h"
#include "tarch/instrumentation/Warning.h"

LOG_INFO("Refined the grid to " << numberOfCells << " cells.");
LOG_WARNING("Detected a message that rank " << partner << " still has to send.");
```

| Macro | Header | Output |
|---|---|---|
| `LOG_INFO` | `tarch/instrumentation/Info.h` | Standard output of the global master |
| `LOG_WARNING` | `tarch/instrumentation/Warning.h` | Standard error of every rank, yellow on a terminal |
| `LOG_ERROR` | `tarch/instrumentation/Error.h` | Standard error of every rank, bold red on a terminal; the run continues |
| `LOG_DEBUG` | `tarch/instrumentation/Debug.h` | Standard output of the global master in `Debug` builds |

Pass a stream expression to the macro. The macro adds the scope of the message on its own: The
namespace, the class and the function that calls it.

`tarch::instrumentation::Log` formats every line once and passes it to two sinks:
`tarch::instrumentation::CommandLineSink` for the terminal and `tarch::instrumentation::FileSink`
for a file. Colours appear only on an interactive terminal. Redirected output and files stay plain
text.

### Assertions

Check a condition with `ASSERTION(expression, values...)` from `tarch/Assertions.h`. When the
expression is false, the run flushes the log and stops. It prints the file, the line, the expression
and every further argument with its value.

```cpp
ASSERTION(index >= 0 and index < size, index, size);
```

### Termination and Non-Critical Assertions

Stop a run on an unrecoverable failure with `tarch::terminateWithError(message)` from
`tarch/Termination.h`. Use this function in place of a C++ exception. It stops all ranks and prints
the message together with the function that called it.

Use a non-critical assertion when the application should still write its state before it stops.
Call `tarch::triggerNonCriticalAssertion(requirement, values)` from `tarch/NonCriticalAssertions.h`.
After a violation, every rank writes a final snapshot and stops, and the run returns a non-zero exit code.
