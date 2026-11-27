.. doc-type: how-to; audience: app-developer

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _cli-guide:

Generate and Build an App with the Codegen CLI
==============================================

.. description::

   Go from signal-chain YAML files to a generated application, then build
   and run it with the workspace make commands, using the Codegen CLI.

This guide is for application developers. The Codegen CLI (the
``datax-rt`` command) validates :term:`signal chain` YAML files and generates
ready-to-build C++ application code. At the end, you have a generated
application that you build and run with ``make``. For every option, see the
:doc:`command-line reference <../reference/cli-reference>`.

Prerequisites
-------------

An activated workspace (see :ref:`cim-activate-workspace`). Run this once in
each shell:

.. shell::

   $source <workspace>/dxrt-setup.sh

Activation puts ``datax-rt`` on ``PATH`` and sets the framework, workspace,
and CMake search variables. What each variable does is in
:doc:`../reference/environment-variables`.

Steps
-----

#. Start a chain. Either create a skeleton:

   .. shell::

      $datax-rt chain init --app-name my-sensor-app --platform posix

   The skeleton has placeholders (``<id>``, ``<role>``, ``<target>``) and an
   empty ``nodes`` list. Fill them in at step 3, or replace the file with
   this minimal host chain, which a ``posix`` app runs on your computer:

   .. code-block:: yaml
      :caption: signal_chain.yaml

      version: "1.0"
      name: my-sensor-app
      platform: posix

      targets:
        - id: controller
          role: parent
          target: host

      chains:
        - id: chain1
          nodes:
            - id: counter-uint32
              target: controller
            - id: gain
              target: controller
              parameters:
                scale-linear: 2

   You can also copy the ``signal_chain.yaml`` of an example. If
   ``apps/<name>`` already exists, ``chain init`` fails with exit status 1.
   Pick a unique ``name:``. If it equals the name of a framework example,
   such as ``host_posix``, your app overrides that example's make recipes.

#. Find the :term:`component` IDs for your nodes. The first command lists
   every component; the second shows the dataflow types and parameters of
   one:

   .. shell::

      $datax-rt component list
      $datax-rt component show gain

#. Edit ``signal_chain.yaml``. The keys, the rules for ``role: parent``, and
   how chain-level and node-level parameters combine are in
   :doc:`Signal Chain YAML Syntax <../reference/signal-chain-yaml-syntax>`.

#. Validate the chain:

   .. shell::

      $datax-rt chain validate signal_chain.yaml

   You see ``OK signal_chain.yaml``. On failure, the command prints one line
   per problem and exits with a non-zero status. Validation accepts an
   unknown ``target`` string. Generation rejects it only for a chain with
   links between targets; see :ref:`about-codegen`. Otherwise the CMake
   configure fails later.

#. Generate the application:

   .. shell::

      $datax-rt chain generate signal_chain.yaml

   The output goes to ``$DATAX_RT_FRAMEWORK_WORKSPACE/apps/<name>/``, where
   ``<name>`` is the ``name:`` in the YAML, not the directory of the file.
   Without that variable, it goes to the parent of the chain file's
   directory. ``--output <dir>`` overrides both. The targets come from the
   YAML; there is no option to select them.

   The directory holds ``cim.mk``, ``host_config.hpp``, and one
   ``<name>_<target-id>/`` project per out-of-process target. In-process
   targets share the project of their parent.

#. Build and run from the workspace root. ``make`` picks up
   ``apps/*/cim.mk`` only there:

   .. shell::

      $cd "$DATAX_RT_FRAMEWORK_WORKSPACE"
      $make my-sensor-app-build
      $make my-sensor-app-run

   ``<name>-run`` builds, pre-flashes, and flashes. Only for an app with
   ``platform: posix`` does it also run the binary
   ``apps/<name>/build/<name>_<id>/app``, until you press :kbd:`Ctrl+C`. It
   may print harmless ``Broken pipe`` lines. For a board app, it builds and
   flashes the hardware.

   .. warning::

      Plain ``make <name>`` is an alias for ``make <name>-run``. On a board,
      it flashes the hardware.

   Other targets per app are ``<name>-pre-flash``, ``<name>-flash``, and
   ``<name>-clean``. Per target, ``<name>-<id>-build``, ``-flash`` and
   ``-clean`` are also available. ``make sdk-build DXRT_EXAMPLE=<name>``
   works too. To build one target by hand, run ``cmake -S
   apps/<name>/<name>_<id> -B <dir>`` and ``cmake --build <dir>``. This
   needs only the ``CMAKE_PREFIX_PATH`` that activation sets. For the
   workspace targets, see :ref:`cim-workspace-commands`.

#. Iterate. Edit the YAML, then generate again.

   .. warning::

      Generating again overwrites the generated files without a prompt, so
      edits made there are lost. It keeps ``build/`` and extra files. Put
      custom code in modules; see :ref:`add-a-module` and
      :ref:`external-algorithm-reuse-as-node`.

   Add ``--verbose`` to ``datax-rt`` to see the validation pipeline.

Use a Node from Outside the Framework
-------------------------------------

Set :envvar:`DXRT_EXTRA_MODULES` to the ``modules/`` directory of the node
when you generate **and** when you build. The generated project does not
record it. Activation sets it to an empty value.

.. shell::

   $export DXRT_EXTRA_MODULES=/path/to/acme/modules
   $datax-rt chain generate signal_chain.yaml
   $make my-sensor-app-build

To write such a node, see :ref:`add-a-module`.

.. _cli-package-modules-targets:

Packages with Modules and Targets
*********************************

Do not export a package directory to the shell if the same directory also
reaches the build through :envvar:`DATAX_RT_PACKAGE_PATH`; CMake can add it
twice. Which tool reads which variable is in :ref:`package-discovery-cli`.

Troubleshooting
---------------

.. list-table::
   :header-rows: 1
   :widths: 45 55

   * - Symptom
     - Fix
   * - ``Unknown component type 'gain'`` or ``No components found.``
     - The shell is not activated, or ``DATAX_RT_FRAMEWORK_ROOT`` is unset.
       Run ``source <workspace>/dxrt-setup.sh``.
   * - ``Unknown component type '<id>'`` for your own node
     - Set ``DXRT_EXTRA_MODULES`` before ``chain generate``.
   * - ``Target "app" links to: dxrt::<id> but the target was not found``
     - Set ``DXRT_EXTRA_MODULES`` before the build.
   * - ``Generation failed: DXRT target must be 'host', 'host/<arch>' or
       'board/soc/subsystem', got: '<x>'``
     - Fix the ``target`` value in the YAML. Validation does not catch it,
       and generation catches it only for a chain with links between
       targets.
   * - ``Workspace <ws> is not activated in this shell. Run: source
       <ws>/dxrt-setup.sh.``
     - Activate the workspace, then run ``make`` from its root.
   * - ``overriding recipe for target ...``
     - The app ``name:`` equals a framework example. Use a unique name.

.. collapsible:: Optional: Configure editor support

   Export the JSON Schemas for YAML autocompletion and inline validation in
   your editor. The options and the editor settings are in the
   :doc:`command-line reference <../reference/cli-reference>`:

   .. shell::

      $datax-rt schema export -o .schemas/

Next Steps
----------

* :ref:`about-codegen`: how the Codegen CLI works.
* :doc:`Codegen CLI Reference <../reference/cli-reference>`: every command
  and option.
* :ref:`add-a-module`: write your own node.
* :ref:`external-algorithm-reuse-as-node`: reuse existing C or C++ code.
