# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# The single entry to the framework's CMake API. The root project loads the default components
# through it before project(), and the package Config loads the components a find_package() call
# requests; neither reaches into the component machinery on its own.
#
# This file is included by path (the module path is not set up yet) and loads the logging and
# component modules, so including it makes dxrt_log(), dxrt_load_components() and
# dxrt_components_loaded() available.

include_guard(GLOBAL)

include("${CMAKE_CURRENT_LIST_DIR}/modules/components.cmake")

#[=======================================================================[.rst:
dxrt_load_framework
-------------------

Load the framework: the entry of both the root project and ``find_package(DataxRtFramework)``.

.. code-block:: cmake

   dxrt_load_framework([<component>...])

Requires ``DataxRtFramework_SOURCE_DIR``. Adds ``<root>/cmake`` to ``CMAKE_MODULE_PATH`` so the
modules can be included by name, then loads the requested components and the ones they imply
(see ``dxrt_load_components``). Without components it loads the default set, everything except
``testing``. Components that are already loaded are skipped, so a later call may add more.

Whether a request needs ``DXRT_PLATFORM`` and ``DXRT_TARGET`` follows from the components: the
``atl`` and ``platform`` components need no target.

This is a macro because loading defines targets and variables the caller reads afterwards.
Use ``dxrt_components_loaded()`` to query the result.
#]=======================================================================]
macro(dxrt_load_framework)
    if("${DataxRtFramework_SOURCE_DIR}" STREQUAL "")
        dxrt_log(FATAL "dxrt_load_framework: DataxRtFramework_SOURCE_DIR is not set")
    endif()
    if(NOT "${DataxRtFramework_SOURCE_DIR}/cmake" IN_LIST CMAKE_MODULE_PATH)
        list(APPEND CMAKE_MODULE_PATH "${DataxRtFramework_SOURCE_DIR}/cmake")
    endif()
    dxrt_load_components(${ARGN})
endmacro()
