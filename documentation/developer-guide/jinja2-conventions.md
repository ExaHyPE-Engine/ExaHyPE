# Jinja2 Conventions

ExaHyPE generates the C++ code of an application from [Jinja2](https://jinja.palletsprojects.com)
templates. They are C++ files with placeholders, and the Python API fills them in:

| In the Template | Effect |
|---|---|
| `{{NAME}}` | Inserts the value that Python passes under this name |
| `{% if NAME %} ... {% endif %}` | Writes the lines in between only if the value is true or not empty |
| `{% for item in LIST %} ... {% endfor %}` | Repeats the lines in between for every entry of a list |

Follow the [General Conventions](general-conventions.md) and the [C++ Conventions](cpp-conventions.md)
in a template as well. The rules below come on top.

## Separate Python from C++

Write the C++ code into the template, and let Python compute the values.
Pass numbers, names, type names and flags to a template, and never a C++
statement.

For example, Python passes the type, the name and the value of every constant:

```python
{"CONSTANTS": [{"type": "double", "name": "Gamma", "value": "1.4"}]}
```

The template contains the statement:

```cpp
{%- for constant in CONSTANTS %}
  constexpr {{constant.type}} {{constant.name}} = {{constant.value}};
{%- endfor %}
```

## Name a Template

Take the name of the C++ file that the template writes, and add `.jinja2`. Use a general name if the
name of the C++ file contains the name of a solver:

| Template | Generated File |
|---|---|
| `Constants.h.jinja2` | `Constants.h` |
| `SolverBase.h.jinja2` | `EulerBase.h` for a solver with the name `Euler` |

The name follows the C++ rules even if all other files in the folder are Python files.

## Start a Template

Start a template with the same lines as the C++ file that it writes:

1. Write the licence header.
2. Continue a `.h` with `#pragma once`, a `.cpp` with the include of its own header and a `.cpph` with
   one blank line.

Define a variable with `{% set %}` or a reusable block with `{% macro %}` directly before you use it for
the first time.

## Indent Inserted Code

When a placeholder inserts several lines, Jinja2 only indents the first one. Add the filter `indent`
with the number of spaces in front of the placeholder to indent the others as well:

```cpp
class Euler {
public:
  {{DECLARATION | indent(2)}}
};
```

You then get:

```cpp
class Euler {
public:
  static void flux(
    const double* Q,
    double* F
  );
};
```

Without the filter, the other lines move to the left:

```cpp
class Euler {
public:
  static void flux(
  const double* Q,
  double* F
);
};
```

## Write Optional Code

Start the tags of an optional block with `{%-`. The dash removes the line break in front of the tag,
which would otherwise leave a blank line in the generated file.

Put the blank line that separates the block from the code above inside the block. It then disappears
together with the block:

```cpp
#include "{{SOLVER_NAME}}.h"
{%- if FURTHER_USER_TERM_FILES %}

#include "UserTerms.h"
{%- endif %}
```

If the value is true, you get both includes with one blank line in between:

```cpp
#include "Euler.h"

#include "UserTerms.h"
```

If the value is false, you get the first include alone:

```cpp
#include "Euler.h"
```

## Check the Generated Code

Generate an application after every change of a template and read the files that it writes. They follow
the same rules for blank lines as code that you write by hand. If you can meet these rules only with a
template that is hard to read, keep the template readable and accept the blank line.
