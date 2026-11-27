.. doc-type: reference; audience: app-developer, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _logging-reference:

Logging
=======

.. description::

   The log levels, backends, macros, CMake presets, output format, and files of
   the logging abstraction for Zephyr and non-Zephyr builds.

Lookup facts for the unified logging abstraction, which works across Zephyr and
non-Zephyr :term:`platforms <platform>`, for application developers and
contributors: backends, log levels, CMake presets and variables, macros, output
format and files. For task steps, see :doc:`../user-guide/configure-logging`.

Backends
--------

.. list-table::
   :header-rows: 1
   :widths: 25 25 50

   * - Build Environment
     - Backend
     - Features
   * - Zephyr (``DXRT_PLATFORM_ZEPHYR`` defined)
     - Native Zephyr logging
     - Deferred logging, filtering, multiple backends, timestamps
   * - Non-Zephyr
     - printf-based fallback
     - Compile-time filtering, module prefixes

Log Levels
----------

.. list-table::
   :header-rows: 1
   :widths: 15 10 15 60

   * - Level
     - Value
     - Macro
     - Use Case
   * - NONE
     - 0
     - —
     - Disable all logging
   * - ERR
     - 1
     - ``DXRT_LOG_ERR``
     - Errors requiring immediate attention
   * - WRN
     - 2
     - ``DXRT_LOG_WRN``
     - Warnings, recoverable issues
   * - INF
     - 3
     - ``DXRT_LOG_INF``
     - General information, status updates
   * - DBG
     - 4
     - ``DXRT_LOG_DBG``
     - Detailed debug output

Higher levels include all lower levels. For example, ``DXRT_LOG_LEVEL=3``
enables ERR, WRN, and INF.

Macros
------

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Macro
     - Purpose
   * - ``DXRT_LOG_MODULE_REGISTER(name, level)``
     - Registers a log module. ``name`` is the identifier used in log output
       (no quotes). Pass ``DXRT_LOG_LEVEL`` to respect the build-time
       configuration. Must be used once per module, at file or namespace scope.
   * - ``DXRT_LOG_MODULE_USE(name)``
     - Used inside a class body of a header-only template. On non-Zephyr
       builds it binds the printf fallback's compile-time module name for that
       class. See :ref:`logging-header-only-rationale`.
   * - ``DXRT_LOG_ERR``, ``DXRT_LOG_WRN``, ``DXRT_LOG_INF``, ``DXRT_LOG_DBG``
     - Emit a message at the corresponding level (printf-style arguments).

.. _logging-presets:

CMake Presets
-------------

Defined in ``cmake/presets/logging.json``; add one to a build configuration's
``inherits`` list.

.. list-table::
   :header-rows: 1
   :widths: 20 20 60

   * - Preset
     - DXRT_LOG_LEVEL
     - Enabled Macros
   * - ``log-none``
     - 0
     - None
   * - ``log-err``
     - 1
     - ``DXRT_LOG_ERR``
   * - ``log-warn``
     - 2
     - ``DXRT_LOG_ERR``, ``DXRT_LOG_WRN``
   * - ``log-info``
     - 3
     - ``DXRT_LOG_ERR``, ``DXRT_LOG_WRN``, ``DXRT_LOG_INF``
   * - ``log-debug``
     - 4
     - All

.. _logging-default-level:

Default Level
-------------

If :envvar:`DXRT_LOG_LEVEL` is not set at configure time, CMake defaults it to
``LOG_LEVEL_INF`` (3). Values outside ``0``–``4`` are rejected with a
``FATAL_ERROR`` at configure time.

The generated ``dxrt_config.h`` is force-included into every translation unit,
so ``DXRT_LOG_LEVEL`` is normally always defined. If a translation unit is
built outside that flow — an out-of-tree consumer, a standalone harness, or an
IDE/``clangd`` session without a generated config header — ``logging.hpp``
falls back to the same default and emits a ``#warning``:

.. code-block:: text

   warning: "DXRT_LOG_LEVEL is not defined; defaulting to LOG_LEVEL_INF
   (3). Ensure dxrt_config.h is force-included, or pass -DDXRT_LOG_LEVEL
   explicitly."

Without that fallback the preprocessor would evaluate the undefined symbol as
``0`` and silently compile out *all* logging.

CMake Configure-Time Messages
-----------------------------

CMake code of the framework prints through ``dxrt_log()``
(``cmake/modules/logging.cmake``) instead of calling ``message()`` directly.
Every line starts with the literal ``[DXRT]`` prefix, so framework output can
be found with ``grep`` in an application's build log, and ``DXRT_LOG_LEVEL``
filters it with the same thresholds as the C++ macros:

