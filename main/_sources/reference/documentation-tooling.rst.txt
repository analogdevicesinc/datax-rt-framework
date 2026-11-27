.. doc-type: reference; audience: contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _documentation-tooling:

Documentation Tooling
=====================

.. description::

   The make targets, configuration, version variable, link roles, and package
   rendering of the framework documentation build.

This page describes the framework documentation build configuration, make
targets, link roles, and package rendering for contributors. For the
procedure to build and preview the documentation, see
:doc:`../developer-guide/documentation`.

The sources are reStructuredText under ``doc/``, rendered by
:external+sphinx:doc:`Sphinx <index>` and
:external+doctools:doc:`ADI doctools <index>`. Shared extensions live in
``cli/src/datax_rt/docs`` because standalone package docs use them too.

Available Make Targets
----------------------

.. list-table::
   :header-rows: 1
   :widths: 20 80

   * - Target
     - Description
   * - ``make html``
     - Run Doxygen and the component catalog generation, then build the HTML
       documentation (creates the virtual environment if needed).
   * - ``make auto``
     - Run Doxygen and the component catalog generation, then start the
       live-reload development server.
   * - ``make doxygen``
     - Generate the Doxygen XML of each API group under ``_doxygen/``.
   * - ``make component-docs``
     - Generate the component catalog under ``autogen/components/``.
   * - ``make clean``
     - Remove the Sphinx build directory.
   * - ``make clean-all``
     - Remove the virtual environment, the build directory, the Doxygen XML,
       and the generated ``autogen`` and ``packages`` directories.
   * - ``make help``
     - Display all available Sphinx targets.

Project Configuration
---------------------

The framework's ``doc/conf.py`` imports rendering defaults from
``datax_rt.docs.defaults`` and adds site-specific settings. Shared defaults
own settings that also apply to standalone package docs, such as the theme
requirement, source formats, and copy-button behavior. The framework's project
name, copyright, API groups, and assets belong to ``doc/conf.py``. Shared lists
and dictionaries require a copy before site-specific modification.

The copyright statement uses Sphinx's ``%Y`` placeholder for the current
year rather than calculating it in Python.

.. _documentation-build-version:

Documentation Version
---------------------

The framework's ``doc/conf.py`` sets Sphinx ``version`` and ``release`` to
the value of :envvar:`ADOC_DOC_VERSION`. This identifies the documentation
snapshot, not the CMake or installed CLI version. CI supplies the value for
the published branch or tag; it also works without Git metadata.

.. envvar:: ADOC_DOC_VERSION

   Name of the documentation snapshot, used as the Sphinx ``version`` and
   ``release``. Defaults to ``main``.

Native Sphinx overrides remain authoritative for their respective settings.
They do not change source-link revisions. Standalone packages keep their own
project identity and version settings; the shared defaults do not set these.
For local commands, see :doc:`../developer-guide/documentation`. For
publication paths and theme switching, see
:ref:`documentation-publication-versions`.

Source File Links
-----------------

The shared ``datax_rt.docs.package_docs`` extension defines source link roles
for the framework site and standalone package builds. Paths are relative to
the repository root for the framework roles and to the package root for the
package roles:

.. list-table::
   :header-rows: 1
   :widths: 35 65

   * - Role
     - Links to
   * - ``dxrt-source-file``, ``dxrt-source-dir``
     - A file or directory in the framework repository.
   * - ``dxrt-package-source-file``, ``dxrt-package-source-dir``
     - A file or directory in the package that owns the current page.

.. code-block:: rst

   :dxrt-source-file:`examples/host_posix/cim.mk`
   :dxrt-source-dir:`Host example <examples/host_posix>`
   :dxrt-package-source-dir:`examples/acme_demo`

For example, see :dxrt-source-file:`doc/conf.py` and the
:dxrt-source-dir:`shared documentation tooling <cli/src/datax_rt/docs>`.

Two environment variables set the URL and revision:

.. envvar:: DXRT_DOCS_SOURCE_URL

   Repository URL for source links. Defaults to
   ``https://github.com/analogdevicesinc/datax-rt-framework``.

.. envvar:: DXRT_DOCS_SOURCE_REF

   Revision for source links. Defaults to ``ADOC_DOC_VERSION`` in the
   framework build, or ``main``.

Internal mirrors and forks require both variables. A commit ID in
:envvar:`DXRT_DOCS_SOURCE_REF` pins links to a checkout; neither the repository
URL nor the revision is discovered from Git.

Package roles resolve through the framework repository when the package lives
inside the framework checkout. A package outside it needs an entry in
``dxrt_docs_package_sources`` in its ``conf.py``; otherwise the role renders
plain text and Sphinx warns:

.. code-block:: python

   dxrt_docs_package_sources = {
       "my_package": {"url": "https://github.com/example/my-package", "ref": "v1.0"},
   }

These Sphinx roles require a documentation build. Ordinary relative links
remain appropriate for READMEs intended to render directly on GitHub.

Code in Motion Links
--------------------

The ``cim`` role uses the shared Code in Motion repository URL in
``doc/conf.py``. Use ``#`` for the repository page, or a fragment for a
specific section:

