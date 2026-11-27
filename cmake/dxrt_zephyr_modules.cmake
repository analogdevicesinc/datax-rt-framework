# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/modules/utils.cmake")

function(_dxrt_configure_zephyr_modules)
    if(NOT DATAX_RT_FRAMEWORK_ROOT)
        message(FATAL_ERROR
            "[DXRT] DATAX_RT_FRAMEWORK_ROOT must be resolved before Zephyr modules are configured."
        )
    endif()

    dxrt_get(_dxrt_module_roots MERGE VAR ZEPHYR_EXTRA_MODULES)
    set(ZEPHYR_EXTRA_MODULES "${_dxrt_module_roots}")
    foreach(_module_root IN ITEMS
            "${DATAX_RT_FRAMEWORK_ROOT}"
            ${DXRT_RESOLVED_ZEPHYR_MODULE_ROOTS})
        if(NOT _module_root IN_LIST ZEPHYR_EXTRA_MODULES)
            list(APPEND ZEPHYR_EXTRA_MODULES "${_module_root}")
        endif()
    endforeach()

    unset(_dxrt_module_roots)
    return(PROPAGATE ZEPHYR_EXTRA_MODULES)
endfunction()
