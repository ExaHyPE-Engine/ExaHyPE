# This file is part of the Peano project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org

from __future__ import annotations

import argparse
import os
import re
import sys

from postprocessing.source_tree import PYTHON_SUFFIXES
from postprocessing.source_tree import Finding
from postprocessing.source_tree import ToolError
from postprocessing.source_tree import add_common_arguments
from postprocessing.source_tree import counted
from postprocessing.source_tree import diff_excerpt
from postprocessing.source_tree import file_digests
from postprocessing.source_tree import first_changed_line
from postprocessing.source_tree import report
from postprocessing.source_tree import require_tool
from postprocessing.source_tree import resolve_root
from postprocessing.source_tree import run_commands
from postprocessing.source_tree import source_files

WOULD_REFORMAT = re.compile(r"^would reformat (?P<path>.+)$", re.MULTILINE)
FIX_COMMAND = "python3 -m postprocessing.apply_black"


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Formats every Python file of the repository with black."
    )
    add_common_arguments(parser)
    parser.add_argument(
        "--check",
        action="store_true",
        help="Shows the changes that black would make and leaves the files unchanged.",
    )
    return parser


def black_command(
    executable: str, check: bool, jobs: int, files: list[str]
) -> list[str]:
    """Returns the black call that formats the files or shows its changes."""
    mode = ["--check", "--diff"] if check else ["--quiet"]
    return [executable, *mode, "--workers", str(jobs), *files]


def black_diffs(output: str) -> dict[str, list[str]]:
    """Returns the unified diffs that black --diff prints, by file."""
    diffs = {}
    lines = output.splitlines(keepends=True)
    path = None
    for index, line in enumerate(lines):
        if (
            line.startswith("--- ")
            and index + 1 < len(lines)
            and lines[index + 1].startswith("+++ ")
        ):
            path = line[4:].split("\t")[0].rstrip("\r\n")
            diffs[path] = []
        if path is not None:
            diffs[path].append(line)
    return diffs


def formatting_finding(path: str, diff: list[str], root: str) -> Finding:
    """Returns the finding of a file that black would change."""
    style = "the style of black"
    if len(diff) < 3:
        return Finding(path, 0, f"The formatting of the file differs from {style}.")
    relative = os.path.relpath(path, root)
    diff = [f"--- {relative}\n", f"+++ {relative} after black\n", *diff[2:]]
    message = f"The formatting of this line differs from {style}.\n{diff_excerpt(diff)}"
    return Finding(path, first_changed_line(diff), message)


def main() -> None:
    args = build_parser().parse_args()
    try:
        root = resolve_root(args.root)
        black = require_tool("black")
    except (FileNotFoundError, ToolError) as error:
        print(error)
        sys.exit(2)

    files = source_files(root, PYTHON_SUFFIXES)
    before = file_digests(files)
    [result] = run_commands([black_command(black, args.check, args.jobs, files)], 1)
    diffs = black_diffs(result.stdout)
    findings = []
    for match in WOULD_REFORMAT.finditer(result.stderr):
        path = match.group("path")
        findings.append(formatting_finding(path, diffs.get(path, []), root))
    # Black also exits with status one when it crashes. A check counts as a finding only with listed
    # files.
    if result.returncode != 0 and not (
        args.check and result.returncode == 1 and findings
    ):
        print(result.stderr.strip())
        sys.exit(2)
    if args.check:
        status = report(findings, root, "formatting finding", len(files), "Python file")
        if findings:
            print(f"Run {FIX_COMMAND} to apply the formatting.")
        sys.exit(status)
    formatted = sum(old != new for old, new in zip(before, file_digests(files)))
    total = counted(len(files), "Python file")
    print(f"Formatted {formatted} of {total}.")


if __name__ == "__main__":
    main()
