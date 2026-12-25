# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import argparse
import contextlib
import io
import sys
import unittest

from unittest import mock

import exahype2


def create_project():
    return exahype2.Project(
        namespace=["tests"],
        project_name="ArgumentParser",
        dimensions=2,
        offset=[0.0, 0.0, 0.0],
        size=[1.0, 1.0, 1.0],
        periodic_bc=[False, False, False],
    )


class ArgumentParserTest(unittest.TestCase):
    def setUp(self):
        exahype2.Project._arguments = None
        self.parser = exahype2.ArgumentParser()
        self.parser.add_argument("-dofs", "--degrees-of-freedom", type=int, default=4)

    def test_script_and_project_share_one_command_line(self):
        command_line = ["script.py", "-dofs", "6", "-d", "3", "-m", "Debug"]
        with mock.patch.object(sys, "argv", command_line):
            arguments = self.parser.parse_args()
        project = create_project()
        self.assertEqual(arguments.degrees_of_freedom, 6)
        self.assertEqual(project.dimensions, 3)
        self.assertEqual(project._build_mode, exahype2.codegen.Makefile.Mode.Debug)

    def test_long_option_with_single_dash_keeps_the_dimensions(self):
        arguments = self.parser.parse_args(["-dofs", "3"])
        self.assertEqual(arguments.degrees_of_freedom, 3)
        self.assertEqual(create_project().dimensions, 2)

    def test_omitted_options_keep_the_defaults(self):
        self.parser.parse_args([])
        project = create_project()
        self.assertEqual(project.dimensions, 2)
        self.assertEqual(project._build_mode, exahype2.codegen.Makefile.Mode.Release)

    def test_invalid_command_line_stops_the_script(self):
        for command_line in (
            ["--end-tmie", "3"],
            ["--degrees", "3"],
            ["-d", "4"],
            ["-m", "Fast"],
        ):
            with (
                self.subTest(command_line=command_line),
                contextlib.redirect_stderr(io.StringIO()),
                self.assertRaises(SystemExit),
            ):
                self.parser.parse_args(command_line)

    def test_option_of_the_project_is_reserved(self):
        with self.assertRaises(argparse.ArgumentError):
            self.parser.add_argument("-d", "--depth")

    def test_last_parse_configures_the_next_project(self):
        self.parser.parse_args(["-d", "3"])
        self.assertEqual(create_project().dimensions, 3)
        self.parser.parse_args([])
        self.assertEqual(create_project().dimensions, 2)
        exahype2.ArgumentParser().parse_args(["-d", "3"])
        self.assertEqual(create_project().dimensions, 3)

    def test_project_without_script_parser_ignores_kernel_options(self):
        command_line = ["ipykernel_launcher.py", "-f", "kernel.json", "-d", "3"]
        with mock.patch.object(sys, "argv", command_line):
            self.assertEqual(create_project().dimensions, 3)


if __name__ == "__main__":
    unittest.main()
