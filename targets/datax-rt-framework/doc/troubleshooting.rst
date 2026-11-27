.. doc-type: how-to; audience: app-developer, integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _cim-troubleshooting:

Troubleshoot the Workspace
==============================

.. description::

   Find the symptom of a failed workspace setup or activation, diagnose the
   affected component, and apply the repair.

Find the symptom that matches a setup or activation failure, diagnose the
affected component, and apply its repair. The commands use the default
workspace, ``~/dsdk-datax-rt-framework``; substitute your workspace path if
it differs.

.. contents:: Find a Symptom or Recovery Task
   :local:
   :depth: 1

Before changing or recreating a workspace, save local work in its framework,
packages, and ``apps/`` directories. Commit changes or copy them outside the
workspace, including untracked files. Prefer repairing the failed component
over replacing the whole workspace.

.. _cim-troubleshooting-cim-not-found:

``cim: command not found``
--------------------------

**Cause:** CIM is not installed, or its install directory is not on ``PATH``.

**Fix:** Follow `Install CIM`_, including the step that adds ``~/.local/bin``
to ``PATH``, then check with ``cim --version``.

.. _cim-troubleshooting-authentication:

Cloning Fails with an Authentication Error
------------------------------------------

**Symptom:** ``cim init`` or setup stops with an error such as:

.. code-block:: text

   fatal: could not read Username for 'github.com': No such file or directory

**Cause:** Git has no credentials for a repository that CIM or west clones.

**Fix:** Configure Git credentials for that host, for example with SSH keys or
a credential helper, and rerun the command. Do not put credentials in
``sdk.yml``. CIM documents its own options in
`Authentication for private repositories`_.

.. _cim-troubleshooting-slow-init:

``cim init`` Takes Very Long or Seems to Hang
---------------------------------------------

**Cause:** The first setup downloads the toolchains, the Zephyr SDK, and the
Zephyr projects, several gigabytes in total. A slow network, a proxy, or a full
disk makes it stall.

**Diagnosis:** In another terminal, check that downloads are progressing and
that disk space remains:

.. shell::

   $ps aux | grep -E "wget|curl|cim|west"
   $du -sh ~/dsdk-datax-rt-framework
   $df -h ~

**Fix:**

* Check network connectivity and any proxy or firewall in between.
* Free disk space; see `Reclaim Download Cache Space`_.
* Pass ``--mirror ~/.cache/cim`` to ``cim init`` so later workspaces reuse the
  downloads.

.. _cim-troubleshooting-install-step:

An Install Step Fails
---------------------

**Symptom:** ``cim init --full`` or ``make sdk-envsetup`` stops with an error
naming an install step.

**Fix:**

#. Rerun setup to see the full error. Setup is a graph of install steps, so it
   repeats only what is missing:

   .. shell::

      $cd ~/dsdk-datax-rt-framework
      $make sdk-envsetup

#. For a transient network error, rerunning is enough.
#. For a path or copy error, check the ``variables:`` and install steps of
   ``sdk.yml`` in the target directory.
#. If the targeted repair still fails, collect diagnostics as described in
   `Get Help`_. Use `Recreate the Workspace`_ only as a last resort.

.. _cim-troubleshooting-make-activation:

Make Reports the Workspace Is Not Activated
-------------------------------------------

**Symptom:** A workspace Make command stops before building with ``Workspace
... is not activated in this shell``.

**Cause:** The shell is not activated for this workspace. See `Activate the
Workspace`_ for the activation procedure.

**Fix:** Activate the shell for this workspace, then rerun the command:

.. shell::

   $source ~/dsdk-datax-rt-framework/dxrt-setup.sh
   $make sdk-build DXRT_EXAMPLE=host_posix

If activation itself fails, see `Variables Are Empty After Activation`_. Setup
and help commands, such as ``make sdk-help``, run without activation; see
`Workspace Commands`_.

.. _cim-troubleshooting-not-activated:

Variables Are Empty After Activation
------------------------------------

**Symptom:** ``echo "$DATAX_RT_FRAMEWORK_ROOT"`` prints an empty line after
``source ~/dsdk-datax-rt-framework/dxrt-setup.sh``.

**Diagnosis:**

.. shell::

   $ls -la ~/dsdk-datax-rt-framework/dxrt-setup.sh ~/dsdk-datax-rt-framework/dxrt-env.sh
   $source ~/dsdk-datax-rt-framework/dxrt-setup.sh; echo "Exit code: $?"
   $bash -n ~/dsdk-datax-rt-framework/dxrt-env.sh

**Fix:**

* If the workspace directory does not exist, create it with the `Quick Start`_.
* If activation printed ``[dxrt-setup] ERROR: dxrt-env.sh not found in
  <workspace>.``, setup did not finish. Regenerate the file with ``make
  install-env-vars``, or run ``make sdk-envsetup`` from the workspace root.
