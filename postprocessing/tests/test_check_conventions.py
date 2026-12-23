# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import os
import subprocess
import unittest

from postprocessing.check_conventions import file_findings
from postprocessing.check_conventions import folder_findings
from postprocessing.check_conventions import message_faults
from postprocessing.check_conventions import name_findings
from postprocessing.check_conventions import namespace_findings
from postprocessing.tests.repository_fixture import TemporaryRepository

ROOT = "/repo"
CPP_HEADER = "// A licence line.\n// Another licence line.\n"
PYTHON_HEADER = CPP_HEADER.replace("//", "#")


def messages(path, text):
    return [
        (finding.line, finding.message)
        for finding in file_findings(ROOT, os.path.join(ROOT, path), text)
    ]


def cpp(text):
    return messages("src/tarch/A.cpp", CPP_HEADER + text)


def python(text):
    return messages("api/a.py", PYTHON_HEADER + text)


class LayoutTest(unittest.TestCase):
    def test_the_first_lines_of_each_kind_of_file_are_checked(self):
        self.assertEqual(
            messages("src/tarch/A.h", CPP_HEADER + "#pragma once\n\nint f();\n"), []
        )
        self.assertEqual(
            messages("src/tarch/A.h", CPP_HEADER + "\n#pragma once\n\nint f();\n"),
            [(3, "Add #pragma once directly below the file header")],
        )
        self.assertEqual(
            messages("src/tarch/A.h", CPP_HEADER + "#pragma once\nint f();\n"),
            [(4, "Add a blank line below #pragma once")],
        )
        self.assertEqual(
            messages("src/tarch/A.cpph", CPP_HEADER + "int f();\n"),
            [(3, "Add a blank line below the file header")],
        )
        self.assertEqual(
            messages("src/tarch/A.cpph", CPP_HEADER + '#include "tarch/B.h"\n'),
            [(3, "Add a blank line below the file header")],
        )
        self.assertEqual(cpp('#include "A.h"\n'), [])
        fault = "Detected a blank line after the file header"
        self.assertEqual(cpp('\n#include "A.h"\n'), [(3, fault)])
        self.assertEqual(python("\nimport os\n"), [(3, fault)])
        self.assertEqual(python("\n\ndef f():\n    return 1\n"), [])

    def test_redundant_blank_lines_are_reported(self):
        text = "namespace {\n\n  int a;\n\n\n  int b;\n\n} // namespace\n"
        self.assertEqual(
            sorted(cpp(text)),
            [
                (4, "Detected a blank line after an opening brace"),
                (7, "Detected two blank lines in a row"),
                (9, "Detected a blank line before a closing brace"),
            ],
        )

    def test_a_blank_line_before_an_else_branch_is_reported(self):
        self.assertEqual(
            cpp("if (a) {\n  f();\n\n} else {\n  g();\n}\n"),
            [(5, "Detected a blank line before a closing brace")],
        )

    def test_white_space_at_the_end_of_lines_and_files_is_reported(self):
        self.assertEqual(
            sorted(cpp("int a; \n\tint b;")),
            [
                (3, "Detected white space at the end of the line"),
                (4, "Detected a tab"),
                (4, "End the file with exactly one newline"),
            ],
        )

    def test_a_folder_in_snake_case_is_reported_unless_it_is_a_python_package(self):
        repository = TemporaryRepository()
        self.addCleanup(repository.cleanup)
        package = [
            repository.write("a_package/__init__.py", ""),
            repository.write("a_package/a.py", ""),
        ]
        self.assertEqual(folder_findings(repository.root, package), [])
        other = repository.write("static_amr/A.h", "")
        self.assertEqual(
            [
                os.path.basename(finding.path)
                for finding in folder_findings(repository.root, [other])
            ],
            ["static_amr"],
        )

    def test_a_file_name_in_the_wrong_style_for_its_kind_is_reported(self):
        accepted = [
            "logo-dark.png",
            "tohoku-bathymetry.nc",
            "retry.sh",
            ".readthedocs.yaml",
            "cpp-conventions.md",
            "CODE_OF_CONDUCT.md",
            "Solver.h",
            "SolverBase.cpp.jinja2",
            "PeanoTarget.cmake",
            "Euler.ipynb",
            "__init__.py",
            "free_stream.py",
            "CMakeLists.txt",
        ]
        self.assertEqual(name_findings(accepted), [])
        rejected = {
            "Logo.png": "lowercase letters and dashes",
            "dam_break.png": "lowercase letters and dashes",
            "TohokuBathymetry.nc": "lowercase letters and dashes",
            "build_image.sh": "lowercase letters and dashes",
            "Projection.md": "lowercase letters and dashes",
            "solver.h": "PascalCase",
            "Wave_Speed.cpph": "PascalCase",
            "solverBase.cpp.jinja2": "PascalCase",
            "peanoTarget.cmake": "PascalCase",
            "dam-break.ipynb": "PascalCase",
            "LOH1.py": "snake_case",
            "free-stream.py": "snake_case",
        }
        self.assertEqual(
            {finding.path: finding.message for finding in name_findings(rejected)},
            {
                path: f"Detected a file name outside {style}"
                for path, style in rejected.items()
            },
        )


