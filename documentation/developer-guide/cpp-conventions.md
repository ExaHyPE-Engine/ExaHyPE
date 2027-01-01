# C++ Conventions

Follow these conventions when you write C++ code for ExaHyPE. For the names and the layout of files
and folders, see [General Conventions](general-conventions.md). For comments and messages, see
[Text Conventions](text-conventions.md).

## Names

- Use PascalCase for types and for the values of an `enum class`. Use camelCase for functions,
  methods and local variables. Start private and protected members with an underscore. Start a
  `constexpr` variable with an uppercase letter. Never use snake_case.
- Keep acronyms uppercase, as in `getCFLFactor()` and `ADERDGSolver`. Write an abbreviation like a
  word, as in `threadId`.
- Start getters with `get` and setters with `set`. Keep a suffix that states a relation, as in
  `getGlobalSumOf()`.
- State the relation of the nouns in a name: `facesOfCell`, not `cellFaces`. Call a file or a class
  after the solver quantity or grid object it serves, such as a wave speed or a level jump. Do not
  call it after its mechanism.
- Choose the words of a name, such as `numberOfCells` or `nodesPerAxis`, from the
  [General Conventions](general-conventions.md#names).
- Give every formal parameter a name, also in declarations, lambdas, function-pointer types and
  template parameter lists.
- Write dimensions as `2D` and `3D` in identifiers and targets as well, as in `ExaHyPERelease3D`.

## Layout

- Format every file with the repository's `.clang-format`. It indents with two spaces and ends a
  line at 120 characters. For the script, see
  [Contributing](contributing.md#formatting-and-static-analysis).
- Put every body of an `if`, an `else` and a loop in braces. Open the brace on the line of the
  statement. Put a space after `if`, `for`, `while` and `switch`.
- Write `not`, `and` and `or` in place of `!`, `&&` and `||`, also in preprocessor lines.
- Indent with spaces, and end a line without trailing white space.
- Write the same construct in the same way in every file: Same name, same layout, same comment.

## Blank Lines

These rules come on top of the [rules for every file](general-conventions.md#blank-lines):

- Start the code directly after an opening brace and end it directly before a closing one, also in a
  namespace.
- Put one blank line above `public:`, `protected:` and `private:`, unless an opening brace comes
  directly before.
- Group consecutive one-line declarations and definitions of trivial functions, such as getters,
  `init()` or defaulted constructors, without blank lines. Separate two groups with one blank line.
- Set a definition that spans several lines, and a declaration whose parameters span several lines,
  apart with a blank line above and below.
- Put `TARGET_DECLARE` directly above a declaration and `TARGET_DECLARE_END` directly below.

## Namespaces, Files and Includes

- Write every name with its full namespace, as `exahype2::runner::BlockIndent`, also inside
  `exahype2::runner`. Use a leading `::` only where an enclosing namespace hides the name.
- Join nested namespaces, as `namespace peano4::grid`.
- Use `using` only for a type alias. Avoid `using namespace` and namespaces called `internal` or
  `detail`. Put the helpers of one translation unit into an anonymous namespace of its `.cpp`.
- Declare a class inside its namespace block in the header. Define it outside the block with its
  full name, as `struct peano4::RefinementRequest {`. Treat free functions in the same way. In a
  `.cpp`, open only an anonymous namespace block.
- Mark the declaration and the definition of an inline function with `INLINE_METHOD`, and with
  `GPU_CALLABLE_METHOD` when a kernel calls it. This includes functions that launch `parallelFor` or
  `parallelReduce`.
- Create a `.cpp` only when it defines something.
- Start an include path at `src`, and never use `../`. Only a `.cpp` includes its own header without
  a path.
- Include what a file uses and nothing more. Take the standard headers from `StdAfx.h`. Keep a
  third-party header in the `.cpp` or `.cpph` that uses it. Include a header that only the `.cpph`
  needs in the `.cpph`.
- Forward-declare a type in a `.h` that uses it only through a pointer or a reference.

## Classes

- List `public`, `protected` and `private` once each and in this order.
- Mark a leaf class `final`. Mark an override `override` or `override final`, and never `virtual` as
  well.
- Keep the constructors, assignments and the destructor next to each other.
- Let the compiler add the destructor, the copies and the moves. If a class has to write or delete one
  of them, declare all five.
- Write a default constructor as `= default`. `T t{};` then zeroes the padding of an object that
  travels over MPI as raw bytes.
- Give every data member its default value once, as a brace initialiser at its declaration. In the
  initialiser list of a constructor, set only the members that depend on its arguments.
- Getters and setters may be public. Make a helper function that does algorithmic work private, or
  protected when a derived class calls it.
- Never change the access level of a function for a device compiler limit or a unit test. Change the
  design of the code.

## Values and Types

- Write `const` wherever it has an effect: On locals, on both sides of references and pointers, on
  methods and on the by-value parameters of a definition. Leave it out in a declaration.
- Write `constexpr` in front of a variable if its initialiser contains only literals, other
  `constexpr` values and calls of `constexpr` functions with such arguments.
- Write `constexpr` in front of a function in a header if it returns a value and computes it only from
  its object, its arguments, constants and other `constexpr` functions. A constructor follows the same
  rule. Decide by the body of the function, never by its callers. Treat all overloads, all policies
  with the same function and all GPU backends alike: If one of them cannot be `constexpr`, none of them
  is.
- Write `constexpr` and leave out `GPU_CALLABLE_METHOD` in front of a loop that calls a function passed
  to it. Otherwise, the loop accepts only functions that can also run on the GPU.
- Leave `constexpr` out of these functions:
  - Other `void` functions, except the helpers that a `constexpr` function calls
  - Functions that return a reference to their own `static` table
  - Functions that work on an object that exists only at run time, because its class allocates memory,
    such as `std::string`, or lacks a `constexpr` constructor
  - Functions that call the maths library, such as `std::sqrt` or `std::abs`
  - Functions with a `SIMD` loop, or with separate code for the host and the device
- Never add a second branch for compile time with `std::is_constant_evaluated()`.
- Never write `consteval` or `constinit`. `constexpr` covers every compile-time value.
- Write `static constexpr` for arrays and objects inside a function, such as `double Weights[]`,
  `std::array` or `tarch::la::Vector`. Otherwise, they are built again on every call. For scalars and
  outside of functions, `constexpr` is enough.
- C++20 forbids `static` inside a `constexpr` function. Write `/*static*/ constexpr` there. We
  remove the comment markers once we move to C++23.
- Use `auto` where the initialiser shows the type. Keep the explicit type for MPI handles such as
  `MPI_Comm` and `MPI_Request`, since their type depends on the MPI library.
- Use C++20 and efficient data structures. Look a value up once. Allocate only arrays that some code
  reads.
- Keep a polling or traversal path lock-free with atomic flags. If a lock has to stay on a hot path,
  add a comment that says why.
- Design an algorithm that covers its edge cases by construction, without a cascade of special
  cases. Cover the edge cases in the unit tests.

## Failures and Assertions

- Call `tarch::terminateWithError()` on an unrecoverable failure, in place of a C++ exception.
- Check every precondition, invariant and postcondition with `ASSERTION`: Index ranges, matching
  sizes, caller states and finite or non-negative values.
- Run every test and every application in all three build modes. All of them have to pass.

For the headers, the macros and the build modes, see [Logging and Assertions](logging-and-assertions.md).

## Layers, Backends and Solver Families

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

## Dimension-Generic Loops

Write code that runs in 2D and 3D alike. We build every core library for both, and the preprocessor
macro `DIMENSIONS` is either 2 or 3. Use the loops of `peano4/Loop.h` in place of nested `for` loops:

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
| `peano4::dForEach` | Visit every index of a d-dimensional range. It also takes a vector of per-axis ranges |
| `peano4::dForEachCorner` | Visit the 2^d corners of a cube together with their linearised index |
| `peano4::dLinearised()` | Convert a d-dimensional index into one integer |
| `peano4::dDelinearised()` | Convert the integer back |
| `peano4::dLinearisedExclusive()`, `peano4::dDelinearisedExclusive()` | Do the same for the indices of a face. These indices skip one axis |

Both loops run where you call them, so pass a host lambda in host code and a device lambda in a kernel.

## Compiler Settings

Keep compiler switches out of the code. Put the settings of compilers and platforms into these files:

| Place | Content |
|---|---|
| The CMake modules in `cmake` | Compiler and linker flags |
| `tarch/CompilerSpecificSettings.h` | Macros for the differences between compilers |
| `tarch/CompilerSpecificSettings.cpp` | Checks of the compiler, the standard library and the platform |
| `tarch/accelerator/CompileTarget.h` | Attributes that a GPU backend needs, such as `GPU_CALLABLE_METHOD` |

### Header `tarch/CompilerSpecificSettings.h`

Use these macros where compilers differ. They depend on the predefined macros of your compiler, such as
`__GNUC__`, `__clang__`, `__INTEL_LLVM_COMPILER` or `__NVCOMPILER`:

| Macro | Effect |
|---|---|
| `INLINE_METHOD` | Forces the inlining of a function |
| `SIMD(...)` | `omp simd` with the vector length `PEANO_WITH_SIMDLEN`; empty for Clang with floating-point traps and on SPIR-V devices |
| `UNROLL(n)` | The unroll pragma of the compiler |
| `PEANO_ASSERTIONS`, `PEANO_DEBUG` | 0 unless the build mode defines them |

Found a new difference between compilers? Add a macro to this header.
