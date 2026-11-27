.. doc-type: reference; audience: contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _documentation-guidelines:

Documentation Guidelines
========================

.. description::

   The requirements for page types, audiences, placement, structure, closing
   sections, markup, and diagrams that every DataX-RT documentation page
   follows.

This page defines contributor documentation requirements: page types,
audiences, placement, structure, and markup. It applies to ``doc/``, package
documentation, and co-located READMEs, Doxygen comments, CMake, and Kconfig
help.
For rationale, see :doc:`../explanation/documentation-model`; for the writing
procedure, see :doc:`../developer-guide/writing-documentation`.

Package-Neutral Framework Pages
-------------------------------

Framework pages never link into package pages and never name a specific
extension package, or its SoCs, boards, or subsystems, by name, link, or
repository path. Examples use the placeholder package ``acme``, SoC
``acme100``, board ``acme_evk``, subsystem ``m0``, and SDK ``acme-sdk``.
Targets and toolchains that ship in the framework tree may be named. The
rendering contract
is in :ref:`package-documentation`; the rationale is in
:doc:`../explanation/documentation-model`.

Documentation Types
-------------------

A substantive page has one primary purpose, as described in
:doc:`../explanation/documentation-model`.
Each type has a characteristic purpose and form. Brief supporting examples,
context, and links are allowed when they serve that purpose; a separate task
or extended treatment of another purpose belongs on a linked page.

.. list-table::
   :header-rows: 1
   :widths: 14 22 22 42

   * - Type
     - Answers
     - Title convention
     - Example
   * - ``tutorial``
     - "Teach me to ..."
     - "Build Your First ...", "Create a ..."; example tutorials may use
       "Run ..." or "Build and Flash ...", and existing noun titles stay.
     - Build and run a first signal chain on the host.
   * - ``how-to``
     - "How do I ...?"
     - Imperative verb: "Add a Board"
     - Integrate an external algorithm.
   * - ``reference``
     - "What is ...?"
     - Noun: "Environment Variables"
     - Kconfig options, CMake functions, C/C++ API, YAML syntax, CLI.
   * - ``explanation``
     - "Why ...?"
     - Noun or "About ...": "Threading Model"
     - Platform abstraction design, architecture decision records.

Requirements by form:

* **Tutorial:** one tested path to a guaranteed, visible result, with no
  choices. Each step has an observable outcome, introduced with "You see:".
  The prerequisites heading is "Before You Begin". Steps are ``#.`` items
  under topical headings. The page closes with "What You Built" and "Next
  Steps". An example tutorial may add a "Code Walkthrough" section between
  them. Alternatives, option lists, and design rationale are linked rather
  than included.
* **How-to:** an imperative title, an opening sentence with the goal and the
  audience, "Prerequisites", "Steps" as ``#.`` items with one action each,
  "Verify" with the visible result, and "Next Steps". Headings do not start
  with "How to", and bold text does not replace a step label or a heading.
  Fundamentals and exhaustive options belong elsewhere. A guide organised by
  scenario or symptom, such as the workspace guides that activate the
  workspace, install CIM, use an external package, or troubleshoot, may use
  topical headings instead of "Steps" and "Verify", provided each scenario
  ends with a visible check.
* **Reference:** systematic, complete coverage with comparable items in a
  consistent structure. The lead sentence says what the page describes and
  for whom, and the sections mirror the thing described. Technical entries
  record applicable names, purposes, types, defaults, constraints, and
  examples in the formats of `Reference Entries`_. The wording is neutral
  and gives no advice. Standards record requirements, exceptions, and
  decision rules; normative lists, checklists, and templates are valid
  reference. Standalone walkthroughs, personal opinions, and extended design
  rationale belong elsewhere.
* **Explanation:** a lead that states the question the page answers, then
  context, design, reasons, trade-offs, and alternatives. It uses the
  present tense and does not narrate change history; only an architecture
  decision record records history. Opinions are allowed; step sequences and
  exhaustive listings, which belong in the reference, are not part of this
  form.

Framework-specific page kinds map onto these types:

