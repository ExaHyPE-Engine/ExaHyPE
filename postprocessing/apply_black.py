# This file is part of the ExaHyPE2 project. For conditions of distribution and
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
        description="Formats every Python file of the repository with black"
    )
    add_common_arguments(parser)
    parser.add_argument(
        "--check",
        action="store_true",
        help="Shows the changes that black would make and leaves the files unchanged",
    )
    return parser


def black_command(
    executable: str, check: bool, jobs: int, files: list[str]
) -> list[str]:
    mode = ["--check", "--diff"] if check else ["--quiet"]
    return [executable, *mode, "--workers", str(jobs), *files]


def black_diffs(output: str) -> dict[str, list[str]]:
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
    style = "the style of black"
    if len(diff) < 3:
        return Finding(
            path, 0, f"Detected a file whose formatting differs from {style}"
        )
    relative = os.path.relpath(path, root)
    diff = [f"--- {relative}\n", f"+++ {relative} after black\n", *diff[2:]]
    message = (
        f"Detected a line whose formatting differs from {style}\n{diff_excerpt(diff)}"
    )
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
    # Treating every exit status one as a finding would hide a crash of black.
    if result.returncode != 0 and not (
        args.check and result.returncode == 1 and findings
    ):
        print(result.stderr.strip())
        sys.exit(2)
    if args.check:
        status = report(findings, root, "formatting finding", len(files), "Python file")
        if findings:
            print(f"Run {FIX_COMMAND} to apply the formatting")
        sys.exit(status)
    number_of_changed_files = sum(
        old != new for old, new in zip(before, file_digests(files))
    )
    print(
        f"Formatted {number_of_changed_files} of {counted(len(files), 'Python file')}"
    )


if __name__ == "__main__":
    main()