class CppTest(unittest.TestCase):
    def test_operators_are_reported_and_rvalue_references_pass(self):
        fault = "Detected an operator in place of not, and or or"
        self.assertEqual(cpp("bool c = a && b;\n"), [(3, fault)])
        self.assertEqual(cpp("bool c = !a;\n"), [(3, fault)])
        self.assertEqual(cpp("void f(A&& a); // a && b\nbool c = a != b;\n"), [])
        self.assertEqual(
            messages(
                "api/a.h.jinja2",
                CPP_HEADER
                + "#pragma once\n{% if A != B %}\n{{A}}({{A}}&& other);\n{% endif %}\n",
            ),
            [],
        )

    def test_exceptions_and_namespaces_are_reported(self):
        self.assertEqual(cpp("throw 1;\n"), [(3, "Detected a thrown exception")])
        self.assertEqual(
            cpp("using namespace std;\n"), [(3, "Detected a using directive")]
        )
        self.assertEqual(
            cpp("namespace tarch::detail {}\n"),
            [(3, "Detected a namespace detail or internal")],
        )

    def test_a_lower_layer_never_includes_a_higher_one(self):
        self.assertEqual(
            cpp('#include "peano4/Loop.h"\n'),
            [(3, "Detected an include of a header of the higher layer peano4")],
        )

    def test_an_application_never_distinguishes_cpu_and_gpu(self):
        text = CPP_HEADER + "COMPILE_IF_ON_HOST(f();)\n"
        self.assertEqual(
            messages("applications/euler/A.cpp", text),
            [(3, "Detected a switch between CPU and GPU")],
        )
        self.assertEqual(messages("src/tarch/A.cpp", text), [])


