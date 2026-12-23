<!-- SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org> -->
<!-- SPDX-License-Identifier: BSD-3-Clause -->

<!-- omit in toc -->
# Contributing to ExaHyPE

We welcome every kind of contribution. Find the ways to help in the [Table of Contents](#table-of-contents). Read the matching section before you contribute. You save the maintainers and yourself time. The community looks forward to your contributions.

> Do you like ExaHyPE but have little time to contribute? Support the project in other ways:
> - Star the project
> - Share it on social media
> - Refer to ExaHyPE in the readme of your project
> - Mention the project at local meetups and tell your friends and colleagues

<!-- omit in toc -->
## Table of Contents

- [Code of Conduct](#code-of-conduct)
- [Asking a Question](#asking-a-question)
- [Contributing](#contributing)
  - [Reporting Bugs](#reporting-bugs)
  - [Reporting Security Issues](#reporting-security-issues)
  - [Suggesting Enhancements](#suggesting-enhancements)
  - [Improving the Documentation](#improving-the-documentation)
- [Styleguides](#styleguides)
- [Licence Headers](#licence-headers)
- [Releases](#releases)


## Code of Conduct

Everyone who takes part in ExaHyPE follows the
[Contributor Covenant Code of Conduct](./CODE_OF_CONDUCT.md).
By taking part, you agree to uphold this code.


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
> When contributing to this project, you must agree that you have authored 100% of the content, that you have the necessary rights to the content and that the content you contribute may be provided under the project licence ([BSD 3-Clause](LICENSE)).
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

> Never report security issues, vulnerabilities or bugs with sensitive information in public. Follow [Reporting Security Issues](#reporting-security-issues).

Report bugs and errors as GitHub issues:

- Open an [issue](https://github.com/ExaHyPE-Engine/ExaHyPE/issues).
- Explain the behaviour that you expect and the behaviour that you see.
- Provide as much context as possible. Describe the *reproduction steps* that someone else can follow to recreate the bug. These steps usually include your code. Isolate the problem and create a reduced test case.
- Provide the information that you collected before.

After you file the report:

- A team member tries to reproduce the bug with your steps. If the steps are unclear, the team asks you for them.
- If the team reproduces the bug, the issue stays open until someone fixes it.

### Reporting Security Issues

Report security issues, vulnerabilities and bugs with sensitive information privately through
[GitHub's private vulnerability reporting](https://github.com/ExaHyPE-Engine/ExaHyPE/security/advisories/new).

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

## Licence Headers

ExaHyPE follows the [REUSE specification](https://reuse.software). Start every new source file with these
two lines, in the comment syntax of the file:

```
// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
```

Add a file without comments, such as an image, to [REUSE.toml](REUSE.toml). Keep the original licence and
copyright notice of third-party files. Check the headers with `reuse lint`.

## Releases

The version of a release is `YEAR.MONTH.PATCH`, with the year and the month of its publication:
`2027.1.0` is the first release of January 2027, and `2027.1.1` fixes bugs in it. We release when a
version is ready, without a fixed schedule. A deprecated feature stays for at least one release.

ExaHyPE reads its version from the nearest Git tag `v<YEAR>.<MONTH>.<PATCH>`. You see it in CMake, in the
code generator, at the start of every run and in the Python package:

| Build | Version |
|---|---|
| The tag `v2027.1.0` | `2027.1.0` |
| 14 commits after the tag | `2027.1.0-14-g<commit>` |
| A commit without a release tag in its history | `development version <commit>` |

A source archive from GitHub comes without the Git history and reads the version from
`.git_archival.txt`.

Tag a release candidate such as `v2027.1.0-rc1` to test a release first. It becomes a pre-release on
GitHub and leaves `CITATION.cff` unchanged.

Publish a release in five steps:

1. Open a pull request that sets `version` and `date-released` in `CITATION.cff`.
2. Tag the merge commit on `main` and push the tag:
   ```
   git tag -a v2027.1.0 -m "ExaHyPE 2027.1.0"
   git push origin v2027.1.0
   ```
3. Wait for the workflow [Release](.github/workflows/release.yml). It checks the tag, tags the Docker
   images with the version and drafts a release with notes from the merged pull requests. The labels
   `breaking change`, `enhancement`, `bug`, `documentation` and `skip release notes` sort the notes, see
   [.github/release.yml](.github/release.yml).
4. Review the notes and publish the draft. Zenodo then archives the release and assigns a DOI.
5. Add the release to `utilities/spack/packages/exahype/package.py` as
   `version("2027.1.0", sha256="...")`. Print the checksum with `spack checksum exahype 2027.1.0`.
