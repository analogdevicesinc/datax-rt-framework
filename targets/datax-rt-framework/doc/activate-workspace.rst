.. doc-type: how-to; audience: app-developer, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _cim-activate-workspace:

Activate the Workspace
======================

.. description::

   Activate the development workspace in a shell, script, or CI job, and
   refresh or customize its environment.

Activate a provisioned development workspace before using its build commands
or tools directly. Choose the section for the current shell, shell startup,
or scripts and CI. The same environment supports ``cmake``, ``ctest``,
``west``, ``datax-rt``, compilers, and debuggers.

Setup and help commands can run before activation. `Workspace Commands`_
lists the commands and their requirements.

The commands use the default workspace, ``~/dsdk-datax-rt-framework``; replace
it if you created the workspace elsewhere.

Prerequisites
-------------

* A workspace created with the `Quick Start`_.
* Bash or Zsh. Other POSIX shells need ``WORKSPACE`` set, as shown in
  `Activate in Scripts and CI`_.

.. _manual-activation:

Activate the Current Shell
--------------------------

#. Source the activation script:

   .. shell::

      $source ~/dsdk-datax-rt-framework/dxrt-setup.sh

   Use ``source`` or ``.``. Running the script with ``bash dxrt-setup.sh``
   cannot change the calling shell: it prints a usage message and exits with an
   error instead.

#. Verify the activation:

   .. shell::

      $echo "$DATAX_RT_FRAMEWORK_ROOT"
      $echo "$DATAX_RT_FRAMEWORK_WORKSPACE"

   The first command prints the framework checkout inside the workspace, such
   as ``/home/user/dsdk-datax-rt-framework/datax-rt-framework``; the second
   prints the workspace root. To list every related variable:

   .. shell::

      $env | grep -E "DATAX_RT|DXRT|ZEPHYR|CMAKE"

   `Environment Variables`_ describes each variable.

Refresh or Switch Workspaces
--------------------------------

To refresh generated settings or user configuration, re-source the script:

.. shell::

   $source ~/dsdk-datax-rt-framework/dxrt-setup.sh

To switch workspaces, source the other workspace's ``dxrt-setup.sh``. This also
works in a child shell that inherited the first workspace's environment.

Deactivate the Workspace
----------------------------

To remove workspace variables and added paths from the current shell, call:

.. shell::

   $dxrt_envcleanup

Without an activated shell, use the script's cleanup mode:

.. shell::

   $source ~/dsdk-datax-rt-framework/dxrt-setup.sh \
     --cleanup ~/dsdk-datax-rt-framework

Cleanup does not remove installed files or change shell startup
configuration. If activation is configured in your shell profile, new shells
will still activate the workspace.

Activate Every New Shell
------------------------

Add the activation script to your shell profile:

.. tab-set::

   .. tab-item:: Bash

      .. shell:: bash

         $echo '[ -f ~/dsdk-datax-rt-framework/dxrt-setup.sh ] && source ~/dsdk-datax-rt-framework/dxrt-setup.sh' >> ~/.bashrc

   .. tab-item:: Zsh

      .. shell:: zsh

         $echo '[ -f ~/dsdk-datax-rt-framework/dxrt-setup.sh ] && source ~/dsdk-datax-rt-framework/dxrt-setup.sh' >> ~/.zshrc

Open a new terminal, or source the profile, to apply the change.

Activate in Scripts and CI
--------------------------

Source the script in every script or CI step that runs workspace Make commands
or direct tools. Under a shell other than Bash or Zsh, such as ``dash`` in a
Makefile recipe, the script cannot locate itself; set ``WORKSPACE`` to the
workspace root instead:

.. code-block:: text

   #!/bin/bash
   set -e

   source ~/dsdk-datax-rt-framework/dxrt-setup.sh
   cd "$DATAX_RT_FRAMEWORK_ROOT"
   cmake --workflow --preset tests-linux

.. shell:: sh

   $WORKSPACE="$HOME/dsdk-datax-rt-framework" . "$HOME/dsdk-datax-rt-framework/dxrt-setup.sh"

.. _cim-customize-environment:

Customize the Environment
-------------------------

Do not edit the generated ``dxrt-env.sh``. To add personal settings, create
``${XDG_CONFIG_HOME:-$HOME/.config}/datax-rt/config``; activation sources it
last, so its values override the workspace defaults. For example:

.. shell::

   $mkdir -p "${XDG_CONFIG_HOME:-$HOME/.config}/datax-rt"
   $echo 'case ":$PATH:" in *:/opt/my-tools/bin:*) ;; *) export PATH="/opt/my-tools/bin:$PATH" ;; esac' >> "${XDG_CONFIG_HOME:-$HOME/.config}/datax-rt/config"
   $source ~/dsdk-datax-rt-framework/dxrt-setup.sh

Activation reads the customization file each time the script is sourced, so
keep personal customizations safe to repeat. Make commands and the tools they
run inherit the result.

Manifest authors add numbered environment layers rather than personal
customization files. `Environment Precedence`_ describes their order and
package-path contributions.

Next Steps
----------

* `Workspace Troubleshooting`_: diagnose an activation that fails or leaves
  variables empty.
* `Workspace Commands`_: look up the Make commands that need an activated
  shell.
* `Workspace Layout`_: see which environment files activation reads.
* `Environment Precedence`_: understand the order in which layers override each
  other.
* `Environment Variables`_: look up each variable activation sets.

.. source-link-targets

.. _environment precedence: workspace-design.rst#environment-precedence

.. _environment variables: ../../../doc/reference/environment-variables.rst

.. _quick start: quick-start.rst

.. _workspace commands: workspace-commands.rst

.. _workspace layout: workspace-layout.rst

.. _workspace troubleshooting: troubleshooting.rst
