# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

include_guard(GLOBAL)
include(modules/utils)

# The functions below return values with return(PROPAGATE), which CMP0140 OLD would drop silently
# for a consumer with a low cmake_minimum_required.
cmake_policy(SET CMP0140 NEW)

#[=======================================================================[.rst:
dxrt_resolve_required_inputs
----------------------------

Resolve the inputs a toolchain variant needs, as declared by ``toolchain.env`` in ``soc.yaml``.

.. code-block:: cmake

   dxrt_resolve_required_inputs(VARIANT <variant> [INPUTS <name>...])

Each input is resolved with ``dxrt_get()`` (normal variable, cache entry, then the
environment variable of the same name) and a missing one stops the configure with a message that
names the target, the variant, the input and the accepted forms. A value that came from a normal
variable or the cache is also exported to the environment, because vendor toolchain files and
tools read it from there. The resolved value is returned as a variable of the same name.

Only framework toolchain files require these inputs: the default the framework selects, also
on a reconfigure that finds it cached, or one passed in. Application-owned toolchain files and
compiler selections own their provider inputs; platform libraries still validate the assets
they consume. On Zephyr, inputs are resolved only when auto-selection supplies the declared
variant, not when another variant or an already-loaded Zephyr owns selection.
#]=======================================================================]
function(dxrt_resolve_required_inputs)
    cmake_parse_arguments(PARSE_ARGV 0 arg "" "VARIANT" "INPUTS")
    if(NOT arg_INPUTS)
        return()
    endif()

    set(in_use "${arg_VARIANT}")
    if(DXRT_PLATFORM STREQUAL "zephyr")
        if(Zephyr_FOUND)
            return()
        endif()
        dxrt_get(auto_select VAR DXRT_ZEPHYR_AUTO_SELECT DEFAULT ON)
        if(NOT auto_select)
            return()
        endif()
        dxrt_get(in_use VAR ZEPHYR_TOOLCHAIN_VARIANT DEFAULT "${arg_VARIANT}")
    else()
        get_property(default_selected GLOBAL PROPERTY DXRT_FRAMEWORK_TOOLCHAIN_SELECTED)
        if(NOT default_selected)
            return()
        endif()
    endif()
    if(NOT in_use STREQUAL arg_VARIANT)
        return()
    endif()

    set(resolved)
    foreach(input IN LISTS arg_INPUTS)
        dxrt_get(value VAR ${input} SOURCE_VAR source)
        if(source STREQUAL "unspecified")
            dxrt_log(FATAL
                "${input} is required for ${DXRT_TARGET} on platform "
                "'${DXRT_PLATFORM}' (toolchain '${arg_VARIANT}', declared in soc.yaml "
                "toolchain.env).\n"
                "  Accepted: -D${input}=<value>, a preset cache variable, or the environment "
                "variable ${input}."
            )
        endif()
        if(NOT source STREQUAL "environment")
            set(ENV{${input}} "${value}")
        endif()
        set(${input} "${value}")
        list(APPEND resolved ${input})
    endforeach()

    foreach(input IN LISTS resolved)
        set(${input} "${${input}}" PARENT_SCOPE)
    endforeach()
endfunction()
