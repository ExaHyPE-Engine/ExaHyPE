# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
from __future__ import annotations

import argparse
import ast
import os
import re
import subprocess
import sys

from postprocessing.source_tree import CPP_SUFFIXES
from postprocessing.source_tree import PYTHON_SUFFIXES
from postprocessing.source_tree import Finding
from postprocessing.source_tree import is_source_path
from postprocessing.source_tree import report
from postprocessing.source_tree import resolve_root
from postprocessing.source_tree import source_files

TEMPLATE_SUFFIX = ".jinja2"
CMAKE_SUFFIXES = (".cmake", "CMakeLists.txt")
CPP_AND_TEMPLATE_SUFFIXES = CPP_SUFFIXES + tuple(
    suffix + TEMPLATE_SUFFIX for suffix in CPP_SUFFIXES
)
CHECKED_SUFFIXES = CPP_AND_TEMPLATE_SUFFIXES + PYTHON_SUFFIXES + CMAKE_SUFFIXES

CPP_FILE_HEADER = re.compile(r"(?://.*\n)*")
SCRIPT_FILE_HEADER = re.compile(r"(?:#.*\n)*")
# Skips this file because it comes from another project and keeps its layout.
EXTERNAL_FILES = (os.path.join("cmake", "GetGitRevisionDescription.cmake"),)
LOWERCASE_NAME = re.compile(r"[a-z0-9.-]+")
FILE_NAMES = (
    (
        "lowercase letters and dashes",
        re.compile(LOWERCASE_NAME.pattern + r"|[A-Z_]+\.md"),
        (".jpg", ".md", ".mp4", ".nc", ".png", ".sh", ".svg", ".yaml", ".yml"),
    ),
    (
        "PascalCase",
        re.compile(r"[A-Z][A-Za-z0-9.]*|accelerator\.(?:h|cpp)"),
        CPP_SUFFIXES + (".cmake", ".ipynb", TEMPLATE_SUFFIX),
    ),
    ("snake_case", re.compile(r"[a-z0-9_]+\.py"), PYTHON_SUFFIXES),
)
NAMED_SUFFIXES = tuple(suffix for *_, suffixes in FILE_NAMES for suffix in suffixes)
PYTHON_PACKAGE_MARKER = "__init__.py"
EXECUTABLE_MODE = "100755"

HIGHER_LAYERS = {"tarch": ("peano4", "exahype2"), "peano4": ("exahype2",)}
INCLUDED_LAYER = re.compile(r'^\s*#\s*include\s*"(\w+)/', re.MULTILINE)
UNIT_TESTS = os.path.join("src", "unittests") + os.sep
PYTHON_API = os.path.join("api", "exahype2") + os.sep
DECLARED_NAMESPACE = re.compile(r"^namespace ([\w:]+) \{", re.MULTILINE)
DESCRIBED_NAMESPACE = re.compile(r"^ \* @namespace ([\w:]+)$", re.MULTILINE)

# Marks every inserted value of a message, because a null character never occurs in a source file.
VALUE = "\0"

EXPECTED = ("Expected ",)
TERMINATED = ("Terminated because ",)
CANNOT = ("Cannot ",)
DETECTED = ("Detected ",)
STEP = ()
CPP_MESSAGES = {
    "static_assert": EXPECTED,
    "ASSERTION": EXPECTED,
    "terminateWithError": TERMINATED,
    "triggerNonCriticalAssertion": TERMINATED,
    "LOG_ERROR": CANNOT,
    "LOG_WARNING": DETECTED,
    "LOG_INFO": STEP,
    "LOG_DEBUG": STEP,
}
PYTHON_LOG_MESSAGES = {
    "error": CANNOT,
    "warning": DETECTED,
    "info": STEP,
    "debug": STEP,
}
PYTHON_LOGGERS = frozenset({"log", "logger", "logging"})
FLAG_ACTIONS = frozenset({"store_true", "store_false", "BooleanOptionalAction"})