.. list-table::
   :header-rows: 1
   :widths: 35 20 45

   * - Page kind
     - Type
     - Notes
   * - Architecture decision record (`ADR <https://adr.github.io/>`_)
     - ``explanation``
     - Numbered, immutable once accepted; superseded rather than edited.
   * - Migration guide
     - ``how-to``
     - One per breaking release; linked from the changelog.
   * - Troubleshooting entry
     - ``how-to``
     - Symptom, cause, fix.
   * - Example README
     - ``tutorial`` or ``how-to``
     - Declares which; example code alone is not documentation.
   * - Board or target page
     - ``reference``
     - Capabilities only; bring-up steps go in a separate how-to.
   * - Glossary
     - ``reference``
     - One glossary; pages link terms instead of redefining them.
   * - Changelog, license, communication
     - ``meta``
     - Project metadata; excluded from the four Diataxis types.

Structural exceptions:

* ``landing`` pages orient readers and link to pages; they do not need one of
  the four Diataxis types.
* ``meta`` pages use the format appropriate to their purpose, such as release
  entries or license text, rather than a Diataxis page template.
* Include-only wrappers inherit the included page's type and visible content;
  they do not introduce a separate purpose or marker. This includes
  ``doc/releases/release-notes.rst``, which only includes the changelog.
* API leaf pages generated from Doxygen directives under ``api/`` are exempt
  from the lead sentence and the closing "Related" section; their group
  introductions follow the landing-page rules.

Audiences
---------

.. list-table::
   :header-rows: 1
   :widths: 20 80

   * - Audience
     - Reader and typical goal
   * - ``app-developer``
     - Builds an application with the framework: signal chains, nodes,
       codegen, configuration, build, deployment.
   * - ``integrator``
     - Brings the framework to a board, RTOS, or toolchain, or integrates it
       into an external environment.
   * - ``contributor``
     - Changes the framework itself: internals, coding standards, testing, CI,
       documentation.

Type and Audience Marker
------------------------

Each authored page declares its type on its first line, except include-only
wrappers. Substantive pages also declare their audience; audience is optional
for ``landing`` and ``meta`` pages. The marker is a comment, so it is invisible
on GitHub and in the rendered site, and it survives MyST ``include``.

reStructuredText:

.. code-block:: rst

   .. doc-type: how-to; audience: integrator

Markdown:

.. code-block:: markdown

   <!-- doc-type: how-to; audience: integrator -->

* ``doc-type`` is one of ``tutorial``, ``how-to``, ``reference``,
  ``explanation``, ``landing`` (section ``index`` pages), or ``meta``
  (changelog, license, pull request template, and other project metadata).
  The marker is the first line of the file.
* ``audience`` is a comma-separated list of the values in `Audiences`_.
* A thin wrapper page that only includes a co-located file has no marker; it
  takes the type of the included file. The ``description`` of a wrapper is
  governed by `Page Structure`_.
* A copyright comment follows the marker. A page that no toctree lists carries
  ``:orphan:`` after the copyright comment.

Documentation Architecture
--------------------------

The sidebar names its sections by audience and purpose. Each caption maps to
one or more documentation types, so a writer finds the right directory from
the kind of page and the reader it serves.

.. list-table::
   :header-rows: 1
   :widths: 18 18 28 36

   * - Sidebar caption
     - Documentation type
     - Directories
     - Audience
   * - Tutorials
     - tutorial
     - ``examples/`` and the co-located example READMEs
     - Learners following one guided path to a visible result.
   * - User Guides
     - how-to
     - ``user-guide/`` (top level and ``workspace/``)
     - People using the framework: application developers and integrators.
   * - Developer Guides
     - how-to
     - ``developer-guide/``, ``developer-guide/targets/``,
       ``developer-guide/packages-and-modules/``
     - People extending the framework: contributors, and integrators who add
       packages and targets.
   * - Explanation
     - explanation
     - ``explanation/``
     - Readers who want the design and the reasons for it.
   * - Reference
     - reference
     - ``reference/``, ``api/``
     - Readers looking up an exact fact.
   * - Packages
     - generated
     - ``packages/`` at build time
     - Readers of one package's documentation.
   * - Releases
     - meta
     - ``releases/``
     - Readers checking what changed in a version.
   * - Internal
     - how-to, explanation, reference
     - ``internal/``
     - ADI-internal contributors; deleted from a public release.

User Guides and Developer Guides are both how-to content, split by audience
rather than by type: a task guide for someone using the framework goes under
``user-guide/``, and one for someone extending it goes under
``developer-guide/``.
Features become groups inside a section, never top-level sections.

