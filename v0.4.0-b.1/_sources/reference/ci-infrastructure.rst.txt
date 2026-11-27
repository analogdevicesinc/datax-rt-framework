.. doc-type: reference; audience: contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _ci-infrastructure:

Documentation CI
================

.. description::

   The triggers, jobs, versioned deployment paths, and settings of the
   workflow that builds, previews, and publishes the documentation.

This page records the triggers, jobs, deployment paths, and configuration of
the workflow that builds, previews, and publishes project documentation, for
contributors.

Overview
--------

The documentation CI pipeline automatically builds and deploys documentation
when changes are pushed. It supports:

* **Versioned deployments** for ``main``, ``dev``, and tagged releases
* **PR preview** deployments for reviewing changes before merge
* **Automatic cleanup** when PRs are closed

.. mermaid::

   flowchart TB
       subgraph "Triggers"
           PUSH["Push to {main, dev}"]
           TAG["Push tag v*.*.*"]
           PR["Pull Request"]
       end

       subgraph "Jobs"
           LINT["docs-lint"]
           BUILD["build-doc"]
           DEPLOY["deploy-doc"]
           PREVIEW["deploy-pr-preview"]
           CLEANUP["cleanup-pr-preview"]
       end

       subgraph "Outputs"
           GHPAGES["gh-pages branch"]
           MAIN["/main/ (stable)"]
           DEV["/dev/ (unstable)"]
           TAGS["/v1.2.3/"]
           PRPREVIEW["/pr-preview/pr-123/"]
       end

       PUSH --> LINT
       TAG --> LINT
       PR --> LINT
       PUSH --> BUILD
       TAG --> BUILD
       PR --> BUILD

       BUILD --> |"push to main/dev/tag"| DEPLOY
       LINT --> |"push to main/dev/tag"| DEPLOY
       BUILD --> |"PR opened/updated"| PREVIEW
       LINT --> |"PR opened/updated"| PREVIEW
       PR --> |"PR closed"| CLEANUP

       DEPLOY --> GHPAGES
       PREVIEW --> GHPAGES
       CLEANUP --> GHPAGES

       GHPAGES --> MAIN
       GHPAGES --> DEV
       GHPAGES --> TAGS
       GHPAGES --> PRPREVIEW

Workflow File
*************

The CI configuration is defined in ``.github/workflows/documentation.yml``.

Triggers
--------

The workflow runs on several events:

.. list-table::
   :header-rows: 1
   :widths: 25 75

   * - Trigger
     - Description
   * - ``workflow_dispatch``
     - Manual trigger from GitHub Actions UI
   * - ``push`` to ``main``/``dev``
     - Builds and deploys versioned documentation
   * - ``push`` of ``v*.*.*`` tags
     - Builds and deploys release documentation
   * - ``pull_request``
     - Builds and deploys PR preview, or cleans up on close

Path Filtering
**************

To avoid unnecessary builds, the workflow only runs when relevant files change:

.. code-block:: yaml
   :caption: .github/workflows/documentation.yml

   paths:
     - doc/**
     - lib/**/include/**
     - component/**/include/**
     - '**.md'
     - '**.rst'
     - 'lib/modules/**/*.yaml'
     - 'packages/**'
     - 'cli/**'
     - .github/workflows/documentation.yml

The same list applies to pushes and to pull requests.

Package Documentation
---------------------

``build-doc`` passes the source package roots under ``packages/`` to the
integrated Sphinx build and uploads its output as the ``html`` artifact.
Package pages are published with the framework documentation by the deployment
and PR preview jobs. A manifest is optional for packages following the
conventional target or module layout; see
:ref:`package-discovery` for package discovery rules.

Jobs
----

The workflow contains five jobs with different purposes and conditions.
``docs-lint`` checks the Markdown formatting and lints the changed ``.md`` and
``.rst`` files; it does not run when a pull request closes. ``deploy-doc`` and
``deploy-pr-preview`` need both ``docs-lint`` and ``build-doc``, so a lint
failure blocks publication. ``cleanup-pr-preview`` needs neither.
``build-doc`` runs ``make html`` with ``SPHINXOPTS="-W --keep-going"``, so any
Sphinx warning fails the build after all warnings are reported.

