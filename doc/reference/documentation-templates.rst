.. doc-type: reference; audience: contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _page-templates:

Documentation Page Templates
============================

.. description::

   Reusable skeletons for tutorial, how-to, reference, explanation, and
   architecture decision record pages of DataX-RT.

These templates describe the expected shape of tutorial, how-to, reference,
explanation, and architecture decision record pages for contributors. The
requirements and exceptions are in :doc:`documentation-guidelines`.

The reStructuredText templates below show the structure of each page form.
``<placeholder>`` marks page-specific content; unused sections are omitted.
Title underlines match their titles. Every page has a ``description`` directly
under the title; see :doc:`documentation-guidelines`. A page that no toctree
lists carries ``:orphan:`` after the copyright comment. Include-only wrappers
carry no marker. Every ``Next Steps`` and ``Related`` entry is a link, a
colon, and a one-line gloss. In the lead, mark the first use of a glossary
term with ``:term:``. Co-located sources use named links instead of Sphinx
roles; see Co-located Documentation in :doc:`documentation-guidelines`. The
reference template shows the format for YAML keys; the
formats for errors, commands, and variables are in the Reference Entries rule
of :doc:`documentation-guidelines`. For the authoring procedure, see
:doc:`../developer-guide/writing-documentation`.

Tutorial:

.. code-block:: rst

   .. doc-type: tutorial; audience: app-developer

   ..
      Copyright (c) 2026 Analog Devices, Inc.
      SPDX-License-Identifier: BSD-3-Clause

   .. _<unique-page-label>:

   Build Your First <Thing>
   ========================

   .. description::

      <One sentence, at most 160 characters: what the reader builds.>

   This tutorial is for <intended readers>. You build <concrete result>.
   At the end you have <visible outcome the reader can check>.

   Before You Begin
   ----------------

   <Omit this section if no prerequisites are required.>

   * <Prerequisite, linked to the page that supplies it>

   Build and Run
   -------------

   #. **Build and run the example.**

      .. shell::

         $make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" <example>

      You see:

      .. code-block:: text

         <expected output>

   #. <Verify the visible result.>

   .. collapsible:: Advanced: Build with CMake directly

      Use this alternative only when you need to select CMake inputs or run a
      copied project that the workspace cannot discover.

      .. shell::

         $cd <example-directory>
         $cmake -S . -B build
         $cmake --build build

      Document the platform-specific execution or flash command when that
      alternative needs one.

   What You Built
   --------------

   <One or two sentences on what the reader achieved.>

   Code Walkthrough
   ----------------

   <Optional, for example tutorials only: how the example code works.>

   Next Steps
   ----------

   * <How-to guide that builds on this>: <one-line gloss>
   * <Reference page for the options used here>: <one-line gloss>
   * <Explanation of the concept used here>: <one-line gloss>

How-to guide:

.. code-block:: rst

   .. doc-type: how-to; audience: integrator

   ..
      Copyright (c) 2026 Analog Devices, Inc.
      SPDX-License-Identifier: BSD-3-Clause

   .. _<unique-page-label>:

   <Verb> <Object>
   ===============

   .. description::

      <One sentence, at most 160 characters: what the reader achieves.>

   This guide shows <intended readers> how to <goal>. Use it when <situation>.

   Prerequisites
   -------------

   <Omit this section if no prerequisites are required.>

   * <What the reader must already have, linked>

   Steps
   -----

   <A guide organised by scenario or symptom may use topical headings
   instead of Steps and Verify; each scenario then ends with a visible
   check.>

   #. <Action>.

      .. shell::

         $<command>

   #. <Action>.

   Verify
   ------

   <How the reader confirms the goal is reached.>

   Next Steps
   ----------

   * <Guide to do next>: <one-line gloss>
   * <Reference page for the options used here>: <one-line gloss>
   * <Explanation page for background>: <one-line gloss>

Reference:

.. code-block:: rst

   .. doc-type: reference; audience: app-developer

   ..
      Copyright (c) 2026 Analog Devices, Inc.
      SPDX-License-Identifier: BSD-3-Clause

   .. _<unique-page-label>:

   <Subject>
   =========

   .. description::

      <One sentence, at most 160 characters: what the reader can look up.>

   This page lists <subject> for <intended readers>. <Link to the canonical
   source if the content is generated or included.>

   <Link any assumed prior knowledge or setup; omit if none is required.>

   <Item Name>
   -----------

   <One-sentence purpose.>

   .. list-table::
      :header-rows: 1
      :widths: 20 15 10 15 40

      * - Key
        - Type
        - Required
        - Default
        - Description
      * - ``<key>``
        - <type>
        - <yes or no>
        - <default>
        - <meaning, range, allowed values, dependencies>

   Example:

   .. code-block:: text

      <minimal usage>

   <Next Item Name>
   ----------------

   <Same structure for every item.>

   Related
   -------

   * <Page that uses or explains the items above>: <one-line gloss>

Explanation:

.. code-block:: rst

   .. doc-type: explanation; audience: app-developer

   ..
      Copyright (c) 2026 Analog Devices, Inc.
      SPDX-License-Identifier: BSD-3-Clause

   .. _<unique-page-label>:

   <Topic>
   =======

   .. description::

      <One sentence, at most 160 characters: what the reader understands.>

   <State the question the page answers and why it matters, in one or two
   sentences.>

   <Link any assumed prior knowledge; omit if none is required.>

   Context
   -------

   <The problem and constraints that shaped the design, in the present tense.>

   How It Works
   ------------

   <The concept, with a Mermaid diagram if it helps. Follow the Diagrams rule
   in the guidelines.>

   Trade-offs
   ----------

   <What the design gains, what it costs, and the alternatives considered.>

   Related
   -------

   * <How-to guide that applies this concept>: <one-line gloss>
   * <Reference page for the machinery>: <one-line gloss>

Architecture decision record:

.. code-block:: rst

   .. doc-type: explanation; audience: contributor

   ..
      Copyright (c) 2026 Analog Devices, Inc.
      SPDX-License-Identifier: BSD-3-Clause

   .. _<unique-page-label>:

   <NNNN>: <Decision Title>
   ========================

   .. description::

      <One sentence, at most 160 characters: the decision and its scope.>

   :Status: <proposed | accepted | superseded by NNNN>
   :Date: <YYYY-MM-DD>

   Context
   -------

   <The forces and constraints that require a decision.>

   Decision
   --------

   <The decision, stated in one or two sentences.>

   Alternatives
   ------------

   <The options considered and why they were rejected.>

   Consequences
   ------------

   <What becomes easier or harder as a result.>

Related
-------

* :doc:`documentation-guidelines`: the requirements these templates follow.
* :doc:`documentation-tooling`: the directives, roles, and build commands the
  templates use.
* :doc:`../developer-guide/writing-documentation`: the procedure for writing a
  page from a template.