The section index pages (``user-guide/index``, ``developer-guide/index``,
``explanation/index``, ``reference/index``) are ``:orphan:`` landing pages
reached from the cards on the home page. They carry no toctree of their own
and must mirror the sidebar: the same groups, in the same order, with the same
pages. The group landing pages next to them own the toctrees, and every page
is in exactly one toctree.

.. list-table::
   :header-rows: 1
   :widths: 18 14 34 34

   * - Directory
     - Types
     - In scope
     - Out of scope
   * - ``index``
     - ``landing``
     - What the framework is, who it is for, routes into the sections.
     - Procedures, option lists.
   * - ``examples/``
     - ``tutorial``, ``how-to``
     - The tutorials of the *Tutorials* group: one page per runnable example,
       published from the example's ``README`` and covering its build,
       hardware, and expected behavior, plus the quick start and the first
       target tutorial.
     - Cross-cutting setup, option catalogues, design rationale.
   * - ``user-guide/``
     - ``how-to``, ``landing``
     - Task guides. Top-level pages cover building, running, diagnostics,
       logging, profiling and the pipeline shell. ``workspace/`` holds the
       development workspace guides.
     - Teaching from zero, exhaustive option lists.
   * - ``explanation/``
     - ``explanation``
     - Concepts and design: the runtime, the signal-chain model, threading,
       platform abstraction, build and configuration, targets and target
       resolution, the workspace, the repository layout, and the
       documentation model.
     - Steps, API listings.
   * - ``reference/``
     - ``reference``
     - Lookup material: the YAML syntax pages, the CLI, environment variables,
       the runtime pages, glossary, and the Contributing pages. Grouped
       in subdirectories: ``workspace/``, ``target-descriptors/`` and
       ``package-descriptors/``.
     - Task walkthroughs, extended design rationale.
   * - ``api/``
     - ``reference``, ``landing``
     - C++ API generated from Doxygen: ``framework/`` for the core library
       and ``components/`` for the module groups, with short hand-written
       group introductions.
     - Hand-written prose beyond short group introductions.
   * - ``developer-guide/``
     - any
     - Contributor documentation: the framework, node and test guides, and
       the documentation guides (writing, reviewing, contributing).
       ``packages-and-modules/`` holds the guides for creating packages,
       package targets, and package examples, and ``targets/`` the guides
       for adding a target. Substantive pages each have one primary Diataxis
       purpose.
     - Content for application developers.
   * - ``internal/``
     - ``how-to``, ``explanation``, ``reference``, ``landing``
     - Setup that needs ADI-internal repositories or licensed tools: native
       host, development container, internal workspace, and internal target
       reference.
     - Content that applies to the public framework.
   * - ``packages/``
     - ``landing``
     - The landing page of the generated *Packages* section; package pages
       are copied in at build time from each package's own documentation.
     - Framework content; package pages stay in their package.

* Every section has an ``index`` landing page that says who the section is for,
  what it contains and excludes, and lists the pages the sidebar shows under
  that caption, in the same grouping, with a one-line summary each.
* Create ``user-guide/`` and other sections when the first page for them exists
  (see :doc:`../explanation/documentation-model`).
* Integrated builds place each package's pages under ``packages/<id>/`` in
  the generated *Packages* section, not in the framework sections; the
  directory names of a package's docs give the section pages of its landing
  page (see :ref:`package-documentation`).
* Keep nesting at two levels or fewer below a section; the theme shows two
  sidebar levels. The generated ``api/`` tree and the ``internal/`` tree are
  exempt: ``api/`` mirrors the Doxygen groups and ``internal/`` mirrors the
  setup path, each reached through its own landing pages.

Where Documentation Lives
-------------------------

.. list-table::
   :header-rows: 1
   :widths: 30 35 35

   * - Content
     - Canonical home
     - Published through
   * - C/C++ API
     - Doxygen comments in public headers
     - Doxygen and Breathe into ``api/``
   * - CMake scripts and public modules
     - Header comment block in the ``.cmake`` file
     - ``reference/`` page that links or includes it
   * - Kconfig options
     - ``help`` text in the ``Kconfig`` file
     - ``reference/``
   * - Codegen YAML and CLI
     - Schema and argument parser help text
     - ``reference/``
   * - Example, package, target, devcontainer, tool
     - ``README.rst`` in that directory (existing Markdown is supported)
     - Wrapper page in ``doc/`` that includes it
   * - Package documentation
     - The package ``doc/`` directory
     - Integrated or standalone package build
   * - Cross-cutting tutorials and explanation
     - ``doc/``
     - Directly