.. list-table::
   :header-rows: 1
   :widths: 15 25 60

   * - Level
     - ``message()`` mode
     - Printed
   * - ``FATAL``
     - ``FATAL_ERROR``
     - Always; stops processing
   * - ``ERROR``
     - ``SEND_ERROR``
     - Always; configuration continues, generation is skipped
   * - ``WARNING``
     - ``WARNING``
     - ``DXRT_LOG_LEVEL`` 2 or higher
   * - ``INFO``
     - ``STATUS``
     - ``DXRT_LOG_LEVEL`` 3 or higher (the default)
   * - ``DEBUG``
     - ``STATUS``
     - ``DXRT_LOG_LEVEL`` 4

Failures are never filtered, so ``DXRT_LOG_LEVEL=0`` hides warnings and status
output but not the reason a configure step failed. The level is resolved once
with ``dxrt_get`` (default 3).

.. code-block:: cmake

   dxrt_log(INFO "Platform: ${DXRT_PLATFORM}")
   dxrt_log(WARNING CONTEXT toolchain "No toolchain file for ${DXRT_TARGET}")
   dxrt_log(FATAL "Invalid DXRT_PLATFORM: ${DXRT_PLATFORM}\n"
                  "     Valid options: zephyr, bm, posix, noos")

The optional ``CONTEXT <subsystem>`` argument adds a lowercase subsystem name
after the prefix (``[DXRT][toolchain] ...``). Code that runs inside
``find_package(DataxRtFramework)`` uses ``dxrt_package_message()``, which takes
the same arguments and additionally honors ``QUIET``: status and warnings are
suppressed, failures are not.

Output Format
-------------

Non-Zephyr builds produce output in this format:

.. code-block:: text

   [LEVEL][module_name] function_name: message

Example output:

.. code-block:: text

   [INF][biquad_node] configure: type=BPF_0DB freq=1000.0 sections=4
   [DBG][biquad_node] configure: COEFFS[0]: B0=0.123456789 B1=0.000000000 ...
   [WRN][biquad_node] configure: Section 2 may be unstable!
   [ERR][biquad_node] poll: No output buffer set

.. note::

   This format applies to the ``printf`` fallback only. Zephyr builds use
   Zephyr's own formatting, which has no function-name field — ``function_name``
   above will not appear. Do not rely on the exact output format when parsing
   logs across platforms.

Zephyr Integration
------------------

On Zephyr builds, the logging system delegates to Zephyr's native logging
infrastructure:

* ``DXRT_LOG_MODULE_REGISTER`` and ``DXRT_LOG_MODULE_DECLARE`` wrap Zephyr's own
  ``LOG_MODULE_REGISTER`` and ``LOG_MODULE_DECLARE`` and are required for the
  ``DXRT_LOG_*`` macros below.
* ``DXRT_LOG_ERR``, ``DXRT_LOG_WRN``, ``DXRT_LOG_INF``, ``DXRT_LOG_DBG``
  delegate to Zephyr's log pipeline through the currently bound module source.
* All Zephyr logging features are available (timestamps, colors, backends).
* Header-only templates use ``DXRT_LOG_MODULE_USE`` plus one companion source
  file; see :ref:`logging-header-only-rationale`.

.. _logging-header-only-rationale:

Header-Only Template Behavior
-----------------------------

``DXRT_LOG_MODULE_REGISTER`` creates the module's registered log data, and that
definition must exist exactly once, so it cannot be placed in a reusable
header. Header-only templates therefore use ``DXRT_LOG_MODULE_USE`` inside the
class body. On Zephyr builds, reusable header code cannot legally declare
Zephyr's per-file module statics, so each template node has a companion
``.cpp`` that owns only the ``DXRT_LOG_MODULE_REGISTER``. The template
implementation stays header-only while Zephyr logs are still attributed to the
node's class-style
log source. Steps: :ref:`logging-header-only`.

Placed inside a function body, ``DXRT_LOG_MODULE_REGISTER`` follows ordinary C++
scoping, so it must be used at file or namespace scope.

Files
-----

.. list-table::
   :header-rows: 1
   :widths: 40 60

   * - File
     - Purpose
   * - ``lib/core/logging.hpp``
     - Logging macros and abstraction
   * - ``cmake/presets/logging.json``
     - CMake preset definitions
   * - ``cmake/modules/logging.cmake``
     - ``dxrt_log()`` configure-time messages

Related
-------

* :doc:`../user-guide/configure-logging`: the steps to set a level and add
  logging to a node.
* :doc:`environment-variables`: :envvar:`DXRT_LOG_LEVEL`.