.. code-block:: rst

   :cim:`Code in Motion (CIM) <#>`
   :cim:`installation instructions <#installation>`

The role covers upstream CIM links, including co-located guides. Like the
source-link roles, it requires a Sphinx build and does not render as a link
in GitHub's source preview.

Directory Layout
----------------

.. code-block:: text

   doc/
   ├── Makefile                # build automation
   ├── conf.py                 # Sphinx configuration
   ├── index.rst               # top-level document structure
   ├── requirements-doc.txt    # Python dependencies
   ├── Doxyfile.*              # Doxygen configuration of each API group
   ├── api/                    # generated C++ API pages
   ├── developer-guide/        # contributor documentation
   ├── examples/               # tutorial wrappers
   ├── explanation/            # concepts and design
   ├── internal/               # ADI-internal setup
   ├── reference/              # lookup material
   ├── releases/               # release notes
   └── user-guide/             # task guides

The :external+doctools:doc:`ADI harmonic theme <theme>` displays at most two
sidebar levels. The page-nesting limit is defined in
:doc:`documentation-guidelines`.

.. _package-documentation:

Package Documentation
---------------------

Extension packages own their documentation. The framework docs never link
into package pages, so they build with or without any package. Package docs
are published in two ways:

* **Integrated:** ``make html`` and ``make auto`` add a top-level *Packages*
  section for packages with documentation in ``<framework>/packages/``.
  No environment variable is needed for these local packages. Additional
  package roots can be listed in :envvar:`DATAX_RT_PACKAGE_PATH`; these override
  local packages with the same ID. When no packages are found, the section
  is omitted.
* **Standalone:** ``datax-rt package docs`` builds one package on its own.

Both modes load the shared ADI doctools defaults and support ``shell`` for
terminal sessions and ``code-block`` with a language for source or output.

What makes a directory a package root, and when a manifest is needed, is in
:ref:`package-layout`.

Standalone command example:

.. shell::

   $datax-rt package docs --source /work/acme --output _build/acme -W

Both modes are driven by the ``datax_rt.docs.package_docs`` Sphinx extension
shipped with the CLI (install ``datax-rt[docs]``). The docs extra includes ADI
doctools, so standalone builds support the same directives, including
``shell``, and use the Harmonic theme by default. For each package it:

* Copies the ``layout.docs`` directory (default ``doc/``) into the build,
  under ``packages/<name>/`` when integrated. Copies keep source timestamps,
  so only changed pages are rebuilt.
* Builds the landing page, titled with the manifest ``title`` (or the package
  ID), from the package ``README.md``/``README.rst``. The README's own
  top-level heading is dropped so its sections sit under the package title.
  Markdown links from the README into the docs directory are rewritten so
  they work on the landing page. An RST README is included in a native RST
  landing page so named references remain valid; links into its docs directory
  are rewritten to the rendered HTML pages. A package with only a README is
  still published.
* Lists the docs directory below the README. Each sub-directory becomes a
  section page titled after the directory (``getting-started`` becomes
  "Getting Started"; names of three letters or fewer are upper-cased), so the
  menu mirrors the directory tree. A sub-directory with its own ``index`` page
  keeps it and owns everything beneath it.
  Generated sections are ordered Getting Started, Examples, Architecture,
  Developer Guide, then any other directory alphabetically, and last API
  Reference (the ``api/`` directory).
* Uses ``doc/index.rst`` (or ``index.md``) instead of the generated landing
  page when the package provides one. The README is then not used.
* Generates a component catalog under ``autogen/components/`` from the
  component descriptors in ``layout.modules`` and nests it under API Reference.
* Runs Doxygen over the headers in ``layout.targets`` and ``layout.modules``
  with a standard configuration and registers the XML as a Breathe project
  named after the package ID; use ``:project: <package-id>`` in ``doxygen*``
  directives.

Standalone builds use the shared defaults in ``datax_rt.docs.defaults``. To
customize them, add ``doc/conf.py`` starting with
``from datax_rt.docs.defaults import *``. Integrated builds use the framework
configuration and ignore a package ``conf.py``.

Package pages must use labels that do not collide with framework labels and
must not reference framework pages. When the docs directory is copied, a
relative ``.. include::`` path in an ``.rst`` file that resolves outside the
docs directory is rewritten to point at the original file. ``literalinclude``
paths and Markdown includes are copied unchanged, so keep them inside the docs
directory.

Package discovery follows the build's shared discovery rules: environment
package roots take precedence over the framework's ``packages/`` directory.
Discovery does not mean every package is selected for every application.
``dxrt_docs_package_roots`` in ``conf.py`` overrides automatic documentation
discovery; an empty list disables package documentation.

Related
-------

* :doc:`documentation-guidelines`: the rules the rendered pages follow.
* :doc:`documentation-templates`: the page skeletons.
* :doc:`../developer-guide/documentation`: build and preview the site locally.
* :doc:`../explanation/documentation-model`: the package-isolation rationale.
* :doc:`../developer-guide/packages-and-modules/create-a-package`: create a
  package.