Deciding Where Content Goes
***************************

The following rules determine the canonical home. Existing canonical content
takes precedence over creating a new page; :ref:`classifying-content` determines
the type of any new substantive page.

.. list-table::
   :header-rows: 1
   :widths: 45 55

   * - Condition
     - Placement
   * - The maintained fact or rule already has a canonical home.
     - Link to or include it; do not create an independent copy.
   * - New content changes with one file or directory.
     - Keep it in that directory; publish through the appropriate site section
       when needed.
   * - New content spans components or has no single home in the code.
     - Keep it in the ``doc/`` section for its type and audience.

Co-located Documentation
************************

* Use ``README.rst`` for a new directory entry point: what the directory is,
  who it is for, and links to further pages. Keep existing Markdown unless
  the content itself needs restructuring.
* When a directory needs more than a README, add a ``doc/`` subdirectory with
  kebab-case file names by topic, as packages do.
* Co-located sources read raw on GitHub: ``examples/**/README.rst``,
  ``targets/*/doc/*.rst``, ``targets/*/README.rst``,
  ``lib/target/doc/*.rst``, and ``cmake/toolchains/README.rst``. They use no
  Sphinx-only roles, so no ``:doc:``, ``:ref:``, ``:term:``, ``:envvar:``,
  ``:file:``, or source-link roles. They may use the ``shell``, ``mermaid``,
  ``description``, and ``tab-set`` directives. They use no ``:caption:`` or
  ``:emphasize-lines:`` on ``code-block``. Links go through named targets
  defined after ``.. source-link-targets`` and redefined in the ``doc/``
  wrapper, as the next item describes.
* Co-located Markdown must read correctly on GitHub and in Sphinx. Use
  relative links to repository files; the site build tolerates links it cannot
  resolve after ``include`` (``myst.xref_missing``).
* Publish co-located RST through a thin wrapper in ``doc/``. Put GitHub
  fallback link and substitution definitions after a
  ``.. source-link-targets`` comment in the original file. Include its body
  with ``:end-before: .. source-link-targets``, then remap those definitions
  to site pages and source-link roles in the wrapper. See
  ``examples/host_posix/README.rst`` and ``doc/examples/host-posix.rst``.
  Keep the authored content at one home; do not copy it into the wrapper.
* Include existing Markdown files whole. For source excerpts, prefer
  ``literalinclude`` to a maintained copy. Package documentation must also
  build standalone: external ``literalinclude`` paths are not rewritten
  during copying (see :ref:`package-documentation`).
* Directories that are internal tooling (tests, CI helpers) may have a README
  that is not published.

CMake Header Blocks
*******************

Scripts run with ``cmake -P`` and public CMake modules start, after the license
header, with a comment block that states the purpose and then these fields, as
in ``cmake/scripts/export.cmake``:

.. code-block:: cmake

   # <One-sentence purpose.> See "<section>" in <doc page>.
   #
   # Usage:    cmake [-D<VAR>=<value>] -P <path>
   # Provides: <what the caller gets: targets, variables, files, side effects>
   # Requires: <preconditions: mode, variables, files>

Avoiding Duplication
********************

* Link or include instead of copying. Use ``:ref:`` and ``:doc:`` in RST, and
  ``{ref}``/``{doc}`` roles or relative links in MyST.
* Define a term once, in the glossary, and link to it.
* Brief summaries, illustrative examples, and review questions may restate a
  point when they help readers. They must agree with the authoritative source
  and must not become a second specification of the same behavior or rule.
* Principles summarize the detailed requirements in their dedicated sections;
  review checklists test those requirements rather than redefine them.
* When two pages independently maintain the same information, consolidate it
  at the canonical home and replace the duplicate with a link or include.

Page Structure
--------------

Requirements for substantive pages:

* Start with the type marker and a title that follows the type's title
  convention. Reference titles are nouns without a "Reference" suffix.
* Put a ``description`` directly under the title: one sentence of at most 160
  characters, wrapped under 80 columns, that says what the reader gets from the
  page rather than "This page ...". Every page has one, including landing
  pages and wrappers, except Markdown READMEs that readers meet on GitHub
  (``cli/README.md``, ``lib/target/README.md``) and ``meta`` files. A
  wrapper whose source is a co-located file that
  already uses ``shell`` or other doctools directives takes it from the
  source; otherwise the wrapper carries it above the ``include``.
* Open with one or two sentences stating what the page covers and for whom.
  A reference lead says what the page describes and for whom; an explanation
  lead states the question the page answers and does not name readers.
* List prerequisites as links when they assume prior knowledge or setup.
* Example tutorials use
  ``make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" <example>`` as the normal path.
  Hide alternative build entry points in a ``collapsible``; keep required
  verification visible. A learner-owned copy may use direct CMake when
  workspace discovery cannot see it.
* Use ``.. tab-set::`` with ``.. tab-item::`` when readers choose one of a
  small set of mutually exclusive routes that reach the same outcome, such as
  Bash or Zsh. Use ``.. grid::`` and ``.. card::`` for navigation on landing
  pages, not for sequential procedures. Do not hide prerequisites, mandatory
  choices, warnings, expected output, or troubleshooting behind a
  ``collapsible``.
* Use headings that let readers skip what they know.
* Use Title Case headings with the adornments ``=`` for the title, ``-`` for
  sections, and ``*`` for subsections, and do not repeat a heading within a
  page.
* Close with the sections of the page type, in this order when present:

  .. list-table::
     :header-rows: 1
     :widths: 25 75

     * - Type
       - Closing sections
     * - Tutorial
       - "What You Built", then "Next Steps".
     * - How-to
       - "Next Steps": forward links to guides, reference, and background that
         the reader needs next, as a bullet list with a one-line gloss each.
     * - Explanation, reference
       - "Related": every reference page has one, including the glossary and
         the co-located reference pages.

  Every ``Next Steps`` and ``Related`` entry is a link, a colon, and a
  one-line gloss: ``link: gloss``. The ``Related`` section of a co-located
  reference page uses named links, defined after ``.. source-link-targets``
  with GitHub-relative paths and redefined in the ``doc/`` wrapper with
  built-site URLs.

  Do not name a closing section "Related Pages", "See Also", "Further
  Reading", or "Next Steps" on an explanation or reference page. Use
  ``.. seealso::`` only for a single pointer in the middle of a page.

No dedicated audience or prerequisite heading is required when a sentence or
link provides that context. Omit prerequisite lists when no prior knowledge
or setup is required.

Compact formats may establish context differently. An ADR uses its decision
title, status, and date followed by context for contributors; it needs no
separate introductory sentence. Landing pages use the contract in
`Documentation Architecture`_; metadata uses its own conventional format.
Include-only wrappers obtain their visible opening and structure from the
included page.

Style
-----

* Follow the
  :external+doctools:doc:`ADI guidelines <docs_guidelines/index>`
  for markup and the `Google developer documentation style guide
  <https://developers.google.com/style>`_ for prose: second person, present
  tense, active voice, one idea per sentence.
* Use Title Case for headings; the adornments are in `Page Structure`_.
* Use the project's terms consistently: the glossary is authoritative.
* Mark up code, paths, commands, and identifiers as inline code.
* Write ordered procedures as ``#.`` lists, not manually numbered headings.
  Indent every continuation paragraph, code block, and admonition three
  spaces beneath its step. Use headings for topics, not list numbers.
* Use ``:doc:`` for pages and ``:ref:`` for stable labeled sections. Use
  semantic roles such as ``:cpp:class:`` and ``:envvar:`` only when the
  corresponding API or ``envvar`` directive registers a target. Check that
  the rendered link resolves; literal code formatting is not a link.
* In pages under ``doc/``, which are not co-located sources, mark up a
  glossary term with ``:term:`` on its first use in the page lead, or where
  the page introduces the term. Do not mark up every mention. In MyST
  pages, use the ``{term}`` role.
* Define each environment variable once with ``.. envvar:: NAME`` in its
  owning reference page, not in a table. Link to it with ``:envvar:`NAME```
  on the first mention per page, where readers need its meaning or
  defaults; leave commands and code unchanged and never use the role inside
  code. Do not mark up every repeated mention or label CMake-only and
  Make-only settings as environment variables. Package-local definitions
  must also resolve in standalone package builds.
* Use ``:file:`` for file and path names in prose where the page already uses
  it or where you rewrite the sentence.
* Use the ``shell`` directive for commands the reader types and for terminal
  transcripts in ``doc/``, ``packages/*/doc/``, and
  ``targets/*/doc/``. All of them build with ``adi_doctools``, including
  standalone package documentation. Co-located RST sources may use ``shell``
  too, within the rules in `Co-located Documentation`_; GitHub shows the
  directive's content without its styling. Co-located Markdown uses plain
  fences, and MyST pages under ``doc/`` keep fenced code blocks for
  commands instead of ``shell``. Use ``code-block`` with the matching
  language for file contents, and always specify a language. Unpublished
  GitHub-only metadata, such as ``CONTRIBUTING.rst``, uses standard
  ``code-block:: bash`` so its commands remain visible on GitHub.
* Prefer Mermaid diagrams to images, so diagrams are reviewable as text; see
  `Diagrams`_.
* Write new documentation in reStructuredText, including co-located pages.
  Existing MyST Markdown remains supported; do not convert it merely to
  change its format.

ADI Presentation Features
*************************

* Use ``description`` on every page, as `Page Structure`_ requires.
* Use ``grid`` and ``card`` for a small set of navigation choices on landing
  pages. Use ordinary links with summaries for longer catalogs.
* Use ``tab-set`` and ``tab-item`` for mutually exclusive platform or shell
  instructions, never for steps that must all run.
* Use ``collapsible`` for supplementary diagnostics or long logs. Keep
  prerequisites, required commands, and warnings visible.
* In pages under ``doc/``, give a code block that shows the content of a
  file with a fixed path a ``:caption:`` naming the path; examples that have
  no fixed path need none. Use ``:emphasize-lines:`` when the reader must
  identify particular changes. Do not emphasize every line.
* Use ``:kbd:``, ``:guilabel:``, and ``:menuselection:`` for keyboard
  shortcuts and UI actions.
* Add features when they improve navigation, comprehension, or maintenance,
  not to satisfy a quota. Follow the
  :external+doctools:doc:`custom directives <docs_guidelines/directives>`
  and :external+doctools:doc:`custom roles <docs_guidelines/roles>` guidance.

Reference Entries
*****************

Use one entry format per kind of thing, so that readers compare like with like.
Write tables as ``list-table`` with ``:header-rows: 1`` and ``:widths:``, and
rows in the ``* -`` form.

.. list-table::
   :header-rows: 1
   :widths: 25 35 40

   * - Kind of thing
     - Columns or blocks
     - Notes
   * - YAML keys
     - ``Key | Type | Required | Default | Description``
     - One table per mapping.
   * - Errors
     - ``Message | Cause``
     - The message as the tool prints it.
   * - CLI commands
     - Synopsis, purpose, arguments, options, exit status, example
     - Arguments ``Argument | Type | Required | Description``; options
       ``Option | Type | Default | Description``.
   * - Shell commands and Make targets
     - ``Command | Synopsis | Effect``
     - One row per command or target, as ``list-table``.
   * - Environment variables
     - ``.. envvar::`` entry
     - On the page that owns the variable.

Diagrams
********

Draw diagrams in Mermaid so that they are reviewable as text, and keep to one
idea per diagram.

* Use ``flowchart LR`` for flows and ``flowchart TB`` for containment.
* Use short labels with ``<br/>`` for line breaks, and keep every source line
  under 80 columns.
* Colour nodes with the house palette, and always add
  ``stroke:#333,color:#000``. The palette names runtime elements; reuse its
  fills for other diagrams when the element is a similar kind of thing:

  .. list-table::
     :header-rows: 1
     :widths: 40 30

     * - Element
       - Fill
     * - Definition
       - ``#FFE4B5``
     * - Node or segment
       - ``#90EE90``
     * - Buffer or link
       - ``#87CEEB``
     * - Executor or host
       - ``#DDA0DD``

Related
-------

* :doc:`documentation-templates`: reusable page structures.
* :doc:`../developer-guide/reviewing-documentation`: review checks.
* :doc:`documentation-tooling` and :doc:`api-documentation`: rendering
  syntax.
