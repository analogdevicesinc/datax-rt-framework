.. doc-type: how-to; audience: contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _build-documentation:

Build the Documentation
=======================

.. description::
   Build and preview the framework documentation locally, select a
   documentation version, and recover from a failed or stale build.

Build and preview the framework documentation locally. This guide is for
contributors validating source pages or API comments before review.

Prerequisites
-------------

The documentation requires Sphinx 8.1 or later. The documentation requirements
install a compatible version automatically. Run the commands from a framework
checkout with Python 3, pip, and venv support available.

Steps
-----

#. Install the system packages once:

   .. shell::

      $sudo apt-get install python3 python3-pip python3-venv

   API generation also needs Doxygen and Graphviz:

   .. shell::

      $sudo apt-get install doxygen graphviz

#. Build the site from the repository root:

   .. shell::

      $cd doc/
      $make html

   The Makefile creates ``.venv/`` and installs the documentation dependencies.
   It generates the component catalog and Doxygen XML before running Sphinx.

Verify
------

Open ``doc/_build/html/index.html`` in a browser; the documentation home page
renders. After changing API comments, also open
``doc/_build/html/api/index.html`` to confirm they render correctly.

Preview Live
------------

#. Run from ``doc/``:

   .. shell::

      $make auto

#. Open ``http://127.0.0.1:8000``. In VS Code, use
   :guilabel:`Simple Browser: Show`.

   The preview reuses the Sphinx cache from ``make html``. Doxygen and the
   component catalog run once at startup, not on each edit. The framework's
   ``packages/`` directory is watched automatically. To watch another source:

   .. shell::

      $make auto SPHINXOPTS="--watch /path/to/sources"

Select a Documentation Version
------------------------------

#. Set :envvar:`ADOC_DOC_VERSION` for the branch or tag being previewed. Its
   meaning and defaults are described in :ref:`documentation-build-version`:

   .. shell::

      $ADOC_DOC_VERSION=dev make html
      $ADOC_DOC_VERSION=v0.3.0-a1 make html

#. To override a Sphinx setting independently, pass ``SPHINXOPTS``:

   .. shell::

      $ADOC_DOC_VERSION=dev make html SPHINXOPTS="-D release=preview"

#. Check the displayed version label. In the last command, ``version`` remains
   ``dev`` and ``release`` becomes ``preview``. Source-link revisions are not
   changed by native Sphinx overrides.

Recover a Failed or Stale Build
-------------------------------

* If dependencies are missing, run ``make clean-all && make html`` from
  ``doc/`` to recreate the virtual environment.
* If live preview does not show changes, stop the server with :kbd:`Ctrl+C`
  and run ``make clean && make auto``.
* After changing Doxygen comments while previewing, run
  ``make clean && make html`` to regenerate XML and inspect the API output.

Next Steps
----------

* :doc:`writing-documentation`: author a page.
* :doc:`../reference/documentation-tooling`: build targets, source-link roles,
  configuration, and package rendering.
* :doc:`../reference/api-documentation`: Doxygen comment syntax.