CPP_CALL = re.compile(r"\b(" + "|".join(CPP_MESSAGES) + r")\s*\(")
CPP_ERROR_DIRECTIVE = re.compile(r"^[ \t]*#[ \t]*error\b(.*)$", re.MULTILINE)
CMAKE_MESSAGE = re.compile(
    r"\bmessage\s*\(\s*(?:STATUS|WARNING|AUTHOR_WARNING|SEND_ERROR|FATAL_ERROR)\b"
)
STRING_WRAPPER = re.compile(r"(?:::)?std::string\s*\(\s*")

PAST_TENSE_OR_ING = re.compile(
    r"[A-Z][a-z]+(?:ed|ing)\b|(?:Built|Found|Kept|Left|Read|Ran|Sent|Set|Took|Wrote)\b"
)
LABEL_AND_VALUE = re.compile(r"[^.:]+: ?" + VALUE)
THIRD_PERSON_VERB = re.compile(r"[A-Z][a-z]+(?:-[a-z]+)?s")
# Lists the words that end like a verb in the third person, because the verb check would accept them.
NOT_A_VERB = frozenset("""
    Across Always Analysis Axis Basis Bounds Class Constants Corners Indices Options Parameters
    Radius Settings Statistics Status This Thus Units
    """.split())

IDENTIFIER = re.compile(
    r"\w+\(\)|\w::\w|:(?:attr|class|func|meth|mod):"
    r"|\b[a-z][a-z0-9]*[A-Z]\w*|\b[A-Z][a-z0-9]+[A-Z]\w*|\b_[a-z]\w*|\b[a-z]+_[a-z_]+\b"
)
# Lists the proper names with the spelling of an identifier, because the name check would report them.
PROPER_NAMES = frozenset("""
    AdaptiveCpp CMake DoF DoFs ExaGRyPE ExaHyPE ExaSeis ExaSkred GiB GitHub JupyterLab KiB LaTeX
    MiB NaN NetCDF OpenCL OpenMP ParaView PyVista TeX macOS
    """.split())
QUOTED = re.compile(r"""https?://\S+|(?<!\w)'[^'\n]*'|\\?"[^"\n]*"|`[^`\n]*`""")
OPTION_OR_FILE = re.compile(
    r"(?<!\w)--?[A-Za-z][\w-]*|\S*/\S+|\b[\w.-]+\.[a-z]\w{1,6}\b"
)
LOWERCASE_DIMENSION = re.compile(r"\b[23]d\b")
SENTENCE_END = re.compile(r"[.!?]\s+[A-Z]")


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Checks the files, the documentation strings and the messages of the repository "
        "against the conventions"
    )
    parser.add_argument(
        "folders",
        nargs="*",
        help="Folders or files to check, the whole repository if omitted (default: all)",
    )
    parser.add_argument(
        "--root",
        help="Repository to analyse, the closest directory above the working directory that "
        "contains .clang-format if omitted (default: auto)",
    )
    return parser


def line_of(text: str, offset: int) -> int:
    return text.count("\n", 0, offset) + 1


CPP_TOKEN = re.compile(
    r"(?P<jinja>\{\{.*?\}\}|\{%.*?%\}|\{#.*?#\})"
    r"|(?P<comment>//[^\n]*|/\*.*?\*/)"
    r'|(?P<raw>R"(?P<delimiter>[^(\s]*)\(.*?\)(?P=delimiter)")'
    r'|(?P<string>"(?:[^"\\\n]|\\.)*")'
    r"|(?P<character>(?<![0-9A-Za-z_])'(?:[^'\\\n]|\\.)+')",
    re.DOTALL,
)
CMAKE_TOKEN = re.compile(
    r'(?P<comment>#[^\n]*)|(?P<string>"(?:[^"\\]|\\.)*")', re.DOTALL
)


def blank(token: str, keep_quotes: bool) -> str:
    spaces = re.sub(r"[^\n]", " ", token)
    return token[0] + spaces[1:-1] + token[-1] if keep_quotes else spaces


