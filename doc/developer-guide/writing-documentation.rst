.. doc-type: how-to; audience: contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _writing-pages:

Write Documentation
===================

.. description::
   Write or update a documentation page that serves one reader need, from
   choosing its location to checking the rendered result.

Write or update a documentation page that serves one reader need. This guide
is for contributors authoring site pages or publishing co-located content;
:doc:`../explanation/documentation-model` explains the underlying model.

Prerequisites
-------------

Work in a framework checkout. Use :doc:`documentation` to set up the local
Sphinx build. For syntax basics, see the
:external+sphinx:doc:`RST primer <usage/restructuredtext/basics>` and the
`reStructuredText specification
<http://docutils.sourceforge.net/docs/ref/rst/restructuredtext.html>`_.

Steps
-----

#. Identify the reader and the task or question the page must serve. Use
   :ref:`classifying-content` to distinguish a tutorial, how-to, reference, or
   explanation. If existing content already owns the fact, link or include it
   rather than writing another specification.

#. Choose the canonical location using
   :doc:`../reference/documentation-guidelines`. Keep documentation that
   changes with one directory beside that code; keep cross-cutting content
   in the site section for its form. Do not create empty placeholder pages.

#. Start with the matching :doc:`../reference/documentation-templates`.
   Set the type and audience marker, copy the existing copyright/SPDX block,
   add a unique label and a ``.. description::``, and give the page a title
   matching its form.

#. Open with one or two sentences identifying the scope and reader, then write
   only the content that serves the page's purpose. Give how-to steps as a
   ``#.`` list and indent continuations by three spaces. The prose and markup
   rules, and the exceptions for ADRs, landing pages, metadata, and
   include-only wrappers, are in :doc:`../reference/documentation-guidelines`.

#. If the page needs a diagram, add a ``.. mermaid::`` directive and follow the
   Diagrams rule in :doc:`../reference/documentation-guidelines`. Check the
   rendered diagram in the preview.

#. To publish an existing Markdown file, add a thin wrapper page under
   ``doc/`` that includes it, following the Co-located Documentation rule in
   :doc:`../reference/documentation-guidelines`, and add the wrapper to a
   ``toctree``.

#. Add the page to the relevant navigation and link to related pages with
   ``:doc:`` or stable labeled sections with ``:ref:``. For source-file and
   Code in Motion links, use the roles in
   :doc:`../reference/documentation-tooling`.

Verify
------

#. Lint the changed source files from the repository root. The script needs
   ``uv`` (``uvx``) on your ``PATH``:

   .. shell::

      $./scripts/docs-tooling.sh lint doc/path/to/changed-page.rst

#. Build and preview the page using :doc:`documentation`.
#. Check code blocks, diagrams, includes, and links in the rendered page.
   For a how-to or tutorial, follow the commands and confirm the stated result.
#. Apply :doc:`reviewing-documentation` before submitting the change together
   with the behavior it documents.

Next Steps
----------

* :doc:`reviewing-documentation`: review a documentation change.
* :doc:`../reference/documentation-guidelines`: prose and markup rules.
* :doc:`../reference/api-documentation`: Doxygen comments.
* :external+sphinx:doc:`Cross-referencing <usage/referencing>` and
  :external+myst:doc:`MyST Parser <index>`: markup details.