class MessageTest(unittest.TestCase):
    def test_the_place_decides_the_opening(self):
        for text in (
            'static_assert(A < 2, "Expected a small number");\n',
            'ASSERTION(a < b, "Expected a small number", a, b);\n',
            "ASSERTION(a < b, a, b);\n",
            'tarch::terminateWithError("Terminated because " + toString(a, "b") + " is 3");\n',
            "terminateWithError(message);\n",
            'LOG_ERROR("Cannot open the file \'" << name << "\'");\n',
            'LOG_ERROR("Cannot open the file. " << reason);\n',
            'LOG_WARNING("Detected " << n << " open messages");\n',
            'LOG_INFO("Read " << n << " lines");\n',
            'LOG_INFO("Writing the snapshot");\n',
            'LOG_INFO("Cells: " << n);\n',
            '#error "Expected a C++20 compiler"\n',
        ):
            with self.subTest(text=text):
                self.assertEqual(cpp(text), [])

    def test_another_opening_is_reported(self):
        for text, opening in (
            ('static_assert(A < 2, "Use a small number");\n', "'Expected'"),
            ('terminateWithError("Use a number");\n', "'Terminated because'"),
            (
                'terminateWithError(std::string("Use ") + a);\n',
                "'Terminated because'",
            ),
            ('LOG_ERROR("Found a fault");\n', "'Cannot'"),
            ('LOG_WARNING("Running slower");\n', "'Detected'"),
            (
                'LOG_INFO("Copy " << n << " bytes");\n',
                "the past tense or the -ing form",
            ),
        ):
            with self.subTest(text=text):
                [(line, message)] = cpp(text)
                self.assertEqual(line, 3)
                self.assertIn(
                    f"Detected a message that starts without {opening}: ", message
                )

    def test_a_message_ends_without_a_full_stop(self):
        self.assertEqual(message_faults("Expected a number", ("Expected ",)), [])
        self.assertEqual(
            message_faults("Expected a number.", ("Expected ",)),
            ["ends with a full stop"],
        )

    def test_a_message_contains_plain_words(self):
        fault = "contains a name of the code"
        for text in ("getValue", "f()", "tarch::Lock", "patch_size"):
            with self.subTest(text=text):
                self.assertEqual(
                    message_faults(f"Expected {text} here", ("Expected ",)), [fault]
                )
        for text in ("ExaHyPE", "--dpi", "'patch_size'", "solutions/a_b.vtu", "2D"):
            with self.subTest(text=text):
                self.assertEqual(
                    message_faults(f"Expected {text} here", ("Expected ",)), []
                )
        self.assertEqual(
            message_faults("Expected a 2d grid", ("Expected ",)),
            ["writes a dimension with a lowercase letter"],
        )

    def test_python_messages_follow_the_same_table(self):
        self.assertEqual(
            python('raise ValueError(f"Terminated because {a} is negative")\n'), []
        )
        self.assertEqual(python("raise ValueError(name)\nraise StopIteration\n"), [])
        self.assertEqual(
            python('raise ValueError("Pass a number")\n'),
            [
                (
                    3,
                    "Detected a message that starts without 'Terminated because': Pass a number",
                )
            ],
        )
        self.assertEqual(python('log.info("Wrote the file %s", name)\n'), [])
        self.assertEqual(
            python('log.warning("Found %s", name)\n'),
            [(3, "Detected a message that starts without 'Detected': Found ...")],
        )

    def test_python_raises_a_specific_exception(self):
        expected = [(3, "Detected an exception of the general class")]
        self.assertEqual(python("raise Exception(name)\n"), expected)
        self.assertEqual(python("raise Exception\n"), expected)
        self.assertEqual(
            python("try:\n    f()\nexcept Exception:\n    raise\n"),
            [],
        )

    def test_a_cmake_message_ends_without_a_full_stop(self):
        self.assertEqual(
            messages(
                "cmake/A.cmake",
                PYTHON_HEADER
                + 'message(STATUS "Using ${A}")\nmessage(STATUS "Using A.")\n',
            ),
            [(4, "Detected a message that ends with a full stop: Using A.")],
        )


