# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import os
import shutil

import jinja2


class Scenario:
    """Collects the parameters that every seismic scenario sets."""

    domain_offset = [1.0, 1.0, 1.0]
    domain_size = [1.0, 1.0, 1.0]

    end_time = 0.0

    tracer_coordinates = []

    def domain_perturbations(self):
        return ""

    def generate_required_files(self):
        pass

    def generate_file_from_template(
        self, template_file, full_qualified_filename, dictionary
    ):
        folder, name = os.path.split(template_file)
        environment = jinja2.Environment(
            loader=jinja2.FileSystemLoader(folder), undefined=jinja2.StrictUndefined
        )
        with open(full_qualified_filename, "w", encoding="utf-8") as output:
            output.write(environment.get_template(name).render(dictionary))

    def copy_file_to_current_folder(self, current_filename, full_qualified_filename):
        shutil.copyfile(current_filename, full_qualified_filename)
