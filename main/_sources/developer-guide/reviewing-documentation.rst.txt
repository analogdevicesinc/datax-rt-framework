.. doc-type: how-to; audience: contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _reviewing-documentation:

Review Documentation
====================

.. description::
   Review a pull request that changes behavior or documentation for accuracy,
   placement, reader fit, and rendered output.

Review a pull request that changes behavior or documentation. This guide
helps contributors check accuracy, placement, reader fit, and rendered output.

Prerequisites
-------------

A local documentation build; see :doc:`documentation`.

Steps
-----

#. Identify the behavior or documentation changed by the pull request. Read
   the affected pages from the intended reader's starting point, not just as
   a diff. The requirements are in
   :doc:`../reference/documentation-guidelines`.

#. Check each affected page against the requirements it must meet:

   * Documentation changes in the same pull request as the behavior.
   * The page type, audience marker, and description follow
     :doc:`../reference/documentation-guidelines` and
     :doc:`../reference/documentation-templates`, or use a documented
     exception.
   * The page serves one reader need, sits in the section for its type or is
     co-located with what it describes, and keeps maintained facts at their
     canonical homes.

#. Keep the scope bounded and independently reviewable when aligning existing
   pages. Keep existing labels with the content they identify, and update
   inbound links when paths change. Use
   :doc:`../explanation/documentation-model` when the classification of a page
   is unclear.

#. Build and preview the affected documentation using :doc:`documentation`.
   Check the output for broken links and rendering problems, then run the
   documentation lint from the repository root. The script needs ``uv``
   (``uvx``) on your ``PATH``:

   .. shell::

      $./scripts/docs-tooling.sh lint doc/path/to/changed-page.rst

   For a procedure, follow the steps and confirm the stated result.

Verify
------

The review is complete when every finding is resolved, the documentation build
finishes without warnings, and the lint command reports no errors. Functional
quality (accurate, complete, consistent, current) is checked in review; deep
quality (fit to the reader's need) improves over time, as described by
`Diataxis quality <https://diataxis.fr/quality/>`_. Alignment is iterative,
not a requirement for a site-wide rewrite.

Next Steps
----------

* :doc:`writing-documentation`: create and update pages.
* :doc:`../reference/documentation-templates`: expected page structures.