def code_only(text: str, token: re.Pattern[str], templates: bool) -> str:
    def replace(match: re.Match[str]) -> str:
        if match.lastgroup == "jinja" or match.group(0).startswith(("{{", "{%", "{#")):
            if not templates:
                return match.group(0)[0] + code_only(match.group(0)[1:], token, False)
            # Replaces an inserted expression by a name, because white space in its place would turn a
            # reference into an operator.
            if match.group(0).startswith("{{"):
                return re.sub(r"[^\n]", "X", match.group(0))
            return blank(match.group(0), False)
        quoted = match.group(0)[-1] in "\"'" and match.group("comment") is None
        return blank(match.group(0), quoted)

    return token.sub(replace, text)


def closing_parenthesis(code: str, opening: int) -> int:
    depth = 0
    for offset in range(opening, len(code)):
        if code[offset] == "(":
            depth += 1
        elif code[offset] == ")":
            depth -= 1
            if depth == 0:
                return offset
    return len(code)


def call_arguments(code: str, opening: int) -> list[tuple[int, int]]:
    end = closing_parenthesis(code, opening)
    arguments = []
    start = opening + 1
    depth = 0
    for offset in range(start, end):
        if code[offset] in "([{":
            depth += 1
        elif code[offset] in ")]}":
            depth -= 1
        elif code[offset] == "," and depth == 0:
            arguments.append((start, offset))
            start = offset + 1
    return [*arguments, (start, end)]


def composed_message(text: str, code: str, start: int, end: int) -> str | None:
    parts = []
    offset = start
    while offset < end:
        wrapper = STRING_WRAPPER.match(code, offset, end)
        if wrapper is not None and code.startswith('"', wrapper.end()):
            closing = closing_parenthesis(code, code.index("(", offset))
            parts.append(composed_message(text, code, wrapper.end(), closing) or "")
            offset = closing + 1
        elif code[offset] == '"':
            closing = code.index('"', offset + 1)
            parts.append(text[offset + 1 : closing])
            offset = closing + 1
        elif code[offset] == "(":
            parts.append(VALUE)
            offset = closing_parenthesis(code, offset) + 1
        else:
            if code[offset].isalnum() or code[offset] in "_'":
                parts.append(VALUE)
            offset += 1
    message = re.sub(VALUE + "+", VALUE, "".join(parts))
    message = re.sub(r"\{\{.*?\}\}", VALUE, message)
    return message if re.search(r"[A-Za-z]", message) else None


def contains_identifier(text: str) -> bool:
    plain = OPTION_OR_FILE.sub(" ", QUOTED.sub(" ", text))
    return any(
        match.group(0) not in PROPER_NAMES for match in IDENTIFIER.finditer(plain)
    )


def wording_faults(text: str) -> list[str]:
    faults = []
    if contains_identifier(text):
        faults.append("contains a name of the code")
    if LOWERCASE_DIMENSION.search(text):
        faults.append("writes a dimension with a lowercase letter")
    return faults


def ends_with_full_stop(message: str) -> bool:
    return message.replace("\\n", " ").rstrip().rstrip("\"'`)").endswith(".")


def message_faults(message: str, openings: tuple[str, ...]) -> list[str]:
    if openings:
        faults = (
            []
            if message.startswith(openings)
            else [f"starts without '{openings[0].strip()}'"]
        )
    elif LABEL_AND_VALUE.match(message) or not message[0].isalpha():
        return []
    elif PAST_TENSE_OR_ING.match(message):
        faults = []
    else:
        faults = ["starts without the past tense or the -ing form"]
    if ends_with_full_stop(message):
        faults.append("ends with a full stop")
    return faults + wording_faults(message)


def starts_with_verb(text: str) -> bool:
    words = text.split()
    first = words[0].rstrip(",:;") if words else ""
    return THIRD_PERSON_VERB.fullmatch(first) is not None and first not in NOT_A_VERB


def documentation_faults(text: str) -> list[str]:
    faults = []
    if not starts_with_verb(text):
        faults.append("starts without a verb in the third person")
    if not text.rstrip().endswith("."):
        faults.append("ends without a full stop")
    if SENTENCE_END.search(text):
        faults.append("has more than one sentence")
    return faults + wording_faults(text)


def quote(text: str) -> str:
    line = " ".join(text.replace(VALUE, "...").split())
    return line if len(line) <= 90 else line[:87] + "..."


