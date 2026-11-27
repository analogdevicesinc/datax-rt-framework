# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Runtime activation, included by dxrt_pre_project.cmake in the application's scope (it sets
# BOARD, ZEPHYR_EXTRA_MODULES and CMAKE_TOOLCHAIN_FILE, which project() must see). Reads the
# registry values the target component set.
#
# Zephyr:  defaults for what the application has not set: board from the target, module roots
#          appended, find_package(Zephyr), the soc.yaml toolchain variant. Nothing is applied if
#          Zephyr is already loaded or DXRT_ZEPHYR_AUTO_SELECT=OFF.
# Others:  the target's toolchain variant selects CMAKE_TOOLCHAIN_FILE, as described below.
#          An explicit CMAKE_TOOLCHAIN_FILE always wins and is not verified before project().
#
# The toolchain file is found by convention: a variant with a cmake/toolchains/<variant>/
# toolchain.cmake entry point is selected by the framework, a native host build selects nothing,
# and any other variant needs an explicit CMAKE_TOOLCHAIN_FILE (bare-metal arm-none-eabi today).

include(modules/toolchain_resolution)

# Zephyr: the framework only supplies defaults, and only where the application has not already set
# up Zephyr. A value the application set (BOARD, ZEPHYR_TOOLCHAIN_VARIANT, ZEPHYR_EXTRA_MODULES, as
# a variable, cache entry or environment variable) is kept, and a Zephyr that is already loaded (west
# build, find_package(Zephyr) in the application) is left alone entirely. What the framework does
# supply (the target's board, the soc.yaml variant, its module roots, the call to find_package(Zephyr)) is
# logged with its value and source. DXRT_ZEPHYR_AUTO_SELECT=OFF is the explicit full opt-out.
if(DXRT_PLATFORM STREQUAL "zephyr")
    dxrt_get(_dxrt_zephyr_auto VAR DXRT_ZEPHYR_AUTO_SELECT DEFAULT ON
        SOURCE_VAR _dxrt_zephyr_auto_source)
else()
    set(_dxrt_zephyr_auto OFF)
endif()

if(DXRT_PLATFORM STREQUAL "zephyr" AND NOT _dxrt_zephyr_auto)
    dxrt_log(INFO "Zephyr auto-selection is off (DXRT_ZEPHYR_AUTO_SELECT=OFF from "
        "${_dxrt_zephyr_auto_source}): BOARD, ZEPHYR_TOOLCHAIN_VARIANT, ZEPHYR_EXTRA_MODULES and "
        "find_package(Zephyr) are left to the application")
elseif(DXRT_PLATFORM STREQUAL "zephyr" AND Zephyr_FOUND)
    dxrt_log(INFO "Zephyr is already loaded (BOARD=${BOARD}): the application's setup is "
        "kept; the target board, soc.yaml variant and module roots are not applied")
elseif(DXRT_PLATFORM STREQUAL "zephyr")
    # The variant soc.yaml declares unless the application chose another one. Zephyr reads the
    # variable or the environment itself, so only the soc.yaml default has to be handed over, and
    # not for the plain "zephyr" variant, which is Zephyr's own default.
    dxrt_get(_dxrt_zephyr_variant VAR ZEPHYR_TOOLCHAIN_VARIANT
        DEFAULT "${DXRT_TOOLCHAIN_VARIANT}" SOURCE_VAR _dxrt_zephyr_variant_source)
    if(_dxrt_zephyr_variant_source STREQUAL "default"
            AND NOT _dxrt_zephyr_variant STREQUAL "zephyr")
        set(ZEPHYR_TOOLCHAIN_VARIANT "${_dxrt_zephyr_variant}")
        dxrt_log(INFO "ZEPHYR_TOOLCHAIN_VARIANT: ${ZEPHYR_TOOLCHAIN_VARIANT} (soc.yaml)")
    elseif(NOT _dxrt_zephyr_variant_source STREQUAL "default")
        dxrt_log(INFO
            "ZEPHYR_TOOLCHAIN_VARIANT: ${_dxrt_zephyr_variant} (${_dxrt_zephyr_variant_source})")
    endif()

    # The Xtensa toolchain injects its simulation startup files (crt1-sim.o, libhandler-reset.a,
    # libhandlers-sim.a), which conflict with Zephyr's own startup code. Appended, so flags the
    # application set stay, and before Zephyr is loaded, so its targets inherit it.
    if(_dxrt_zephyr_variant STREQUAL "xt-clang"
            AND NOT CMAKE_EXE_LINKER_FLAGS MATCHES "(^| )-nostartfiles( |$)")
        string(STRIP "${CMAKE_EXE_LINKER_FLAGS} -nostartfiles" CMAKE_EXE_LINKER_FLAGS)
    endif()
