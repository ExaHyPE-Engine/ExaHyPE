# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
from __future__ import annotations

import argparse
import concurrent.futures
import dataclasses
import hashlib
import json
import os
import re
import shlex
import shutil
import subprocess

CPP_SUFFIXES = (
    ".c",
    ".cc",
    ".cpp",
    ".cpph",
    ".cu",
    ".cuh",
    ".cxx",
    ".h",
    ".hh",
    ".hpp",
)
PYTHON_SUFFIXES = (".py",)
STYLE_FILE = ".clang-format"

SOURCE_HIDDEN_DIRECTORIES = frozenset({".github"})
CACHE_DIRECTORIES = frozenset({"CMakeFiles", "__pycache__"})
EXTERNAL_DIRECTORIES = frozenset({"node_modules", "submodules"})
BUILD_DIRECTORY = re.compile(r"^(build|install)(-.+)?$")
APPLICATION_OUTPUT_DIRECTORY = re.compile(r"\.(build|generated|output)$")
VIRTUAL_ENVIRONMENT_MARKER = "pyvenv.cfg"
SPACK_REPOSITORY_MARKER = "repo.yaml"

PRECOMPILED_HEADER_ARGUMENTS = ("-Winvalid-pch", "-Werror")

MAX_LINES_PER_DIFF = 40
HUNK_HEADER = re.compile(r"^@@ -(?P<line>\d+)")


class ToolError(RuntimeError):
    pass


@dataclasses.dataclass(frozen=True, order=True)
class Finding:
    path: str
    line: int
    message: str

    def render(self, root: str) -> str:
        location = os.path.relpath(self.path, root)
        return (
            f"{location}:{self.line}: {self.message}"
            if self.line > 0
            else f"{location}: {self.message}"
        )


def counted(number: int, noun: str) -> str:
    return f"{number} {noun}" if number == 1 else f"{number} {noun}s"


def file_digests(paths: list[str]) -> list[bytes]:
    digests = []
    for path in paths:
        with open(path, "rb") as source:
            digests.append(hashlib.sha256(source.read()).digest())
    return digests


def first_changed_line(diff: list[str]) -> int:
    line = 0
    for text in diff[2:]:
        header = HUNK_HEADER.match(text)
        if header is not None:
            line = int(header.group("line"))
        elif text.startswith(("-", "+")):
            return max(line, 1)
        elif text.startswith(" "):
            line += 1
    return 0


def diff_excerpt(diff: list[str]) -> str:
    lines = [text.rstrip("\r\n") for text in diff]
    if len(lines) > MAX_LINES_PER_DIFF:
        remaining = counted(len(lines) - MAX_LINES_PER_DIFF, "more line")
        lines = lines[:MAX_LINES_PER_DIFF] + [f"Skipped {remaining} of the diff"]
    return "\n".join(lines)


def find_repository_root(start: str) -> str:
    directory = os.path.abspath(start)
    while not os.path.isfile(os.path.join(directory, STYLE_FILE)):
        parent = os.path.dirname(directory)
        if parent == directory:
            raise FileNotFoundError(
                f"Terminated because the file '{STYLE_FILE}' cannot be found in the folder '{start}' "
                "or above it. Run the tool inside the repository or pass --root"
            )
        directory = parent
    return directory


def is_excluded_directory(path: str) -> bool:
    name = os.path.basename(os.path.abspath(path))
    if name.startswith("."):
        return name not in SOURCE_HIDDEN_DIRECTORIES
    return (
        name in CACHE_DIRECTORIES
        or name in EXTERNAL_DIRECTORIES
        or BUILD_DIRECTORY.match(name) is not None
        or APPLICATION_OUTPUT_DIRECTORY.search(name) is not None
        or os.path.isfile(os.path.join(path, VIRTUAL_ENVIRONMENT_MARKER))
        or os.path.isfile(os.path.join(path, SPACK_REPOSITORY_MARKER))
    )


def is_source_path(root: str, path: str) -> bool:
    root_directory = os.path.abspath(root)
    relative = os.path.relpath(os.path.abspath(path), root_directory)
    if relative == os.curdir or relative.startswith(os.pardir):
        return False
    parents = relative.split(os.sep)[:-1]
    return not any(
        is_excluded_directory(os.path.join(root_directory, *parents[: depth + 1]))
        for depth in range(len(parents))
    )


def source_files(root: str, suffixes: tuple[str, ...]) -> list[str]:
    result = []
    for directory, subdirectories, files in os.walk(os.path.abspath(root)):
        subdirectories[:] = [
            name
            for name in subdirectories
            if not is_excluded_directory(os.path.join(directory, name))
        ]
        result.extend(
            os.path.join(directory, name) for name in files if name.endswith(suffixes)
        )
    return sorted(result)


def major_version(version_output: str) -> int:
    match = re.search(r"(\d+)\.\d+", version_output)
    return int(match.group(1)) if match else 0


def require_tool(name: str, min_major_version: int = 0) -> str:
    path = shutil.which(name)
    if path is None:
        raise ToolError(
            f"Terminated because the program '{name}' cannot be found. "
            "Install it with 'pip install -r requirements.txt'"
        )
    if min_major_version > 0:
        version_output = subprocess.run(
            [path, "--version"], capture_output=True, text=True, check=False
        ).stdout
        version = major_version(version_output)
        if version < min_major_version:
            raise ToolError(
                f"Terminated because the major version of '{name}' is {version}. "
                f"Update it to version {min_major_version} or newer"
            )
    return path


