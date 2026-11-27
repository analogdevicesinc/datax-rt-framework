.. doc-type: explanation; audience: contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _documentation-model:

Documentation Model
===================

.. description::

   Why framework documentation separates learning, tasks, lookup and design
   discussion, and why content stays close to its owner.

This page explains why framework documentation separates learning, tasks,
lookup, and design discussion, and why content stays close to its owner.
Contributors can use :doc:`../developer-guide/writing-documentation`
and consult :doc:`../reference/documentation-guidelines` for the page contract.

.. _Diataxis: https://diataxis.fr/
.. _Diataxis compass: https://diataxis.fr/compass/
.. _Diataxis map: https://diataxis.fr/map/
.. _Diataxis workflow: https://diataxis.fr/how-to-use-diataxis/
.. _Diataxis reference: https://diataxis.fr/reference/
.. _Diataxis quality: https://diataxis.fr/quality/
.. _write the docs principles:
   https://www.writethedocs.org/guide/writing/docs-principles/
.. _Docs as Code: https://www.writethedocs.org/guide/docs-as-code/
.. _adi documentation guidelines:
   https://analogdevicesinc.github.io/doctools/docs_guidelines/index.html
.. _Google developer documentation style guide: https://developers.google.com/style
.. _The Good Docs Project: https://www.thegooddocsproject.dev/
.. _Every Page is Page One: https://everypageispageone.com/the-book/
.. _ADR: https://adr.github.io/
.. _zephyr documentation guidelines:
   https://docs.zephyrproject.org/latest/contribute/documentation/guidelines.html

Sources
-------

The model combines guidance on reader needs, content ownership, and
maintainability. The sources below supply complementary perspectives; the
project's concrete requirements live in
:doc:`../reference/documentation-guidelines`.

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Source
     - Used for
   * - `Diataxis`_
     - Content model: the four documentation types, how to classify content,
       and the iterative way of improving existing documentation.
   * - `Write the Docs principles`_
     - Locality and uniqueness: documentation lives next to what it describes
       ("Nearby"), each fact has one home ("Unique", "Canonical"), and some
       repetition is acceptable for readability ("ARID").
   * - `Docs as Code`_
     - Documentation changes ship in the same pull request as the code, are
       reviewed, and are checked in CI.
   * - :external+doctools:doc:`ADI guidelines <docs_guidelines/index>`
     - Sphinx markup: references, tables, lists, code, images, text width.
   * - `Google developer documentation style guide`_
     - Prose style: voice, tense, procedures, code in text, word list.
   * - `The Good Docs Project`_
     - Starting point for the
       :doc:`../reference/documentation-templates`.
   * - `Every Page is Page One`_
     - Readers arrive from search or a link; each page must stand alone.

Principles
----------

One purpose per page makes the reader's next action predictable. Supporting
examples can serve that purpose without creating a separate form. Landing
pages, metadata, and include-only wrappers have different jobs, so the
:doc:`../reference/documentation-guidelines` define separate contracts for them.

Locality keeps a fact near the code that changes it. Doxygen comments, CMake
header blocks, Kconfig help, and directory READMEs remain the canonical source
for their subjects. The site assembles that content with links and includes
instead of maintaining a second specification. Brief summaries and examples
help readers, provided they agree with the authoritative source.

Reference follows the structure of its subject: technical reference mirrors
the code, while standards reference follows the concerns it governs. Readers
can arrive from search or a link, so each page establishes its own purpose,
audience, and prerequisites rather than assuming a reading order.

Structure grows from substantive content, not empty placeholders. Small,
independently mergeable changes support the iterative `Diataxis workflow`_.
Treating documentation as code keeps behavior and its description together in
one pull request, with the same review and documentation CI checks.

The Four Forms
--------------

A tutorial supports learning by doing: a newcomer follows one tested path to
an observable result. A how-to guide supports work: a reader who knows the
basics follows goal-oriented steps and verifies the outcome. Alternatives and
fundamentals distract from either path when they are not needed for the task.

Reference supports lookup. Its structure mirrors its subject and makes
comparable items easy to find. Technical reference records fields, defaults,
and constraints; standards reference records requirements and exceptions.
Templates and checklists can therefore be reference without being walkthroughs.

Explanation supports understanding. Context, design choices, alternatives, and
trade-offs belong here, away from procedures and option catalogues. Brief
supporting examples do not change a page's form.

.. _classifying-content:

Classifying Content
-------------------

The `Diataxis compass`_ distinguishes the reader's needs along two axes:

.. list-table::
   :header-rows: 1
   :widths: 40 30 30

   * - The content ...
     - informs **action**
     - informs **cognition**
   * - serves **acquiring** skill (study)
     - ``tutorial``
     - ``explanation``
   * - serves **applying** skill (work)
     - ``how-to``
     - ``reference``

The reader's primary need determines the form, not the presence of a list,
example, or contextual sentence. A separate task or extended learning need
belongs on a linked page; a short example can support the current purpose.

Why Package Documentation Is Isolated
-------------------------------------

Packages can be private or released on their own schedules. Framework pages
therefore stay package-neutral and can build, link-check, and publish without
any package. The same package tree can build standalone or nested under
``packages/<name>/`` in the integrated site.

Sphinx cannot add sources outside its source directory to a toctree. The
package extension copies documentation into the build rather than referring
to it in place. A generated Doxygen configuration gives each package the same
API rendering without a package-specific setup. Shared defaults keep both
publication modes consistent; package-specific project identity stays local.
The rendering and configuration contract is in :ref:`package-documentation`.

Related
-------

* :doc:`../reference/documentation-guidelines`: the page contract that
  applies this model.
* :doc:`../developer-guide/writing-documentation`: write a page that follows
  it.
* `Diataxis map`_, `Diataxis reference`_ and `Diataxis quality`_: the parts
  of Diataxis beyond the compass and workflow used above.
* `ADR`_: architecture decision records.
* `Zephyr documentation guidelines`_: a comparable Sphinx, Doxygen, and
  Kconfig documentation set.
