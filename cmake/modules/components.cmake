# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Loading of the framework's package components. The per-component implementations are private
# to cmake/modules/components/.
#
# Each component declares what it needs, so a standalone one never pulls in the rest:
#
#   atl         dxrt::atl; standalone, needs no platform, target or toolchain
#   platform    validates DXRT_PLATFORM and DXRT_LOG_LEVEL; standalone
#   target      resolves DXRT_TARGET, the toolchain and Zephyr setup; needs platform
#   core        dxrt::core, platform layer and SoC abstractions; needs atl and target
#   components  dxrt::components and every dxrt::<module>; needs core
#   testing     dxrt::testing and the dxrt::test_* targets; needs core
#
# With no request, everything except testing is loaded.

include_guard(GLOBAL)

include("${CMAKE_CURRENT_LIST_DIR}/logging.cmake")

# Ordered so that every component follows its dependencies.
set(_DXRT_KNOWN_COMPONENTS atl platform target core components testing)
set(_DXRT_DEFAULT_COMPONENTS atl platform target core components)

set(_DXRT_DEPENDS_atl "")
set(_DXRT_DEPENDS_platform "")
set(_DXRT_DEPENDS_target platform)
set(_DXRT_DEPENDS_core atl target)
set(_DXRT_DEPENDS_components core)
set(_DXRT_DEPENDS_testing core)

# Expands a request into the components to load: the requested ones plus those they imply, in
# load order (empty request: the default set). Sets <unknown_var> to the first unrecognized
# component, or to an empty string.
#   _dxrt_resolve_components(<out_var> <unknown_var> [<component>...])
function(_dxrt_resolve_components out_var unknown_var)
    set(requested ${ARGN})
    if(NOT requested)
        set(requested ${_DXRT_DEFAULT_COMPONENTS})
    endif()

    set(resolved "")
    foreach(component IN LISTS requested)
        list(FIND _DXRT_KNOWN_COMPONENTS "${component}" index)
        if(index EQUAL -1)
            set(${unknown_var} "${component}" PARENT_SCOPE)
            set(${out_var} "" PARENT_SCOPE)
            return()
        endif()
        list(APPEND resolved ${component})
    endforeach()

    # Dependencies are declared one level deep and may chain, so close over them.
    set(grew TRUE)
    while(grew)
        set(grew FALSE)
        foreach(component IN LISTS resolved)
            foreach(dependency IN LISTS _DXRT_DEPENDS_${component})
                if(NOT dependency IN_LIST resolved)
                    list(APPEND resolved ${dependency})
                    set(grew TRUE)
                endif()
            endforeach()
        endforeach()
    endwhile()

    list(REMOVE_DUPLICATES resolved)
    set(ordered "")
    foreach(component IN LISTS _DXRT_KNOWN_COMPONENTS)
        if(component IN_LIST resolved)
            list(APPEND ordered ${component})
        endif()
    endforeach()
    set(${unknown_var} "" PARENT_SCOPE)
    set(${out_var} "${ordered}" PARENT_SCOPE)
endfunction()

#[=======================================================================[.rst:
dxrt_components_loaded
----------------------

Query whether components are loaded.

.. code-block:: cmake

   dxrt_components_loaded(<out_var> [<component>...])

Sets ``<out_var>`` to true when every requested component, and every component it implies, is
loaded. Without components it asks for the default set, which is what ``find_package`` and the
root project load: use it to ask "is the framework loaded?".

The state behind the query is the global property ``DXRT_LOADED_<component>``, for example
``DXRT_LOADED_core``. Code that may run before this file is included, such as the Config file of
a dependent package, reads that property directly:

.. code-block:: cmake

   get_property(loaded GLOBAL PROPERTY DXRT_LOADED_components)

Setting either is the job of ``dxrt_load_components()`` alone.
#]=======================================================================]
function(dxrt_components_loaded out_var)
    _dxrt_resolve_components(resolved unknown ${ARGN})
    set(all_loaded TRUE)
    foreach(component IN LISTS resolved)
        get_property(loaded GLOBAL PROPERTY DXRT_LOADED_${component})
        if(NOT loaded)
            set(all_loaded FALSE)
        endif()
    endforeach()
    set(${out_var} ${all_loaded} PARENT_SCOPE)
endfunction()

#[=======================================================================[.rst:
dxrt_load_components
--------------------

.. code-block:: cmake

   dxrt_load_components([<component>...])

Load the requested components and the ones they imply, skipping those already
loaded. Requires ``DataxRtFramework_SOURCE_DIR``. An unknown component is a fatal
error.

This is a macro because loading defines targets and variables such as
``DXRT_PLATFORM`` that the caller reads afterwards. Entry points call
``dxrt_load_framework()`` from ``cmake/dxrt_default.cmake`` instead, which prepares the module
path first.
#]=======================================================================]
macro(dxrt_load_components)
    _dxrt_resolve_components(_dxrt_resolved _dxrt_unknown ${ARGN})
    if(_dxrt_unknown)
        message(FATAL_ERROR "dxrt_load_components: unknown component '${_dxrt_unknown}'")
    endif()
    foreach(_dxrt_component IN LISTS _dxrt_resolved)
        get_property(_dxrt_is_loaded GLOBAL PROPERTY DXRT_LOADED_${_dxrt_component})
        if(NOT _dxrt_is_loaded)
            include(modules/components/_${_dxrt_component})
            set_property(GLOBAL PROPERTY DXRT_LOADED_${_dxrt_component} TRUE)
        endif()
    endforeach()
    unset(_dxrt_resolved)
    unset(_dxrt_unknown)
    unset(_dxrt_component)
    unset(_dxrt_is_loaded)
endmacro()