def text_findings(
    path: str, line: int, kind: str, text: str, faults: list[str]
) -> list[Finding]:
    return [
        Finding(path, line, f"Detected a {kind} that {fault}: {quote(text)}")
        for fault in faults
    ]


def cpp_message_findings(path: str, text: str, code: str) -> list[Finding]:
    findings = []
    for call in CPP_CALL.finditer(code):
        place = call.group(1)
        arguments = call_arguments(code, call.end() - 1)
        if place == "static_assert":
            arguments = arguments[-1:]
        elif place == "ASSERTION":
            arguments = arguments[1:]
        elif place in ("terminateWithError", "triggerNonCriticalAssertion"):
            arguments = arguments[:1]
        else:
            arguments = [(call.end(), closing_parenthesis(code, call.end() - 1))]
        for start, end in arguments:
            literal = code[start:end].lstrip().startswith('"')
            if place in ("static_assert", "ASSERTION") and not literal:
                continue
            message = composed_message(text, code, start, end)
            if message is not None:
                findings += text_findings(
                    path,
                    line_of(text, call.start()),
                    "message",
                    message,
                    message_faults(message, CPP_MESSAGES[place]),
                )
    for directive in CPP_ERROR_DIRECTIVE.finditer(code):
        message = text[directive.start(1) : directive.end(1)].strip().strip('"')
        findings += text_findings(
            path,
            line_of(text, directive.start()),
            "message",
            message,
            message_faults(message, EXPECTED),
        )
    return findings


DOXYGEN_BLOCK = re.compile(r"/\*\*(?!\*|/)(.*?)\*/", re.DOTALL)
DOXYGEN_COMMAND = re.compile(r"^\s*[@\\](?:file|namespace|class|struct)\b[^\n]*\n?")


def doxygen_findings(path: str, text: str) -> list[Finding]:
    findings = []
    for block in DOXYGEN_BLOCK.finditer(text):
        line = line_of(text, block.start())
        if "\n" not in block.group(1):
            findings.append(Finding(path, line, "Detected a Doxygen block on one line"))
        content = re.sub(r"^[ \t]*\*[ \t]?", "", block.group(1), flags=re.MULTILINE)
        content = DOXYGEN_COMMAND.sub("", content).strip()
        # Skips a block that a template fills, because its text comes from the docstrings of the
        # code generator.
        if content and "{%" not in content:
            findings += text_findings(
                path,
                line,
                "documentation string",
                content,
                documentation_faults(content),
            )
    return findings


CPP_PATTERNS = (
    (
        re.compile(r"&&(?=\s)(?<=\s&&)|\|\||!(?!=)"),
        "Detected an operator in place of not, and or or",
    ),
    (re.compile(r"\busing\s+namespace\b"), "Detected a using directive"),
    (
        re.compile(r"\bnamespace\s+(?:\w+::)*(?:detail|internal)\b"),
        "Detected a namespace detail or internal",
    ),
    (re.compile(r"\bthrow\b"), "Detected a thrown exception"),
    (
        re.compile(r"\bvirtual\b[^;{}]*\boverride\b"),
        "Detected an override that is marked as virtual",
    ),
)
APPLICATION_FOLDERS = ("applications", "examples", "tutorials")
BACKEND_SWITCH = re.compile(
    r"\b(?:COMPILE_IF_ON_DEVICE|COMPILE_IF_ON_HOST|DEVICE_VARIABLE)\b"
)


def cpp_findings(root: str, path: str, text: str) -> list[Finding]:
    code = code_only(text, CPP_TOKEN, path.endswith(TEMPLATE_SUFFIX))
    findings = [
        Finding(path, line_of(code, match.start()), message)
        for pattern, message in CPP_PATTERNS
        for match in pattern.finditer(code)
    ]
    folders = os.path.relpath(path, root).split(os.sep)
    if folders[0] in APPLICATION_FOLDERS:
        findings += [
            Finding(
                path,
                line_of(code, match.start()),
                "Detected a switch between CPU and GPU",
            )
            for match in BACKEND_SWITCH.finditer(code)
        ]
    if folders[0] == "src":
        higher_layers = HIGHER_LAYERS.get(folders[1], ())
        findings += [
            Finding(
                path,
                line_of(text, match.start(1)),
                f"Detected an include of a header of the higher layer {match.group(1)}",
            )
            for match in INCLUDED_LAYER.finditer(text)
            if match.group(1) in higher_layers
        ]
    return (
        findings + cpp_message_findings(path, text, code) + doxygen_findings(path, text)
    )


