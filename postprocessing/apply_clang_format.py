# This file is part of the Peano project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org

from __future__ import annotations

import argparse
import difflib
import os
import subprocess
import sys

from postprocessing.source_tree import CPP_SUFFIXES
from postprocessing.source_tree import STYLE_FILE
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

MINIMUM_MAJOR_VERSION = 22
FORMAT_VIOLATION = "[-Wclang-format-violations]"
FIX_COMMAND = "python3 -m postprocessing.apply_clang_format"


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Formats every C and C++ source file of the repository with clang-format."
    )
    add_common_arguments(parser)
    parser.add_argument(
        "--check",
        action="store_true",
        help="Shows the changes that clang-format would make and leaves the files unchanged.",
    )
    return parser


def format_command(
    executable: str, style_file: str, check: bool, path: str
) -> list[str]:
    """Returns the clang-format call that formats a file or checks its formatting."""
    mode = ["--dry-run", "--Werror"] if check else ["-i"]
    return [executable, f"--style=file:{style_file}", *mode, path]


def formatting_finding(
    executable: str, style_file: str, root: str, path: str
) -> Finding:
    """Returns the finding of a file that clang-format would change."""
    with open(path, "rb") as source:
        original = source.read().decode("utf-8", errors="replace")
    result = subprocess.run(
        [executable, f"--style=file:{style_file}", path],
        capture_output=True,
        check=False,
    )
    formatted = result.stdout.decode("utf-8", errors="replace")
    style = f"the style in {os.path.basename(style_file)}"
    if result.returncode != 0 or formatted == original:
        return Finding(path, 0, f"The formatting of the file differs from {style}.")
    relative = os.path.relpath(path, root)
    diff = list(
        difflib.unified_diff(
            original.splitlines(keepends=True),
            formatted.splitlines(keepends=True),
            relative,
            f"{relative} after clang-format",
            n=1,
        )
    )
    message = f"The formatting of this line differs from {style}.\n{diff_excerpt(diff)}"
    return Finding(path, first_changed_line(diff), message)


def main() -> None:
    args = build_parser().parse_args()
    try:
        root = resolve_root(args.root)
        executable = require_tool("clang-format", MINIMUM_MAJOR_VERSION)
    except (FileNotFoundError, ToolError) as error:
        print(error)
        sys.exit(2)

    style_file = os.path.join(root, STYLE_FILE)
    files = source_files(root, CPP_SUFFIXES)
    before = file_digests(files)
    results = run_commands(
        [format_command(executable, style_file, args.check, path) for path in files],
        args.jobs,
    )
    findings = []
    errors = []
    for path, result in zip(files, results):
        if args.check and result.returncode != 0 and FORMAT_VIOLATION in result.stderr:
            findings.append(formatting_finding(executable, style_file, root, path))
        elif result.returncode != 0:
            errors.append(f"{os.path.relpath(path, root)}: {result.stderr.strip()}")

    for error in errors:
        print(error)
    if args.check:
        status = report(
            findings, root, "formatting finding", len(files), "C and C++ file"
        )
        if findings:
            print(f"Run {FIX_COMMAND} to apply the formatting.")
        sys.exit(2 if errors else status)
    formatted = sum(old != new for old, new in zip(before, file_digests(files)))
    total = counted(len(files), "C and C++ file")
    print(f"Formatted {formatted} of {total}.")
    sys.exit(2 if errors else 0)


if __name__ == "__main__":
    main()