def run_commands(
    commands: list[list[str]], jobs: int, environment: dict[str, str] | None = None
) -> list[subprocess.CompletedProcess]:
    plain_environment = dict(os.environ if environment is None else environment)
    plain_environment.pop("FORCE_COLOR", None)
    plain_environment.pop("CLICOLOR_FORCE", None)
    plain_environment["NO_COLOR"] = "1"

    def run(command: list[str]) -> subprocess.CompletedProcess:
        return subprocess.run(
            command, capture_output=True, text=True, check=False, env=plain_environment
        )

    with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, jobs)) as executor:
        return list(executor.map(run, commands))


def positive_integer(value: str) -> int:
    number = int(value)
    if number < 1:
        raise argparse.ArgumentTypeError(
            f"Terminated because the value is {number}. Pass a positive integer"
        )
    return number


def add_common_arguments(parser: argparse.ArgumentParser) -> None:
    parser.add_argument(
        "--root",
        help=f"Repository to analyse, the closest directory above the working directory that contains {STYLE_FILE} if omitted (default: auto)",
    )
    parser.add_argument(
        "-j",
        "--jobs",
        type=positive_integer,
        default=os.cpu_count() or 1,
        help="Number of tool processes that run at the same time, one per processor if omitted (default: auto)",
    )


def resolve_root(root_argument: str | None) -> str:
    return (
        os.path.abspath(root_argument)
        if root_argument
        else find_repository_root(os.getcwd())
    )


def compilation_arguments(entry: dict) -> list[str]:
    arguments = (
        entry["arguments"] if "arguments" in entry else shlex.split(entry["command"])
    )
    result = []
    index = 0
    while index < len(arguments):
        if (
            arguments[index : index + 4 : 2] == ["-Xclang", "-Xclang"]
            and arguments[index + 1] == "-include-pch"
        ):
            index += 4
        elif arguments[index] in PRECOMPILED_HEADER_ARGUMENTS:
            index += 1
        else:
            result.append(arguments[index])
            index += 1
    return result


def write_compilation_database(
    root: str, build_directory: str, target_directory: str
) -> list[str]:
    with open(
        os.path.join(build_directory, "compile_commands.json"), encoding="utf-8"
    ) as database:
        entries = json.load(database)
    selected = {}
    for entry in entries:
        path = os.path.normpath(os.path.join(entry["directory"], entry["file"]))
        if path not in selected and is_source_path(root, path):
            selected[path] = {
                "directory": entry["directory"],
                "file": path,
                "arguments": compilation_arguments(entry),
            }
    with open(
        os.path.join(target_directory, "compile_commands.json"), "w", encoding="utf-8"
    ) as database:
        json.dump([selected[path] for path in sorted(selected)], database, indent=2)
    return sorted(selected)


CLANG_DIAGNOSTIC = re.compile(
    r"^(?P<path>[^\s:][^:]*):(?P<line>\d+):(?P<column>\d+): (?P<severity>warning|error): (?P<message>.*)$",
    re.MULTILINE,
)


def clang_findings(output: str) -> list[Finding]:
    return [
        Finding(
            os.path.normpath(match.group("path")),
            int(match.group("line")),
            f"{match.group('severity')}: {match.group('message')}",
        )
        for match in CLANG_DIAGNOSTIC.finditer(output)
    ]


RUFF_DIAGNOSTIC = re.compile(
    r"^(?P<path>[^\s:][^:]*):(?P<line>\d+):(?P<column>\d+): (?P<message>[A-Z]+\d+ .*)$",
    re.MULTILINE,
)


def ruff_findings(output: str) -> list[Finding]:
    return [
        Finding(
            os.path.abspath(match.group("path")),
            int(match.group("line")),
            match.group("message"),
        )
        for match in RUFF_DIAGNOSTIC.finditer(output)
    ]


def ruff_check(
    executable: str,
    rules: tuple[str, ...],
    ignored: tuple[str, ...],
    fix: bool,
    files: list[str],
) -> list[Finding]:
    [result] = run_commands([ruff_command(executable, rules, ignored, fix, files)], 1)
    if result.returncode not in (0, 1):
        raise ToolError(
            f"Terminated because ruff stopped with the exit code {result.returncode} "
            f"({result.stderr.strip()})"
        )
    return ruff_findings(result.stdout)


def ruff_command(
    executable: str,
    rules: tuple[str, ...],
    ignored: tuple[str, ...],
    fix: bool,
    files: list[str],
) -> list[str]:
    command = [
        executable,
        "check",
        "--no-cache",
        "--output-format",
        "concise",
        "--select",
        ",".join(rules),
    ]
    if ignored:
        command += ["--ignore", ",".join(ignored)]
    if fix:
        command.append("--fix")
    return command + files


def report(
    findings: list[Finding], root: str, noun: str, number_of_units: int, unit: str
) -> int:
    unique = sorted(set(findings))
    for finding in unique:
        print(finding.render(root))
    print(f"{counted(len(unique), noun)} in {counted(number_of_units, unit)}")
    return 1 if unique else 0
