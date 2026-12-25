# Python Conventions

Follow [PEP 8](https://peps.python.org/pep-0008/): Modules and functions in lowercase with
underscores, classes in PascalCase. For the licence header and the names of folders, see
[General Conventions](general-conventions.md).

- Continue directly below the licence header, without a blank line: With the module docstring if the
  file has one, otherwise with the first import or statement. Leave one blank line after the
  docstring. Keep two blank lines only where a function or a class follows the header.
- Give the scripts of examples and applications snake_case names, such as `free_stream.py`, also
  when they build a C++ class of another name.
- In a tool of `postprocessing`, call the entry point `main` and return its argument parser from
  `build_parser`. In the script of an example or an application, read the options in
  `parse_arguments` with `exahype2.ArgumentParser`. Two separate parsers would read the same option
  differently. See [The Project](../user-guide/project.md).
- Use an f-string for a string that is filled where it is written. Use `str.format` for a template
  that is defined elsewhere, and `%s` only for logging arguments.
- Raise the exception class that describes the failure, such as `ValueError` or `FileNotFoundError`,
  and never the general class `Exception`.

For docstrings, comments and messages, see [Text Conventions](text-conventions.md). For the C++
code that Python generates, see [Jinja2 Conventions](jinja2-conventions.md).
