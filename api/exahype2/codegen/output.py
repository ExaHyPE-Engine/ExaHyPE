# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
"""Contains the list of all files that a project generates."""

import os

from .makefile import Makefile
from .readme import Readme


class Output:
    """Collects the files that a project generates and the build configuration that compiles them."""

    def __init__(self):
        self.artefacts = []
        self.readme = Readme()
        self.makefile = Makefile()

    def add(self, artefact, append=True):
        if append:
            self.artefacts.append(artefact)
        else:
            self.artefacts = [artefact] + self.artefacts

    def generate(self, directory, generated_subdir=None):
        """Writes every generated file, the README and the build files of a project."""
        protected_files = self.makefile.protected_files()
        self.makefile.generate(directory, generated_subdir)

        artefact_directory = directory
        if generated_subdir:
            artefact_directory = os.path.join(directory, generated_subdir)
            os.makedirs(artefact_directory, exist_ok=True)
            with open(
                os.path.join(artefact_directory, ".gitignore"), "w", encoding="utf-8"
            ) as gitignore:
                gitignore.write("*\n")
        for artefact in self.artefacts:
            artefact.generate(artefact_directory, protected_files)
        self.readme.generate(artefact_directory)
