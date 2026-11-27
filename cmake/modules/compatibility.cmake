# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# ==============================================================================
# compatibility.cmake — build-configuration resolution
#
# Requires:
#   DXRT_TARGET
#   DXRT_PLATFORM
#   DataxRtFramework_SOURCE_DIR
#
# Optional environment / cache variables honoured here:
#   DATAX_RT_PACKAGE_PATH — colon-separated package root directories (each entry is one package)
#   DXRT_EXTRA_TARGETS    — directories searched for SoC descriptors, after the framework's own
#                           and the packages' target roots. Only the environment value is split
#                           on ":"; a -D value is a single entry unless it is a ";" list.
#                           Relative entries are taken from the top-level source directory.
# ==============================================================================

include_guard(GLOBAL)
include(modules/json)
include(modules/resolve_build)

dxrt_get(DXRT_EXTRA_TARGETS MERGE PATH_LIST)
set(_dxrt_extra_target_args)
if(DXRT_EXTRA_TARGETS)
    set(_dxrt_extra_target_args EXTRA_TARGET_ROOTS ${DXRT_EXTRA_TARGETS})
endif()

set(DXRT_PACKAGE_REGISTRY "${CMAKE_BINARY_DIR}/generated/dxrt_build_config.json")
_dxrt_resolve_build(
    PYTHON "${DXRT_PYTHON_EXECUTABLE}"
    SCRIPT "${DXRT_RESOLVE_BUILD_SCRIPT}"
    FRAMEWORK_ROOT "${DataxRtFramework_SOURCE_DIR}"
    TARGET "${DXRT_TARGET}"
    PLATFORM "${DXRT_PLATFORM}"
    ${_dxrt_extra_target_args}
    OUT "${DXRT_PACKAGE_REGISTRY}"
)

_dxrt_registry_set_variables("${DXRT_PACKAGE_REGISTRY}")
_dxrt_registry_set_defaults("${DXRT_PACKAGE_REGISTRY}")
_dxrt_registry_get_package_paths(
    "${DXRT_PACKAGE_REGISTRY}" modules DXRT_PACKAGE_MODULE_PATH)
_dxrt_registry_get_package_paths(
    "${DXRT_PACKAGE_REGISTRY}" targets DXRT_PACKAGE_TARGET_PATH)

# Register SoC and board descriptor files as configure-time dependencies so CMake
# re-runs configure whenever the target layout changes.
foreach(_dep_file IN ITEMS
    "${DXRT_SOC_DIR}/soc.yaml"
    "${DXRT_BOARD_DIR}/board.yaml"
    "${DXRT_SOC_DIR}/compatibility.yaml"
    "${DXRT_SOC_DIR}/../compatibility.yaml"
)
    if(EXISTS "${_dep_file}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_dep_file}")
    endif()
endforeach()

dxrt_log(INFO "Target:  ${DXRT_TARGET}")
dxrt_log(INFO "SoC dir: ${DXRT_SOC_DIR}")
