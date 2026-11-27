# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Shared rendering defaults for framework and standalone package documentation.

A package ``conf.py`` customizes these with ``from datax_rt.docs.defaults import *``.
"""

author = "Analog Devices, Inc."
needs_sphinx = "8.1"

# Every documentation tree builds with ADI doctools so pages share its directives and theme.
extensions = [
    "adi_doctools",
    "datax_rt.docs.package_docs",
    "breathe",
    "myst_parser",
    "sphinx_copybutton",
    "sphinxcontrib.mermaid",
    "sphinx.ext.intersphinx",
]

intersphinx_mapping = {
    "sphinx": ("https://www.sphinx-doc.org/en/master/", None),
    "doctools": ("https://analogdevicesinc.github.io/doctools/", None),
    "myst": ("https://myst-parser.readthedocs.io/en/latest/", None),
}

# Co-located sources keep GitHub fallbacks after their source-link-targets boundary.
rst_epilog = """
.. _Code in Motion (CIM): https://github.com/analogdevicesinc/cim
.. _upstream CIM installation instructions: https://github.com/analogdevicesinc/cim#installation
.. _Authentication for private repositories: https://github.com/analogdevicesinc/cim#authentication-for-private-repositories
"""

source_suffix = {
    ".rst": "restructuredtext",
    ".md": "markdown",
}
myst_heading_anchors = 3

exclude_patterns = ["_build", "Thumbs.db", ".DS_Store", ".venv"]
suppress_warnings = [
    "duplicate_declaration.cpp",
    # Included READMEs use relative GitHub links MyST cannot resolve after inclusion.
    "myst.xref_missing",
]

copybutton_exclude = ".linenos, .gp, .go"
copybutton_copy_empty_lines = False

breathe_projects: dict[str, str] = {}
breathe_default_members = ("members", "undoc-members")
needs_extensions = {"adi_doctools": "0.5.2"}
html_theme = "harmonic"
