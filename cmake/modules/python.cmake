# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

include_guard(GLOBAL)
include(modules/resolve_build)

set(_DXRT_PYTHON_MINIMUM_REQUIRED 3.13)

# Select the resolver interpreter from the configured or inferred workspace environment.
if(NOT DXRT_PYTHON_EXECUTABLE)
    dxrt_get(DXRT_VENV VAR DXRT_VENV VIRTUAL_ENV)
    if(DEFINED DXRT_VENV AND IS_READABLE "${DXRT_VENV}/bin/python3")
        set(DXRT_PYTHON_EXECUTABLE "${DXRT_VENV}/bin/python3")
        message(STATUS "[DXRT] Python (resolve): using venv at ${DXRT_VENV}")

    else()
        get_filename_component(_dxrt_workspace "${DataxRtFramework_SOURCE_DIR}/.." ABSOLUTE)
        if(IS_READABLE "${_dxrt_workspace}/.venv/bin/python3")
            set(DXRT_PYTHON_EXECUTABLE "${_dxrt_workspace}/.venv/bin/python3")
            message(STATUS "[DXRT] Python (resolve): using derived workspace venv at ${_dxrt_workspace}/.venv")
        endif()
        unset(_dxrt_workspace)
    endif()
endif()

# Share the selected environment with Zephyr and tests unless the caller explicitly
# requests a different interpreter. Set this before FindPython3 can reuse a cached result.
if(DXRT_PYTHON_EXECUTABLE AND NOT Python3_EXECUTABLE)
    set(Python3_EXECUTABLE "${DXRT_PYTHON_EXECUTABLE}")
endif()
find_package(Python3 ${_DXRT_PYTHON_MINIMUM_REQUIRED} REQUIRED)

# No datax venv found (datax_rt is already in the active venv): use the generic
# interpreter for the resolve step too.
if(NOT DXRT_PYTHON_EXECUTABLE)
    set(DXRT_PYTHON_EXECUTABLE "${Python3_EXECUTABLE}")
endif()

_dxrt_check_python_interpreter("${DXRT_PYTHON_EXECUTABLE}" "${_DXRT_PYTHON_MINIMUM_REQUIRED}")

unset(_DXRT_PYTHON_MINIMUM_REQUIRED)

set(DXRT_RESOLVE_BUILD_SCRIPT
    "${DataxRtFramework_SOURCE_DIR}/cli/src/datax_rt/core/cli_resolve_build.py"
)
if(NOT IS_READABLE "${DXRT_RESOLVE_BUILD_SCRIPT}")
    message(FATAL_ERROR
        "[DXRT] Build configuration resolver not found: ${DXRT_RESOLVE_BUILD_SCRIPT}"
    )
endif()
