.. doc-type: how-to; audience: app-developer, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _how-to-configure-logging:

Add and Configure Logging
=========================

.. description::

   Add logging to a C++ module, set the build-time log level with a preset or
   a compiler flag, and use logging in header-only templates and in ``main``.

This guide is for application developers and contributors who add logging to a
source file, set the build-time log level, and use logging in header-only
templates. At the end, your module logs through the framework macros at the
level you chose. For the levels, macros, CMake variables and output formats,
see :doc:`../reference/logging`.

Prerequisites
-------------

* A C++ source file in a framework or package module that you can build.
* A build configuration where you can set CMake options.

Steps
-----

#. Include the header and register the module at file or namespace scope,
   passing ``DXRT_LOG_LEVEL`` so the module respects the build configuration:

   .. code-block:: cpp

      #include "logging.hpp"

      DXRT_LOG_MODULE_REGISTER(my_node, DXRT_LOG_LEVEL);

   .. note::

      A hardcoded level such as ``LOG_LEVEL_DBG`` overrides the build
      configuration. Use ``DXRT_LOG_LEVEL`` unless you have a specific reason
      to override.

#. Call the level macros:

   .. code-block:: cpp

      MyNode::MyNode() {
          DXRT_LOG_INF("MyNode created");
      }

      void MyNode::process(float* data, size_t n) {
          DXRT_LOG_DBG("Processing %zu samples", n);

          if (error_condition) {
              DXRT_LOG_ERR("Processing failed at sample %zu", i);
              return;
          }

          DXRT_LOG_INF("Processed %zu samples successfully", n);
      }

#. Set the build-time log level. If you set nothing, the level defaults to
   ``LOG_LEVEL_INF`` (3); see :ref:`logging-default-level`.

   .. tab-set::

      .. tab-item:: CMake preset (recommended)

         Add a logging preset to your build configuration's ``inherits``
         list. The available presets are listed in :ref:`logging-presets`.

         .. code-block:: json

            {
                "name": "my-build",
                "inherits": ["base", "log-info"],
                "cacheVariables": {
                    "DXRT_PLATFORM": "zephyr",
                    "DXRT_TARGET": "<board>/<soc>/<core>"
                }
            }

      .. tab-item:: Compiler flag

         Pass the level at configure time:

         .. shell::

            $cmake -DDXRT_LOG_LEVEL=4 ...

         Or set it in ``CMakeLists.txt``:

         .. code-block:: cmake

            set(DXRT_LOG_LEVEL "4" CACHE STRING "Log level (0-4)")
            find_package(DataxRtFramework 0.4.0 REQUIRED)

         Set it before ``find_package()``. A compile definition added with
         ``add_compile_definitions()`` is overridden by the generated
         ``dxrt_config.h``.

#. Build and run the application as usual.

Verify
------

On a build that is not Zephyr, each message appears on its own line in the
form ``[LEVEL][module_name] function_name: message``, for example
``[INF][my_node] ...`` for ``DXRT_LOG_INF``. A message more verbose than the
build level, such as ``DXRT_LOG_DBG`` at the default level 3, does not appear;
rebuilding with ``-DDXRT_LOG_LEVEL=4`` shows it. Zephyr builds use Zephyr's
own formatting, without the function name; see :ref:`logging-reference`.

Other Tasks
-----------

Fix the "DXRT_LOG_LEVEL Is Not Defined" Warning
***********************************************

This warning means the translation unit is not picking up the generated
``dxrt_config.h``. Force-include it, or pass ``-DDXRT_LOG_LEVEL`` explicitly.

.. _logging-header-only:

Use Logging in a Header-Only Template
*************************************

``DXRT_LOG_MODULE_REGISTER`` must appear exactly once per module, so it cannot
go in a reusable header. Instead:

#. Keep the template in its normal namespace and put ``DXRT_LOG_MODULE_USE``
   inside the class body:

   .. code-block:: cpp

      namespace ADI::dxrt {

      template<typename SampleType>
      class CounterNode : public Node {
      private:
          DXRT_LOG_MODULE_USE(CounterNode);

          // ...DXRT_LOG_DBG/DXRT_LOG_INF/etc. calls...
      };

      // ...member function definitions...

      } // namespace ADI::dxrt

#. For Zephyr builds, add a tiny companion ``.cpp`` that owns only the module
   registration:

   .. code-block:: cpp

      #include "core/logging.hpp"

      namespace ADI::dxrt {

      DXRT_LOG_MODULE_REGISTER(CounterNode, DXRT_LOG_LEVEL);

      } // namespace ADI::dxrt

   .. note::

      The companion ``.cpp`` must not contain explicit template instantiations
      or member definitions.

Zephyr logs are then attributed to the node's class-style log source, such as
``CounterNode`` or ``SineWaveNode``. Why this split is needed is described in
:ref:`logging-header-only-rationale`.

Register the Module in an Application ``main``
**********************************************

Register at namespace scope, before any header that logs. Placed inside
``main()``, Zephyr's ``DXRT_LOG_MODULE_REGISTER`` statics are visible only to
``DXRT_LOG_*`` calls lexically after that line in the same function, not to
headers ``#include``\ d above it.

.. code-block:: cpp

   // Wrong: only helps DXRT_LOG_* calls made later inside main() itself.
   int main() {
       DXRT_LOG_MODULE_REGISTER(main, DXRT_LOG_LEVEL);
       DXRT_LOG_INF("started");
   }

   // Right: at namespace scope, before any header that logs.
   DXRT_LOG_MODULE_REGISTER(main, DXRT_LOG_LEVEL);

   #include "modules/counter_node.hpp"

   int main() {
       DXRT_LOG_INF("started");
   }

Do not put ``DXRT_LOG_MODULE_REGISTER`` in a reusable header; use
``DXRT_LOG_MODULE_USE`` as described above.

Choose Levels and Keep Messages Useful
**************************************

* ``DXRT_LOG_ERR``: failures that prevent operation.
* ``DXRT_LOG_WRN``: issues that may affect behavior.
* ``DXRT_LOG_INF``: key events, configuration summaries.
* ``DXRT_LOG_DBG``: detailed data, loop iterations, coefficients.

Keep messages concise:

.. code-block:: cpp

   DXRT_LOG_INF("type=%s freq=%.1f sections=%zu", type, freq, n);

Avoid debug logging in tight loops, since it impacts performance; log summaries
instead of per-sample data.

Next Steps
----------

* :doc:`../reference/logging`: levels, macros, CMake variables, and output
  formats.
* :doc:`profile-an-application`: capture a timing trace when logs are not
  enough.
