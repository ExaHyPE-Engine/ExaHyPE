# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import os
import sys
import tempfile

from exahype2.codegen.makefile import Makefile


def count_backslashes():
    separator = os.sep
    os.sep = "\\"
    try:
        makefile = Makefile()
        makefile.d["EXECUTABLENAME"] = "ExaHyPE"
        makefile.d["CMAKE_BUILD_DIR"] = "C:\\ExaHyPE\\install"
        makefile.add_h_file("user\\Solver.h")
        makefile.add_cpp_file("user\\Solver.cpp")
        makefile.add_h_file("repositories\\SolverRepository.h", generated=True)
        makefile.add_cpp_file(
            "kernels\\Kernels.cpp", generated=True, is_gpu_kernel=True
        )
        makefile.add_include_directory("C:\\include")
        makefile.add_link_library("C:\\lib\\extra.lib")
        with tempfile.TemporaryDirectory() as directory:
            makefile.generate(directory, "ExaHyPE.generated")
            with open(os.path.join(directory, "CMakeLists.txt")) as cmake_lists:
                return cmake_lists.read().count("\\")
    finally:
        os.sep = separator


def main():
    number_of_backslashes = count_backslashes()
    if number_of_backslashes:
        print(
            f"Found {number_of_backslashes} backslashes in the CMakeLists.txt of a Windows project. Write every "
            "path with forward slashes, because CMake reads a backslash as the start of an escape sequence"
        )
        sys.exit(1)
    print("Found only forward slashes in the CMakeLists.txt of a Windows project")


if __name__ == "__main__":
    main()
