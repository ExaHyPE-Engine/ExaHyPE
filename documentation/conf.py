# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import os
import sys

from pathlib import Path

DOCUMENTATION = Path(__file__).resolve().parent
DOXYGEN_OUTPUT = DOCUMENTATION / "_build" / "doxygen"

sys.path.insert(0, str(DOCUMENTATION.parent / "api"))


project = "ExaHyPE"

extensions = [
    "myst_nb",
    "sphinx.ext.autodoc",
    "sphinx.ext.autosummary",
    "sphinx.ext.mathjax",
    "sphinx_copybutton",
    "sphinx_design",
]

root_doc = "index"
exclude_patterns = ["**/.ipynb_checkpoints"]
exclude_patterns += [
    page.relative_to(DOCUMENTATION).with_suffix(".*").as_posix()
    for page in sorted(DOCUMENTATION.glob("*/*.md"))
    if len(page.read_text().strip().splitlines()) <= 1
]
suppress_warnings = ["toc.excluded"]
templates_path = ["templates"]

autosummary_generate = True
autodoc_member_order = "bysource"
autodoc_mock_imports = ["jinja2", "mpmath", "sympy"]

myst_enable_extensions = [
    "amsmath",
    "attrs_block",
    "colon_fence",
    "deflist",
    "dollarmath",
    "html_image",
]
myst_heading_anchors = 3
nb_execution_mode = "off"

html_theme = "furo"
html_title = "ExaHyPE"
html_show_copyright = False
_commit = os.environ.get("READTHEDOCS_GIT_COMMIT_HASH", "")[:10]
_commit_suffix = f" (commit {_commit})" if _commit else ""
html_last_updated_fmt = "%d %B %Y, %H:%M UTC" + _commit_suffix
html_favicon = "branding/exahype-logo-icon.png"
html_theme_options = {
    "dark_logo": "exahype-logo-dark.png",
    "light_logo": "exahype-logo-light.png",
    "sidebar_hide_name": True,
    "light_css_variables": {
        "color-brand-primary": "#0065bd",
        "color-brand-content": "#0065bd",
        "color-sidebar-background": "#f6f8fb",
    },
    "dark_css_variables": {
        "color-brand-primary": "#6db3f2",
        "color-brand-content": "#6db3f2",
        "color-background-primary": "#0d1117",
        "color-background-secondary": "#0a0e14",
        "color-sidebar-background": "#0a0e14",
    },
}
html_static_path = ["static", "branding", "results"]
html_css_files = ["custom.css"]
html_js_files = ["landing-banner.js"]

html_extra_path = [str(DOXYGEN_OUTPUT)] if (DOXYGEN_OUTPUT / "api").is_dir() else []
