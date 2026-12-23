# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import argparse
import json
import os
import subprocess
import sys
import tempfile

from pathlib import Path

from case_runner import run_case

REPOSITORY = Path(__file__).resolve().parents[1]

NOTEBOOKS = [
    "tutorials/01-acoustic/AcousticWaves.ipynb",
    "tutorials/02-shallow-water/ShallowWater.ipynb",
    "tutorials/03-euler/Euler.ipynb",
    "tutorials/04-limiting/EulerShock.ipynb",
    "tutorials/05-elastic/ElasticWaves.ipynb",
]


def build_cells(notebook):
    cells = []
    for cell in json.loads(notebook.read_text(encoding="utf-8"))["cells"]:
        if cell["cell_type"] == "code":
            cells.append("".join(cell["source"]))
            if "generate_and_build(" in cells[-1]:
                return cells
    raise ValueError(
        f"Terminated because the notebook '{notebook}' contains 0 code cells that generate and build the "
        "application. Generate and build the application in a code cell of the notebook"
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(
        epilog=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument(
        "--build-only", action="store_true", help="Runs the cells up to the build"
    )
    options, notebook_arguments = parser.parse_known_args()
    environment = dict(os.environ, PYTHONPATH=str(REPOSITORY / "api"), MPLBACKEND="Agg")
    failures = []
    for notebook in NOTEBOOKS:
        print("=== " + notebook, flush=True)
        path = REPOSITORY / notebook
        try:
            with tempfile.TemporaryDirectory() as scratch:
                script = path
                if options.build_only:
                    script = Path(scratch) / "build.ipy"
                    script.write_text(
                        "\n\n".join(build_cells(path)) + "\n", encoding="utf-8"
                    )
                run_case(
                    ["ipython", str(script), "--"] + notebook_arguments,
                    path.parent,
                    environment,
                )
        except (subprocess.SubprocessError, OSError, ValueError) as error:
            print(error, flush=True)
            failures.append(notebook)
    for notebook in failures:
        print("Failed: " + notebook)
    sys.exit(1 if failures else 0)
