# Copyright (c) 2025-2026 Analog Devices, Inc. All Rights Reserved.
# This software is licensed under the BSD 3-Clause License in LICENSE.rst.
#
# Configuration file for the Sphinx documentation builder.
#
# For the full list of built-in configuration values, see the documentation:
# https://www.sphinx-doc.org/en/master/usage/configuration.html

import os

from datax_rt.docs import defaults

# -- Project information -----------------------------------------------------
# https://www.sphinx-doc.org/en/master/usage/configuration.html#project-information

project = 'DataX-RT Framework'
author = defaults.author
copyright = '2024-%Y, Analog Devices, Inc.'
version = release = os.environ.get('ADOC_DOC_VERSION', 'main')

# -- Extensions --------------------------------------------------------------

extensions = [
    *defaults.extensions,
    'sphinx.ext.graphviz',
    'sphinx.ext.inheritance_diagram',
    'sphinx.ext.autosectionlabel',
    'sphinx.ext.ifconfig',
    'sphinx.ext.extlinks',
]
needs_extensions = defaults.needs_extensions.copy()
needs_sphinx = defaults.needs_sphinx
intersphinx_mapping = defaults.intersphinx_mapping.copy()
rst_epilog = defaults.rst_epilog

# -- Rendering and source discovery ------------------------------------------

# Keep Sphinx mutations and site-specific additions out of the shared defaults.
source_suffix = defaults.source_suffix.copy()
myst_heading_anchors = defaults.myst_heading_anchors
templates_path = ['_templates']
exclude_patterns = [*defaults.exclude_patterns, '_doxygen']
suppress_warnings = defaults.suppress_warnings.copy()

copybutton_exclude = defaults.copybutton_exclude
copybutton_copy_empty_lines = defaults.copybutton_copy_empty_lines
copybutton_line_continuation_character = "\\"
graphviz_output_format = 'svg'

# Shared section titles must not collide across documentation pages.
autosectionlabel_prefix_document = True

# -- Framework API groups ----------------------------------------------------

breathe_projects = {
    "bm":        "_doxygen/bm/xml",
    "zephyr":    "_doxygen/zephyr/xml",
    "iio":       "_doxygen/iio/xml",
    "generic":   "_doxygen/generic/xml",
    "target":    "_doxygen/target/xml",
    "core":      "_doxygen/core/xml",
    "profiling": "_doxygen/profiling/xml",
}
breathe_default_project = "core"
breathe_default_members = defaults.breathe_default_members

# -- Framework HTML site -----------------------------------------------------

html_static_path = ['_static']
html_css_files = ['example-legend.css']
html_theme = defaults.html_theme

extlinks = {
    'cim': ('https://github.com/analogdevicesinc/cim%s', None),
}
# Source links follow the documented version unless DXRT_DOCS_SOURCE_REF overrides it.
dxrt_docs_source_ref = os.environ.get('DXRT_DOCS_SOURCE_REF', version)


def remove_internal_toctree(app, docname, source):
    """Remove the private navigation before parsing a public-only source tree."""
    internal_index = os.path.join(os.path.dirname(__file__), 'internal', 'index.rst')
    if docname != 'index' or os.path.isfile(internal_index):
        return

    start = source[0].find('.. internal-docs-start\n')
    end_marker = '.. internal-docs-end\n'
    end = source[0].find(end_marker, start)
    if start >= 0 and end >= 0:
        source[0] = source[0][:start] + source[0][end + len(end_marker):]


def setup(app):
    """Keep the requested Sphinx version."""
    app.connect('source-read', remove_internal_toctree)
    app.connect(
        'builder-inited',
        lambda app: setattr(app.config, 'version', app.config.overrides.get('version', version)),
        priority=800,
    )
