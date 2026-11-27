# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Loads the `target` component: DXRT_TARGET and the build-configuration registry. Selecting the
# toolchain and Zephyr happens right after, in dxrt_activation.cmake, before project(); the
# checks that need the compiler run with the `core` component.

include_guard(GLOBAL)

include(modules/python)

# Target configuration
dxrt_get(DXRT_TARGET)
if(NOT DEFINED DXRT_TARGET OR DXRT_TARGET STREQUAL "")
    dxrt_log(FATAL
        "DXRT_TARGET is not set.\n"
        "  Pass -DDXRT_TARGET=<board>/<soc>/<subsystem>, or host[/<arch>] for a POSIX build,\n"
        "  on the cmake command line, or set it in a preset's cacheVariables."
    )
endif()

include(modules/compatibility)

# soc.yaml must declare a toolchain entry for the requested platform; an empty variant means the
# platform is unsupported. Reported before project() picks a compiler.
if(NOT DXRT_TOOLCHAIN_VARIANT)
    dxrt_log(FATAL
        "Target '${DXRT_TARGET}' does not support platform '${DXRT_PLATFORM}'.\n"
        "  The soc.yaml for subsystem '${DXRT_TARGET_SUBSYSTEM}' has no toolchain entry "
        "for '${DXRT_PLATFORM}'.\n"
        "  Check soc.yaml or use a supported platform."
    )
endif()
