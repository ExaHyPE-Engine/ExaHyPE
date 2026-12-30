# Text Conventions

Follow these conventions when you write a documentation string, a comment or a message. They apply to
all code in this repository: C++, Python, CMake, Jinja2 templates, shell scripts, CI workflows and
Dockerfiles. The wording rules also apply to pages and pull requests.

## Wording

Write the way you would explain it to a colleague: Short, clear and concrete.

- Use plain words in place of the names of the code in documentation strings, comments and messages.
- Use full stops as usual in full sentences, documentation strings and comments, but never write one at
  the end of a [message](#messages), whatever the language of the code. A message is any text that the
  code prints or reports, such as a log line, an assertion, an exception, a help text or an `echo`.
- Leave out the full stop after a short label in a comment, such as `// Supersonic right`.
- End a list entry with a full stop if it is a full sentence. Leave out the last full stop of a table
  cell, also after several sentences.
- Write dimensions as `2D` and `3D`.

## Documentation Strings

Give the code names that describe it, and leave the documentation string out. Write a Doxygen block or
a Python docstring only if it says why the code is written this way, or what breaks when somebody
implements it differently. Delete a documentation string that repeats the code below it. Document a
getter or a setter only if you can say what it does beyond its name, and why.

1. Describe the class or the function directly below.
2. Write one sentence.
3. Start with a verb in the third person: `Returns` for a result, `Returns whether` for a yes-or-no
   result, the verb of the effect or of the task for everything else.
4. Give the reason in the same sentence.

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

Describe every namespace with one `@namespace` block in the main header of its folder, and every
package and module of `api/exahype2` with a docstring. Start both with `Contains`. Describe the main
classes of the C++ library as well, such as the solvers, the spacetree, the plotters and the readers,
and say what a class does for its user. The API references show these sentences in their overviews,
and a reader finds only a bare name without them. Leave out small structs, kernel functors and
classes that a user never looks up.

Start a header with a `@file` block if it declares free functions or several types and its name does not
say what they have in common. Doxygen shows the block in its list of files.

## Comments

Ask yourself before you write a comment: Which mistake does a developer make without it? Write the
comment only if you find an answer. Say why the code does something or what breaks after a change:

| You Describe | Example |
|---|---|
| A reason | `Waits for every thread because the next cell of the team overwrites the scratch memory.` |
| What breaks after a change | `Computing both halves separately would break the bitwise symmetry.` |

Write one sentence, start it with a verb and put it directly above the code that it describes.

## Messages

The place of a message decides how it starts:

| Place | Opening | Example |
|---|---|---|
| `static_assert`, `#error` and the text of an assertion | `Expected` | `Expected an ADER-DG order from 0 to 15` |
| `tarch::terminateWithError`, a non-critical assertion and a Python exception | `Terminated because` | `Terminated because line 7 of the file 'particles.dat' contains 2 numbers. Write 3 numbers per line` |
| `LOG_ERROR`: An operation failed and the run continues | `Cannot` | `Cannot write the file 'trace.log'` |
| `LOG_WARNING`: The run continues in a different way than expected | `Detected` | `Detected more snapshots than time steps. The run writes one snapshot per time step` |
| `LOG_INFO` and `LOG_DEBUG`: A finished step | Past tense | `Read 12 particle positions from the file 'particles.dat'` |
| `LOG_INFO` and `LOG_DEBUG`: A step that starts now | The -ing form | `Writing the final snapshot` |

Build a message that stops the run from two sentences:

1. The cause: Say what is wrong and where. Print the file, the line, the option and the value.
2. The remedy: Say what the person has to change. Leave this sentence out if the person cannot
   change anything.

Write full sentences for a person who sees only the terminal. A log message of a Python script starts
like the C++ message of the same severity.

Four kinds of messages have a form of their own:

| Message | Form | Example |
|---|---|---|
| A value with its label | `label: value` | `Cells: 71,953` |
| A CMake message | The wording of CMake | `Using OpenMP offloading flags: ...` |
| The help text of an option | A noun phrase with the default for a value, a verb in the third person for a flag | `Resolution in dots per inch (default: 200)` |
| The description of a unit test | A sentence that starts with a capital letter | `The power is two` |

Write the default of an option as one lowercase word or as the value exactly as you type it:
`(default: light)`, `(default: all)`, `(default: 0)`. Describe a computed default in front of the
bracket: `Symmetry centre, the midpoint of the mesh bounding box if omitted (default: midpoint)`.
