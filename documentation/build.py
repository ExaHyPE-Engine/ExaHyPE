# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
"""Builds the ExaHyPE documentation."""

import argparse
import shutil
import subprocess
import sys

from pathlib import Path

DOCUMENTATION = Path(__file__).resolve().parent
ROOT = DOCUMENTATION.parent
BUILD = DOCUMENTATION / "_build"
SOURCE = BUILD / "source"
NOT_A_PAGE = {
    "_build",
    "static",
    "templates",
    "conf.py",
    "build.py",
    "Doxyfile",
    "DoxygenLayout.xml",
    "README.md",
}


def build_parser():
    parser = argparse.ArgumentParser(description="Builds the ExaHyPE documentation.")
    parser.add_argument(
        "--output",
        type=Path,
        default=BUILD / "html",
        help="Folder of the finished site (default: documentation/_build/html)",
    )
    return parser


def stage_sources():
    """Copies the pages and the tutorial notebooks into the source folder that Sphinx reads."""
    wanted = {}
    for entry in sorted(DOCUMENTATION.iterdir()):
        if entry.name in NOT_A_PAGE:
            continue
        for source in [entry] if entry.is_file() else sorted(entry.rglob("*")):
            if source.is_file():
                wanted[SOURCE / source.relative_to(DOCUMENTATION)] = source
    tutorials = ROOT / "tutorials"
    for source in sorted(tutorials.glob("*/*.ipynb")) + sorted(
        tutorials.glob("*/*.png")
    ):
        wanted[SOURCE / "tutorials" / source.relative_to(tutorials)] = source
    for target, source in wanted.items():
        current = target.is_file() and target.stat().st_mtime == source.stat().st_mtime
        if not current:
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source, target)
    generated = SOURCE / "reference" / "_python"
    for target in sorted(SOURCE.rglob("*")):
        if (
            target.is_file()
            and target not in wanted
            and generated not in target.parents
        ):
            target.unlink()


def run_doxygen():
    """Builds the C++ reference and returns the exit status of Doxygen."""
    doxygen = shutil.which("doxygen")
    if doxygen is None:
        print(
            "Cannot find Doxygen. Building the site without the C++ reference.",
            flush=True,
        )
        return 0
    (BUILD / "doxygen").mkdir(parents=True, exist_ok=True)
    status = subprocess.run(
        [doxygen, "documentation/Doxyfile"], cwd=ROOT, check=False
    ).returncode
    log = BUILD / "doxygen" / "warnings.log"
    warnings = log.read_text().count("warning:") if log.exists() else 0
    if warnings > 0:
        print(
            f"Terminated because Doxygen reported {warnings} warnings. "
            f"Fix the warnings in the file '{log}'.",
            flush=True,
        )
    elif status != 0:
        print(
            f"Terminated because Doxygen failed with the exit status {status}. "
            "Read the Doxygen output above.",
            flush=True,
        )
    return status


def main():
    arguments = build_parser().parse_args()
    stage_sources()
    status = run_doxygen()
    if status != 0:
        return status
    command = [sys.executable, "-m", "sphinx", "-W", "--keep-going", "-b", "html"]
    command += [
        "-c",
        str(DOCUMENTATION),
        "-d",
        str(BUILD / "doctrees"),
        str(SOURCE),
        str(arguments.output),
    ]
    return subprocess.run(command, check=False).returncode


if __name__ == "__main__":
    sys.exit(main())