.. mermaid::

   flowchart LR
       subgraph "Build Stage"
           BUILD["build-doc"]
       end

       subgraph "Deploy Stage"
           DEPLOY["deploy-doc"]
           PREVIEW["deploy-pr-preview"]
           CLEANUP["cleanup-pr-preview"]
       end

       BUILD -->|needs| DEPLOY
       BUILD -->|needs| PREVIEW

       style LINT fill:#90EE90,stroke:#333,color:#000
       style BUILD fill:#90EE90,stroke:#333,color:#000
       style DEPLOY fill:#90EE90,stroke:#333,color:#000
       style PREVIEW fill:#90EE90,stroke:#333,color:#000
       style CLEANUP fill:#90EE90,stroke:#333,color:#000

.. _documentation-publication-versions:

Versioning Strategy
-------------------

The documentation supports multiple concurrent versions deployed to different
paths.

The build receives :envvar:`ADOC_DOC_VERSION` from the workflow's source ref.
Both Sphinx ``version`` and ``release`` use that label, so substitutions and
the inventory identify the same snapshot as the published site.
For local builds and overrides, see :ref:`documentation-build-version`.

.. list-table::
   :header-rows: 1
   :widths: 20 25 15 40

   * - Source
     - Deploy Path
     - Label
     - Description
   * - ``main`` branch
     - ``/main/``
     - ``stable``
     - Production-ready documentation
   * - ``dev`` branch
     - ``/dev/``
     - ``unstable``
     - Development preview
   * - ``v*.*.*`` tags
     - ``/v1.2.3/``
     - Version number
     - Release-specific documentation
   * - Root ``/``
     - Redirect
     - —
     - Redirects to ``/main/`` by default (``DEFAULT_VERSION``)

Version Switcher
****************

The theme's version switcher is powered by ``tags.json``, generated dynamically
during deployment:

.. shell::

   $find . -maxdepth 2 -name objects.inv -exec dirname {} \; | \
     cut -c 3- | sort -rV | \
     jq -Rn 'reduce inputs as $i ({}; .[$i] = ...)'

This produces:

.. code-block:: json

   {
     "v1.1.0": ["v1.1.0", ""],
     "v1.0.0": ["v1.0.0", ""],
     "main": ["main", "stable"],
     "dev": ["dev", "unstable"]
   }

gh-pages Structure
------------------

The ``gh-pages`` branch contains all deployed documentation:

.. code-block:: text

   gh-pages/
   ├── .nojekyll           # Disable Jekyll processing
   ├── index.html          # Redirect to DEFAULT_VERSION set in workflow
   ├── tags.json           # Version metadata for switcher
   ├── main/               # Stable docs
   │   ├── index.html
   │   ├── _static/
   │   ├── objects.inv     # Sphinx inventory (version detection)
   │   └── ...
   ├── dev/                # Development docs
   │   └── ...
   ├── v1.0.0/             # Release v1.0.0
   │   └── ...
   └── pr-preview/         # PR previews (temporary)
       └── pr-123/
           └── ...

.. note::

   The ``.nojekyll`` file is critical. Without it, GitHub Pages uses Jekyll
   processing which breaks paths starting with underscore (like ``_static/``).

Concurrency Control
-------------------

The workflow uses concurrency groups to prevent conflicting deployments:

.. code-block:: yaml
   :caption: .github/workflows/documentation.yml

   concurrency:
     group: docs-${{ github.event.pull_request.number || github.ref }}
     cancel-in-progress: true

Workflow Settings
-----------------

These values are set in the ``env`` section of the documentation workflow:

.. list-table::
   :header-rows: 1
   :widths: 25 20 55

   * - Setting
     - Value
     - Description
   * - ``DEPLOY_BRANCH``
     - ``gh-pages``
     - Target branch for deployments.
   * - ``DEFAULT_VERSION``
     - ``main``
     - Version that the root ``index.html`` redirects to.

Permissions
-----------

The workflow grants read access to the repository contents by default:

.. code-block:: yaml
   :caption: .github/workflows/documentation.yml

   permissions:
     contents: read

The ``deploy-doc`` job raises ``contents`` to ``write``. The
``deploy-pr-preview`` and ``cleanup-pr-preview`` jobs raise ``contents`` and
``pull-requests`` to ``write``.

Related
-------

* `GitHub Actions Documentation <https://docs.github.com/en/actions>`_
* :external+sphinx:doc:`Sphinx documentation <index>`
* `PR Preview Action <https://github.com/rossjrw/pr-preview-action>`_
* `GitHub Pages <https://docs.github.com/en/pages>`_
* `sphinx-autobuild <https://github.com/sphinx-doc/sphinx-autobuild>`_

For local documentation builds and version overrides, see
:doc:`../developer-guide/documentation`.