def python_message(node: ast.expr) -> str | None:
    if isinstance(node, ast.Constant):
        return node.value if isinstance(node.value, str) else VALUE
    if isinstance(node, ast.JoinedStr):
        return "".join(python_message(value) or VALUE for value in node.values)
    if isinstance(node, ast.BinOp) and isinstance(node.op, ast.Add):
        return (python_message(node.left) or VALUE) + (
            python_message(node.right) or VALUE
        )
    if isinstance(node, ast.BinOp) and isinstance(node.op, ast.Mod):
        return re.sub(r"%[a-z]", VALUE, python_message(node.left) or VALUE)
    if (
        isinstance(node, ast.Call)
        and isinstance(node.func, ast.Attribute)
        and node.func.attr == "format"
    ):
        return re.sub(r"\{[^{}]*\}", VALUE, python_message(node.func.value) or VALUE)
    return VALUE


def called_name(node: ast.expr) -> str:
    if isinstance(node, ast.Attribute):
        return node.attr
    return node.id if isinstance(node, ast.Name) else ""


def python_openings(call: ast.Call) -> tuple[str, ...] | None:
    name = called_name(call.func)
    owner = called_name(call.func.value) if isinstance(call.func, ast.Attribute) else ""
    if (owner, name) == ("sys", "exit") or (owner, name) == ("parser", "error"):
        return TERMINATED
    if owner.lstrip("_") in PYTHON_LOGGERS:
        return PYTHON_LOG_MESSAGES.get(name)
    return DETECTED if (owner, name) == ("warnings", "warn") else None


def help_text_findings(path: str, call: ast.Call) -> list[Finding]:
    keywords = {keyword.arg: keyword.value for keyword in call.keywords}
    name = called_name(call.func)
    findings = []
    if name == "add_argument" and "help" in keywords:
        text = python_message(keywords["help"]) or ""
        action = keywords.get("action")
        flag = (
            action.value
            if isinstance(action, ast.Constant)
            else called_name(action) if action is not None else ""
        ) in FLAG_ACTIONS
        faults = ["ends with a full stop"] if text.rstrip().endswith(".") else []
        if flag and not starts_with_verb(text):
            faults.append("starts a flag without a verb in the third person")
        findings += text_findings(
            path, keywords["help"].lineno, "help text", text, faults
        )
    if name == "ArgumentParser" and "description" in keywords:
        text = python_message(keywords["description"]) or ""
        if text.strip(VALUE):
            faults = (
                []
                if starts_with_verb(text)
                else ["starts without a verb in the third person"]
            )
            findings += text_findings(
                path, keywords["description"].lineno, "description", text, faults
            )
    return findings


def python_findings(root: str, path: str, text: str) -> list[Finding]:
    try:
        tree = ast.parse(text, path)
    except SyntaxError as error:
        message = f'Cannot parse the file. The parser reports "{error.msg}"'
        return [Finding(path, error.lineno or 0, message)]
    findings = []
    if (
        os.path.relpath(path, root).startswith(PYTHON_API)
        and ast.get_docstring(tree) is None
    ):
        findings.append(Finding(path, 0, "Add a docstring that describes the module"))
    for node in ast.walk(tree):
        if isinstance(
            node, (ast.Module, ast.ClassDef, ast.FunctionDef, ast.AsyncFunctionDef)
        ):
            docstring = ast.get_docstring(node)
            if docstring:
                findings += text_findings(
                    path,
                    node.body[0].lineno,
                    "documentation string",
                    docstring,
                    documentation_faults(docstring),
                )
        if isinstance(node, ast.Raise) and node.exc is not None:
            raised = node.exc.func if isinstance(node.exc, ast.Call) else node.exc
            if called_name(raised) in ("Exception", "BaseException"):
                findings.append(
                    Finding(
                        path,
                        node.lineno,
                        "Detected an exception of the general class",
                    )
                )
        message = None
        openings = None
        if isinstance(node, ast.Raise) and isinstance(node.exc, ast.Call):
            message = python_message(node.exc.args[0]) if node.exc.args else None
            openings = TERMINATED
        elif isinstance(node, ast.Assert) and node.msg is not None:
            message = python_message(node.msg)
            openings = EXPECTED
        elif isinstance(node, ast.Call):
            findings += help_text_findings(path, node)
            openings = python_openings(node)
            message = python_message(node.args[0]) if node.args else None
            # Marks the placeholders as values, because the logging module fills them later.
            message = re.sub(r"%[a-z]", VALUE, message) if message else None
        if openings is not None and message and re.search(r"[A-Za-z]", message):
            findings += text_findings(
                path, node.lineno, "message", message, message_faults(message, openings)
            )
    return findings


