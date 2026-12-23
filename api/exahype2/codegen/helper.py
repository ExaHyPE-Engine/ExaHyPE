# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
"""Contains the rendering of the templates and the protection of the files that a user adds."""

import os

from functools import lru_cache

import jinja2

from exahype2.log import log


def write_file(directory, protected_files, fully_qualified_filename):
    """Returns whether generation may write the requested file."""
    relative_filename = os.path.normpath(
        os.path.relpath(fully_qualified_filename, directory)
    )
    if relative_filename in protected_files:
        log.debug("Kept the user's file '%s'", relative_filename)
        return False
    return True


class KeepUndefined(jinja2.Undefined):
    """Keeps an unresolved marker in the output for a later render pass."""

    def __str__(self):
        return "{{" + self._undefined_name + "}}"


def _environment_arguments(undefined):
    result = {"keep_trailing_newline": True}
    if undefined is not None:
        result["undefined"] = undefined
    return result


@lru_cache(maxsize=None)
def get_jinja2_template(template_file, undefined=None):
    environment = jinja2.Environment(
        loader=jinja2.FileSystemLoader(searchpath=os.path.dirname(template_file)),
        **_environment_arguments(undefined),
    )
    return environment.get_template(os.path.basename(template_file))


@lru_cache(maxsize=None)
def _get_jinja2_string_template(template, undefined=None):
    environment = jinja2.Environment(**_environment_arguments(undefined))
    return environment.from_string(template)


def render_jinja2_template(template, context, undefined=None):
    return _get_jinja2_string_template(template, undefined).render(**context)