* If activation reported ``[dxrt-setup] ERROR: missing environment layer
  <file>``, a ``dxrt-env.d`` layer recorded by the last generation is missing.
  Run ``make install-env-vars`` from the workspace root to generate every layer
  again.
* If ``dxrt-env.sh`` has a syntax error, it was edited by hand. Regenerate it
  with ``make install-env-vars``; put personal settings in a customization file
  instead, as described in `Activate the Workspace`_.

.. _cim-troubleshooting-executed:

Activation Prints a Usage Message
---------------------------------

**Symptom:** Running the script prints ``Usage: source dxrt-setup.sh [--cleanup
[workspace]]`` and exits.

**Cause:** The script was executed, for example with ``bash dxrt-setup.sh``. A
child process cannot change the calling shell's environment, so the script
refuses to run.

**Fix:** Source it:

.. shell::

   $source ~/dsdk-datax-rt-framework/dxrt-setup.sh

.. _cim-troubleshooting-self-locate:

``set WORKSPACE=<dir> before sourcing under this shell``
--------------------------------------------------------

**Cause:** The script was sourced from a shell other than Bash or Zsh, which
gives it no way to find its own path.

**Fix:** Set ``WORKSPACE`` explicitly:

.. shell:: sh

   $WORKSPACE="$HOME/dsdk-datax-rt-framework" . "$HOME/dsdk-datax-rt-framework/dxrt-setup.sh"

.. _cim-troubleshooting-framework-missing:

``WARNING: framework not found at DATAX_RT_FRAMEWORK_ROOT``
-----------------------------------------------------------

**Symptom:** Activation prints this warning, and workspace Make commands such
as ``make sdk-help`` stop with ``No rule to make target
'datax-rt-framework-help'``.

**Cause:** The workspace has no framework checkout at
``~/dsdk-datax-rt-framework/datax-rt-framework``. ``cim init`` clones it from
the manifest's ``gits:``; a workspace created with ``--exclude-group datax-rt``
skips that clone and expects you to link your own checkout. Without it, the
generated ``Makefile`` cannot include ``datax-rt-framework.mk``.

**Fix:** Link your own checkout into the workspace:

.. shell::

   $ln -s /path/to/datax-rt-framework \
     ~/dsdk-datax-rt-framework/datax-rt-framework

Or recreate the workspace, which clones the checkout again; see `Recreate the
Workspace`_.

.. _cim-troubleshooting-disk-space:

Reclaim Download Cache Space
--------------------------------

The CIM mirror holds downloads shared between workspaces. Check its size
before deciding whether to remove cached downloads:

.. shell::

   $du -sh ~/.cache/cim

Remove only confirmed cache contents when no setup is using them. Cache
removal means future setup must download them again; it is not a substitute
for repairing installed workspace dependencies.

.. _cim-troubleshooting-shared-python:

The Python Environment Is Shared Between Workspaces
--------------------------------------------------------

**Symptom:** ``.venv`` is a symlink, and Python package changes in another
workspace affect this workspace.

**Diagnosis:** Inspect the link from the workspace root:

.. shell::

   $ls -ld .venv

**Fix:** After confirming that ``.venv`` is a symlink, remove only the link,
not the directory it points to:

.. shell::

   $test -L .venv && unlink .venv
   $make sdk-envsetup
   $source dxrt-setup.sh

If ``.venv`` is a regular directory, this procedure does not apply.

.. _cim-troubleshooting-recreate:

Recreate the Workspace
----------------------

Recreation is a last resort after the relevant repair steps above fail.
First preserve local source changes, untracked files, generated applications,
and any workspace-specific configuration outside the workspace. Check each
repository separately; the framework's Git status does not cover every
nested checkout or ignored file.

Create a replacement in a different directory using the `Quick Start`_,
adding ``--workspace <new-directory>`` to ``cim init``. Activate the
replacement and verify its example before retiring the old workspace.
Use the replacement directory instead of ``~/dsdk-datax-rt-framework`` in
the tutorial's activation and build steps.

Keep the old workspace until all needed work has been recovered. Recreating
the default workspace in place removes its installed tools and may destroy
local work; it is not required for testing a replacement.

Get Help
--------

When you report a problem, include the output of:

.. shell::

   $env | grep -E "DATAX_RT|DXRT|ZEPHYR"
   $cim --version
   $cmake --version

Include the failing command and its error output. Review environment values
and logs before sharing them; remove credentials and private information.

Next Steps
----------

* `Quick Start`_: create a replacement workspace and verify it.
* `Activate the Workspace`_: refresh or customize the environment.
* `Workspace Commands`_: look up the setup and repair commands.

.. source-link-targets

.. _Authentication for private repositories: https://github.com/analogdevicesinc/cim#authentication-for-private-repositories

.. _activate the workspace: activate-workspace.rst

.. _install cim: install-cim.rst

.. _quick start: quick-start.rst

.. _workspace commands: workspace-commands.rst