def cmake_findings(path: str, text: str) -> list[Finding]:
    code = code_only(text, CMAKE_TOKEN, False)
    findings = []
    for call in CMAKE_MESSAGE.finditer(code):
        end = closing_parenthesis(code, code.index("(", call.start()))
        message = composed_message(text, code, call.end(), end)
        if message is None:
            continue
        faults = ["ends with a full stop"] if message.rstrip().endswith(".") else []
        if LOWERCASE_DIMENSION.search(message):
            faults.append("writes a dimension with a lowercase letter")
        findings += text_findings(
            path, line_of(text, call.start()), "message", message, faults
        )
    return findings


REDUNDANT_BLANK_LINES = (
    (re.compile(r"\n\n(\n)"), "Detected two blank lines in a row"),
    (
        re.compile(r"(?<!\{)\{\n(\n)"),
        "Detected a blank line after an opening brace",
    ),
    (
        re.compile(r"\n(\n)[ \t]*\}(?!\})"),
        "Detected a blank line before a closing brace",
    ),
)


def layout_findings(path: str, text: str) -> list[Finding]:
    if not text:
        return []
    findings = []
    cpp = path.endswith(CPP_AND_TEMPLATE_SUFFIXES)
    start = (CPP_FILE_HEADER if cpp else SCRIPT_FILE_HEADER).match(text).end()
    rest = text[start:]
    first_line = line_of(text, start)
    name = os.path.basename(path).removesuffix(TEMPLATE_SUFFIX)
    if name.endswith(".h") and not rest.startswith("#pragma once\n"):
        findings.append(
            Finding(path, first_line, "Add #pragma once directly below the file header")
        )
    if name.endswith(".h") and re.match(r"#pragma once\n(?!\n|\{%|\Z)", rest):
        findings.append(
            Finding(path, first_line + 1, "Add a blank line below #pragma once")
        )
    if name.endswith(".cpph") and rest and not rest.startswith(("\n", "{%")):
        findings.append(
            Finding(path, first_line, "Add a blank line below the file header")
        )
    if name.endswith(".cpp") and rest.startswith("\n"):
        findings.append(
            Finding(path, first_line, "Detected a blank line after the file header")
        )
    if (
        name.endswith(PYTHON_SUFFIXES)
        and rest.startswith("\n")
        and not re.match(r"\n\n(?:@|async def |class |def )", rest)
    ):
        findings.append(
            Finding(path, first_line, "Detected a blank line after the file header")
        )
    if not text.endswith("\n") or text.endswith("\n\n"):
        findings.append(
            Finding(
                path, line_of(text, len(text)), "End the file with exactly one newline"
            )
        )
    for number, line in enumerate(text.split("\n"), start=1):
        if line != line.rstrip():
            findings.append(
                Finding(path, number, "Detected white space at the end of the line")
            )
        if "\t" in line:
            findings.append(Finding(path, number, "Detected a tab"))
    if not path.endswith(PYTHON_SUFFIXES):
        findings += [
            Finding(path, line_of(text, match.start(1)), message)
            for pattern, message in REDUNDANT_BLANK_LINES
            for match in pattern.finditer(text)
        ]
    return findings