endif()

# Zephyr knows its variant here. The other platforms resolve after their toolchain file is
# selected below, because only a framework toolchain file requires the inputs.
if(DXRT_PLATFORM STREQUAL "zephyr")
    dxrt_resolve_required_inputs(VARIANT "${DXRT_TOOLCHAIN_VARIANT}"
        INPUTS ${DXRT_TOOLCHAIN_ENV_REQUIRED})
endif()

if(DXRT_PLATFORM STREQUAL "zephyr" AND _dxrt_zephyr_auto AND NOT Zephyr_FOUND)
    if(NOT DXRT_ZEPHYR_BOARD_TARGET)
        dxrt_log(FATAL
            "Target '${DXRT_TARGET}' has no Zephyr board: its subsystem has no 'zephyr' "
            "toolchain in ${DXRT_SOC_DIR}/soc.yaml.")
    endif()
    # An explicit BOARD is the application's choice and is kept; a difference from the board the
    # target declares is reported.
    set(_dxrt_explicit_board "")
    if(DEFINED BOARD AND NOT "${BOARD}" STREQUAL "")
        set(_dxrt_explicit_board "${BOARD}")
    elseif(DEFINED ENV{BOARD} AND NOT "$ENV{BOARD}" STREQUAL "")
        set(_dxrt_explicit_board "$ENV{BOARD}")
    endif()
    string(REGEX REPLACE "^/+|/+$" "" _dxrt_explicit_board "${_dxrt_explicit_board}")
    if(_dxrt_explicit_board)
        if(NOT _dxrt_explicit_board STREQUAL DXRT_ZEPHYR_BOARD_TARGET)
            dxrt_log(WARNING
                "BOARD '${_dxrt_explicit_board}' differs from the board '${DXRT_ZEPHYR_BOARD_TARGET}' "
                "that target '${DXRT_TARGET}' builds for. BOARD is kept; drop it to build for the "
                "target's board."
            )
        endif()
        dxrt_log(INFO "Zephyr board: ${_dxrt_explicit_board} (BOARD)")
        set(BOARD "${_dxrt_explicit_board}")
    else()
        set(BOARD "${DXRT_ZEPHYR_BOARD_TARGET}")
        dxrt_log(INFO "Zephyr board: ${BOARD} (target)")
    endif()

    # Application entries first, then the framework, then the packages in resolver order.
    foreach(_dxrt_module_root IN ITEMS "${DataxRtFramework_SOURCE_DIR}" ${DXRT_RESOLVED_ZEPHYR_MODULE_ROOTS})
        if(NOT _dxrt_module_root IN_LIST ZEPHYR_EXTRA_MODULES)
            list(APPEND ZEPHYR_EXTRA_MODULES "${_dxrt_module_root}")
        endif()
    endforeach()
    # Profiling Kconfig fragments must be known before Zephyr is configured.
    dxrt_get(DXRT_WITH_PROFILING)
    dxrt_get(DXRT_PROFILING_CTF)
    if(DXRT_WITH_PROFILING)
        list(APPEND EXTRA_CONF_FILE
            "${DataxRtFramework_SOURCE_DIR}/lib/modules/profiling/zephyr/profiling.conf")
        dxrt_log(INFO "Profiling enabled: injecting profiling.conf into Zephyr build")
        if(DXRT_PROFILING_CTF)
            list(APPEND EXTRA_CONF_FILE
                "${DataxRtFramework_SOURCE_DIR}/lib/modules/profiling/zephyr/profiling_ctf.conf")
            dxrt_log(INFO "CTF profiling: injecting profiling_ctf.conf (LOG disabled)")
        endif()
    endif()
    
    set(_dxrt_app_overlay "${CMAKE_CURRENT_SOURCE_DIR}/boards/app.overlay")
    if(EXISTS "${_dxrt_app_overlay}" AND NOT _dxrt_app_overlay IN_LIST EXTRA_DTC_OVERLAY_FILE)
        list(APPEND EXTRA_DTC_OVERLAY_FILE "${_dxrt_app_overlay}")
        dxrt_log(INFO "DTC overlay: ${_dxrt_app_overlay}")
    endif()
    unset(_dxrt_app_overlay)

    # Application overlays can include the board directory's .dtsi files by name.
    if(IS_DIRECTORY "${DXRT_BOARD_DIR}" AND NOT "-I${DXRT_BOARD_DIR}" IN_LIST DTS_EXTRA_CPPFLAGS)
        list(APPEND DTS_EXTRA_CPPFLAGS "-I${DXRT_BOARD_DIR}")
        dxrt_log(INFO "DTS include directory: ${DXRT_BOARD_DIR}")
    endif()
    
    find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
