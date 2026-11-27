# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# xt-clang — generic
# Resolves DXRT_TOOLCHAIN_HOME: cache → $XTENSA_TOOLCHAIN_PATH/$TOOLCHAIN_VER/XtensaTools

if(NOT DEFINED DXRT_TOOLCHAIN_HOME)
    set(DXRT_TOOLCHAIN_HOME
        "$ENV{XTENSA_TOOLCHAIN_PATH}/$ENV{TOOLCHAIN_VER}/XtensaTools"
        CACHE PATH "Xtensa XtensaTools installation root" FORCE)
    message(STATUS "[DXRT] DXRT_TOOLCHAIN_HOME: ${DXRT_TOOLCHAIN_HOME} (XTENSA env)")
else()
    message(STATUS "[DXRT] DXRT_TOOLCHAIN_HOME: ${DXRT_TOOLCHAIN_HOME} (CMake cache)")
endif()
