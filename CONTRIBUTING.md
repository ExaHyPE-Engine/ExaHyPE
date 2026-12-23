<!-- omit in toc -->
# Contributing to ExaHyPE

We welcome every kind of contribution. Find the ways to help in the [Table of Contents](#table-of-contents). Read the matching section before you contribute. You save the maintainers and yourself time. The community looks forward to your contributions.

> Do you like ExaHyPE but have little time to contribute? Support the project in other ways:
> - Star the project.
> - Share it on social media.
> - Refer to ExaHyPE in the readme of your project.
> - Mention the project at local meetups and tell your friends and colleagues.

<!-- omit in toc -->
## Table of Contents

- [Code of Conduct](#code-of-conduct)
- [Asking a Question](#asking-a-question)
- [Contributing](#contributing)
  - [Reporting Bugs](#reporting-bugs)
  - [Suggesting Enhancements](#suggesting-enhancements)
  - [Improving the Documentation](#improving-the-documentation)
- [Styleguides](#styleguides)

## Code of Conduct

Everyone who takes part in ExaHyPE follows the
[Contributor Covenant Code of Conduct](./CODE_OF_CONDUCT.md).
By taking part, you agree to uphold this code. Report unacceptable behaviour
to tobias.weinzierl (at) durham.ac.uk.

## Asking a Question

> Read the documentation at <https://exahype.readthedocs.io> before you ask a question.

Before you ask a question, read [Troubleshooting](https://exahype.readthedocs.io/en/latest/getting-started/troubleshooting.html) and search the existing [issues](https://github.com/ExaHyPE-Engine/ExaHyPE/issues) first. Search the internet for answers as well.

Do you still have a question? Then follow these steps:

- Open an [issue](https://github.com/ExaHyPE-Engine/ExaHyPE/issues).
- Describe what you run into with as much context as you can.
- Provide the versions of the project and the platform that seem relevant.

We answer your question as soon as possible.

## Contributing

> ### Legal Notice <!-- omit in toc -->
> When contributing to this project, you must agree that you have authored 100% of the content, that you have the necessary rights to the content and that the content you contribute may be provided under the project license.
> When using the software please cite it. [CITATION.cff](CITATION.cff) contains the details.

### Reporting Bugs

<!-- omit in toc -->
#### Before Submitting a Bug Report

Give us every detail that we need to reproduce the bug. Investigate carefully, collect information and describe the bug in detail in your report. Complete these steps first to help us fix the bug quickly.

- Use the latest version.
- Rule out an error on your side, such as incompatible versions of the components of your environment. Read the documentation at <https://exahype.readthedocs.io> first. Looking for support? Read [Asking a Question](#asking-a-question).
- Check [Troubleshooting](https://exahype.readthedocs.io/en/latest/getting-started/troubleshooting.html) and our [issues](https://github.com/ExaHyPE-Engine/ExaHyPE/issues) for the same bug. Other users may have reported or solved it already.
- Search the internet, Stack Overflow included, for discussions of the bug outside the project.
- Collect information about the bug:
  - The stack trace (traceback)
  - The operating system, the platform and their versions (Windows, Linux, macOS, x86, ARM)
  - The versions of the interpreter, the compiler, the SDK, the runtime environment and the package manager, depending on what seems relevant
  - Your input and the output
  - The steps that reproduce the bug, and the older versions that show it too

<!-- omit in toc -->
#### Submitting a Good Bug Report

> Never report security issues, vulnerabilities or bugs with sensitive information in public. Send them by email to tobias.weinzierl (at) durham.ac.uk.

Report bugs and errors as GitHub issues:

- Open an [issue](https://github.com/ExaHyPE-Engine/ExaHyPE/issues).
- Explain the behaviour that you expect and the behaviour that you see.
- Provide as much context as possible. Describe the *reproduction steps* that someone else can follow to recreate the bug. These steps usually include your code. Isolate the problem and create a reduced test case.
- Provide the information that you collected before.

After you file the report:

- A team member tries to reproduce the bug with your steps. If the steps are unclear, the team asks you for them.
- If the team reproduces the bug, the issue stays open until someone fixes it.

### Suggesting Enhancements

Suggest an enhancement for ExaHyPE, **from a completely new feature to a minor improvement of existing functionality**. Follow these guidelines to help the maintainers and the community understand your suggestion and find related suggestions.

<!-- omit in toc -->
#### Before Submitting an Enhancement

- Use the latest version.
- Read the documentation at <https://exahype.readthedocs.io> carefully. Find out whether ExaHyPE already offers the functionality, maybe through an individual configuration.
- Search the [issues](https://github.com/ExaHyPE-Engine/ExaHyPE/issues) for the same suggestion. If you find one, add a comment to the existing issue.
- Find out whether your idea fits the scope and aims of the project. Make a strong case to convince the developers of the merits of this feature. We want features that are useful to most of our users. Does your feature target a minority of users? Then consider writing an add-on or plugin library.

<!-- omit in toc -->
#### Submitting a Good Enhancement Suggestion

Submit your suggestion as a GitHub [issue](https://github.com/ExaHyPE-Engine/ExaHyPE/issues).

- Provide a **step-by-step description of the suggested enhancement** in as much detail as possible.
- **Describe the current behaviour** and **explain which behaviour you expected to see instead** and why. Tell us which alternatives do not work for you.
- **Include screenshots and animated GIFs** where they help you demonstrate the steps or point out the part that the suggestion concerns.
- **Explain why this enhancement would be useful** to most ExaHyPE users. Point out other projects that solved it better and could serve as inspiration.

### Improving the Documentation

Edit the Markdown pages in the folder [documentation](./documentation/). Sphinx builds them. Read the
Docs publishes them at <https://exahype.readthedocs.io>. Doxygen builds the API reference from the
comments of the sources. To build the site locally, follow [Documentation](./documentation/README.md).
Update the pages together with your changes.

## Styleguides

- [Contributing](https://exahype.readthedocs.io/en/latest/developer-guide/contributing.html): Check and submit your change.
- [General Conventions](https://exahype.readthedocs.io/en/latest/developer-guide/general-conventions.html): Name, place and start your files.
- [C++ Conventions](https://exahype.readthedocs.io/en/latest/developer-guide/cpp-conventions.html): Write the code of the libraries and the applications.
- [Python Conventions](https://exahype.readthedocs.io/en/latest/developer-guide/python-conventions.html): Write the code generator and the scripts.
- [Jinja2 Conventions](https://exahype.readthedocs.io/en/latest/developer-guide/jinja2-conventions.html): Write C++ in Jinja2 templates.
- [Text Conventions](https://exahype.readthedocs.io/en/latest/developer-guide/text-conventions.html): Write documentation strings, comments and messages.
- [Logging and Assertions](https://exahype.readthedocs.io/en/latest/developer-guide/logging-and-assertions.html): Log, assert and stop a run.
- [Unit Tests](https://exahype.readthedocs.io/en/latest/developer-guide/unit-tests.html): Write and run the tests of your change.