elseif(NOT DXRT_PLATFORM STREQUAL "zephyr")
    set(_dxrt_user_toolchain "")
    if(DEFINED CMAKE_TOOLCHAIN_FILE AND NOT "${CMAKE_TOOLCHAIN_FILE}" STREQUAL "")
        set(_dxrt_user_toolchain "${CMAKE_TOOLCHAIN_FILE}")
    elseif(DEFINED ENV{CMAKE_TOOLCHAIN_FILE} AND NOT "$ENV{CMAKE_TOOLCHAIN_FILE}" STREQUAL "")
        set(_dxrt_user_toolchain "$ENV{CMAKE_TOOLCHAIN_FILE}")
    endif()
    set(_dxrt_toolchains "${DataxRtFramework_SOURCE_DIR}/cmake/toolchains")
    set(_dxrt_framework_toolchain FALSE)

    if(_dxrt_user_toolchain)
        # Only a framework toolchain can be recognised before project(): one of another variant is
        # rejected, and one of this variant is the framework's, whether passed in or cached by an
        # earlier configure that selected it below.
        set(_dxrt_user_real "${_dxrt_user_toolchain}")
        if(EXISTS "${_dxrt_user_toolchain}")
            file(REAL_PATH "${_dxrt_user_toolchain}" _dxrt_user_real EXPAND_TILDE)
        endif()
        file(REAL_PATH "${_dxrt_toolchains}" _dxrt_toolchains_real)
        if(_dxrt_user_real MATCHES "^${_dxrt_toolchains_real}/([^/]+)/")
            if(NOT CMAKE_MATCH_1 STREQUAL DXRT_TOOLCHAIN_VARIANT)
                dxrt_log(FATAL
                    "CMAKE_TOOLCHAIN_FILE '${_dxrt_user_toolchain}' belongs to the "
                    "'${CMAKE_MATCH_1}' toolchain, but target '${DXRT_TARGET}' on platform "
                    "'${DXRT_PLATFORM}' needs '${DXRT_TOOLCHAIN_VARIANT}'."
                )
            endif()
            set(_dxrt_framework_toolchain TRUE)
        endif()
        dxrt_log(INFO "Toolchain file: ${_dxrt_user_toolchain} (CMAKE_TOOLCHAIN_FILE)")
    elseif(EXISTS "${_dxrt_toolchains}/${DXRT_TOOLCHAIN_VARIANT}/toolchain.cmake")
        set(CMAKE_TOOLCHAIN_FILE "${_dxrt_toolchains}/${DXRT_TOOLCHAIN_VARIANT}/toolchain.cmake")
        dxrt_log(INFO
            "Toolchain file: ${CMAKE_TOOLCHAIN_FILE} (soc.yaml: ${DXRT_TOOLCHAIN_VARIANT})")
        set(_dxrt_framework_toolchain TRUE)
    elseif(NOT DXRT_TOOLCHAIN_VARIANT STREQUAL "host-gcc")
        dxrt_log(FATAL
            "Target '${DXRT_TARGET}' on platform '${DXRT_PLATFORM}' needs toolchain "
            "'${DXRT_TOOLCHAIN_VARIANT}', which the framework cannot select before project() "
            "yet. Pass -DCMAKE_TOOLCHAIN_FILE=<file> or set it as the preset \"toolchainFile\"."
        )
    endif()
    if(_dxrt_framework_toolchain)
        # The marker for dxrt_resolve_required_inputs(): an application-owned file or compiler is
        # exempt from the inputs soc.yaml declares, only a framework toolchain requires them.
        set_property(GLOBAL PROPERTY DXRT_FRAMEWORK_TOOLCHAIN_SELECTED TRUE)
    endif()
    # Before project(), which loads the toolchain file and so the vendor SDK that reads the inputs.
    dxrt_resolve_required_inputs(VARIANT "${DXRT_TOOLCHAIN_VARIANT}"
        INPUTS ${DXRT_TOOLCHAIN_ENV_REQUIRED})
endif()

foreach(_dxrt_name IN ITEMS zephyr_auto zephyr_auto_source zephyr_variant zephyr_variant_source
        explicit_board module_root
        user_toolchain toolchains user_real toolchains_real framework_toolchain)
    unset(_dxrt_${_dxrt_name})
endforeach()
unset(_dxrt_name)