class DocumentationStringTest(unittest.TestCase):
    def test_a_sentence_that_starts_with_a_verb_passes(self):
        self.assertEqual(
            cpp("/**\n * Advances a patch by one time step.\n */\nvoid f();\n"), []
        )
        self.assertEqual(python('"""Plots the error norms."""\n'), [])

    def test_faults_are_reported(self):
        for text, fault in (
            ("The time step.", "starts without a verb in the third person"),
            ("Returns the time step", "ends without a full stop"),
            ("Returns a step. Stops it.", "has more than one sentence"),
            ("Returns the value of getStep().", "contains a name of the code"),
        ):
            with self.subTest(text=text):
                expected = f"Detected a documentation string that {fault}: {text}"
                self.assertEqual(cpp(f"/**\n * {text}\n */\n"), [(3, expected)])
                self.assertEqual(python(f'"""{text}"""\n'), [(3, expected)])

    def test_a_doxygen_block_on_one_line_is_reported(self):
        self.assertEqual(
            cpp("/** Returns the time step. */\n"),
            [(3, "Detected a Doxygen block on one line")],
        )

    def test_a_module_without_a_docstring_is_reported_only_in_the_python_api(self):
        text = PYTHON_HEADER + "import os\n"
        self.assertEqual(
            messages("api/exahype2/a.py", text),
            [(0, "Add a docstring that describes the module")],
        )
        self.assertEqual(messages("postprocessing/a.py", text), [])

    def test_a_namespace_is_reported_until_one_header_describes_it(self):
        repository = TemporaryRepository()
        self.addCleanup(repository.cleanup)
        first = repository.write("src/tarch/la/A.h", "namespace tarch::la {\n}\n")
        repository.write("src/tarch/la/B.h", "namespace tarch::la {\n}\n")
        repository.write("src/unittests/C.h", "namespace tarch::unittests {\n}\n")
        self.assertEqual(
            [
                (finding.path, finding.message)
                for finding in namespace_findings(repository.root)
            ],
            [
                (
                    first,
                    "Add a @namespace block that describes the namespace tarch::la",
                )
            ],
        )
        repository.write(
            "src/tarch/la/Vector.h",
            "/**\n * @namespace tarch::la\n *\n * Contains the vectors.\n */\n",
        )
        self.assertEqual(namespace_findings(repository.root), [])

    def test_help_texts_end_without_a_full_stop_and_a_flag_starts_with_a_verb(self):
        self.assertEqual(
            python(
                'parser.add_argument("--dpi", help="Resolution (default: 200)")\n'
                'parser.add_argument("--fix", action="store_true", help="Applies the fixes")\n'
            ),
            [],
        )
        self.assertEqual(
            python(
                'parser.add_argument("--dpi", help="Resolution.")\n'
                'parser.add_argument("--fix", action="store_true", help="Apply the fixes")\n'
            ),
            [
                (
                    3,
                    "Detected a help text that ends with a full stop: Resolution.",
                ),
                (
                    4,
                    "Detected a help text that starts a flag without a verb in the third person: Apply the fixes",
                ),
            ],
        )


class CheckConventionsScriptTest(unittest.TestCase):
    def setUp(self):
        self.repository = TemporaryRepository()
        self.repository.write("src/tarch/A.h", CPP_HEADER + "#pragma once\n")

    def tearDown(self):
        self.repository.cleanup()

    def test_a_clean_repository_passes(self):
        result = self.repository.run("check_conventions")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("0 convention findings in 1 file", result.stdout)

    def test_a_violation_fails_the_script_for_its_folder(self):
        self.repository.write("src/peano4/A.h", "#pragma once\nthrow 1;\n")
        result = self.repository.run("check_conventions")
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        self.assertIn("src/peano4/A.h:2: Detected a thrown exception", result.stdout)
        folder = os.path.join(self.repository.root, "src", "tarch")
        self.assertEqual(self.repository.run("check_conventions", folder).returncode, 0)

    def test_a_file_that_git_ignores_is_skipped(self):
        self.repository.write("src/tarch/B.h", "int f();\n")
        self.repository.write(".gitignore", "B.h\n")
        subprocess.run(
            ["git", "-C", self.repository.root, "init", "--quiet"], check=True
        )
        result = self.repository.run("check_conventions")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_an_executable_file_in_the_git_index_is_reported(self):
        self.repository.write("run.sh", "true\n")
        for command in (
            ["init", "--quiet"],
            ["add", "run.sh"],
            ["update-index", "--chmod=+x", "run.sh"],
        ):
            subprocess.run(["git", "-C", self.repository.root, *command], check=True)
        result = self.repository.run("check_conventions")
        self.assertIn("run.sh: Detected the executable bit", result.stdout)


if __name__ == "__main__":
    unittest.main()