def folder_findings(root: str, files: list[str]) -> list[Finding]:
    folders = set()
    for path in files:
        directory = os.path.dirname(path)
        while directory.startswith(root + os.sep):
            folders.add(directory)
            directory = os.path.dirname(directory)
    # Skips a Python package, because the name in an import statement cannot contain a dash.
    return [
        Finding(
            folder, 0, "Detected a folder name outside lowercase letters and dashes"
        )
        for folder in folders
        if LOWERCASE_NAME.fullmatch(os.path.basename(folder)) is None
        and not os.path.isfile(os.path.join(folder, PYTHON_PACKAGE_MARKER))
    ]


def name_findings(files: list[str]) -> list[Finding]:
    return [
        Finding(path, 0, f"Detected a file name outside {style}")
        for style, pattern, suffixes in FILE_NAMES
        for path in files
        if path.endswith(suffixes) and pattern.fullmatch(os.path.basename(path)) is None
    ]


def namespace_findings(root: str) -> list[Finding]:
    declared = {}
    described = set()
    for path in source_files(os.path.join(root, "src"), (".h",)):
        if os.path.relpath(path, root).startswith(UNIT_TESTS):
            continue
        with open(path, encoding="utf-8", errors="replace") as source:
            text = source.read()
        described.update(DESCRIBED_NAMESPACE.findall(text))
        for namespace in DECLARED_NAMESPACE.findall(text):
            declared.setdefault(namespace, path)
    return [
        Finding(
            path, 0, f"Add a @namespace block that describes the namespace {namespace}"
        )
        for namespace, path in declared.items()
        if namespace not in described
    ]


def mode_findings(root: str) -> list[Finding]:
    listing = subprocess.run(
        ["git", "-C", root, "ls-files", "--stage", "-z"],
        capture_output=True,
        text=True,
        check=False,
    )
    findings = []
    for entry in filter(None, listing.stdout.split("\0")):
        attributes, path = entry.split("\t", 1)
        if attributes.startswith(EXECUTABLE_MODE):
            findings.append(
                Finding(os.path.join(root, path), 0, "Detected the executable bit")
            )
    return findings


def ignored_files(root: str, files: list[str]) -> set[str]:
    result = subprocess.run(
        ["git", "-C", root, "check-ignore", "--stdin", "-z"],
        input="\0".join(files),
        capture_output=True,
        text=True,
        check=False,
    )
    return set(result.stdout.split("\0"))


def file_findings(root: str, path: str, text: str) -> list[Finding]:
    findings = layout_findings(path, text)
    if path.endswith(CPP_AND_TEMPLATE_SUFFIXES):
        findings += cpp_findings(root, path, text)
    elif path.endswith(PYTHON_SUFFIXES):
        findings += python_findings(root, path, text)
    else:
        findings += cmake_findings(path, text)
    return findings


def main() -> None:
    args = build_parser().parse_args()
    try:
        root = resolve_root(args.root)
    except FileNotFoundError as error:
        print(error)
        sys.exit(2)
    selected = [os.path.abspath(folder) for folder in args.folders] or [root]

    def is_selected(path: str) -> bool:
        return any(
            path == folder or path.startswith(folder.rstrip(os.sep) + os.sep)
            for folder in selected
        )

    named = [
        path
        for path in source_files(root, CHECKED_SUFFIXES + NAMED_SUFFIXES)
        if is_selected(path)
    ]
    ignored = ignored_files(root, named)
    named = [path for path in named if path not in ignored]
    files = [
        path
        for path in named
        if path.endswith(CHECKED_SUFFIXES)
        and os.path.relpath(path, root) not in EXTERNAL_FILES
    ]
    findings = folder_findings(root, named) + name_findings(named)
    findings += [
        finding
        for finding in mode_findings(root) + namespace_findings(root)
        if is_selected(finding.path) and is_source_path(root, finding.path)
    ]
    for path in files:
        with open(path, encoding="utf-8", errors="replace", newline="") as source:
            findings += file_findings(root, path, source.read())
    sys.exit(report(findings, root, "convention finding", len(files), "file"))


if __name__ == "__main__":
    main()
