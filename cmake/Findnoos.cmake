# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# ==============================================================================
# FindNOOS.cmake - no-OS Library Integration
# ==============================================================================
#
# Provides dual-mode no-OS integration:
# 1. CMake Library Mode (DXRT_PLATFORM != noos) - INTERFACE target with IIO sources
# 2. Native CMake Mode (DXRT_PLATFORM == noos) - Full no-OS STATIC library via FetchContent
#
# Usage:
#   find_package(noos REQUIRED)
#
# ==============================================================================

# Prevent multiple inclusions
if(NOOS_FOUND)
    message(STATUS "[FindNOOS] Already found - skipping")
    return()
endif()

include(FetchContent)
include(FindPackageHandleStandardArgs)

set(NOOS_FOUND TRUE)
set(NOOS_VERSION "last_commit")
set(NOOS_COMMIT "2d2cc28321924374f872c456607253fc77142f18")

message(STATUS "[FindNOOS] Platform: ${DXRT_PLATFORM}")

# ==============================================================================
# Native CMake Mode (bare-metal via upstream CMake build)
# ==============================================================================

if(DXRT_PLATFORM STREQUAL "noos")
    message(STATUS "[FindNOOS] Native CMake mode - building no-OS as STATIC library")

    # PLATFORM/TARGET/TARGET_NUM/BOARD_CONFIG_FILE are the variable names no-OS's
    # top-level CMakeLists.txt reads (via `no_os_require` / `${VAR}` expansion).
    # They are set as plain, directory-scoped variables (not cache): they
    # propagate into no-OS's add_subdirectory scope via FetchContent, and using
    # generic unprefixed names in the global cache would risk collisions.
    #
    # Derive them from the resolved DXRT target rather than hardcoding, so the
    # SoC/family come from DXRT_TARGET (board/soc/subsystem) and its soc.yaml.
    include(modules/noos_target)
    dxrt_noos_derive_target("${DXRT_SOC}" "${DXRT_COMPAT_FAMILY}"
        PLATFORM TARGET TARGET_NUM)

    set(PLATFORM "${PLATFORM}" CACHE STRING "no-OS platform" FORCE)
    set(TARGET "${TARGET}" CACHE STRING "no-OS target SoC" FORCE)
    set(TARGET_NUM "${TARGET_NUM}" CACHE STRING "no-OS target number" FORCE)
    set(NO_OS_LIBRARY_TYPE "STATIC" CACHE STRING "" FORCE)
    set(USE_VENDOR_TOOLCHAIN ON CACHE BOOL "" FORCE)

    # Defconfig for our target (driver/IIO selection via Kconfig).
    # no-OS prepends board_configs/<PLATFORM>/ to this value, so it must be a
    # plain filename — not an absolute path.
    set(BOARD_CONFIG_FILE "dxrt_defconfig")

    set(_dxrt_defconfig "${CMAKE_CURRENT_LIST_DIR}/../lib/platforms/noos/dxrt_defconfig")
    set(_dxrt_patch "${CMAKE_CURRENT_LIST_DIR}/../lib/platforms/noos/noos.patch")

    find_program(PATCH_PROGRAM patch REQUIRED)
    FetchContent_Declare(no-os-core
        URL https://github.com/analogdevicesinc/no-OS/archive/${NOOS_COMMIT}.zip
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        PATCH_COMMAND ${PATCH_PROGRAM} -p1 -i "${_dxrt_patch}"
        COMMAND ${CMAKE_COMMAND} -E copy "${_dxrt_defconfig}"
            "<SOURCE_DIR>/board_configs/${PLATFORM}/dxrt_defconfig"
    )
    set(_noos_src_dir "${FETCHCONTENT_BASE_DIR}")
    if(NOT _noos_src_dir)
        set(_noos_src_dir "${CMAKE_BINARY_DIR}/_deps")
    endif()
    set(_noos_src_dir "${_noos_src_dir}/no-os-core-src")
    if(NOT CMAKE_TOOLCHAIN_FILE)
        set(CMAKE_TOOLCHAIN_FILE
            "${_noos_src_dir}/drivers/platform/${PLATFORM}/toolchain.cmake"
            CACHE FILEPATH "no-OS toolchain (set by FindNOOS)" FORCE)
    endif()
    unset(_noos_src_dir)
    FetchContent_MakeAvailable(no-os-core)

    target_compile_options(no-os PRIVATE -w)

    set(NOOS_ROOT "${no-os-core_SOURCE_DIR}" CACHE PATH "no-OS source root" FORCE)

    # Treat no-OS include directories as SYSTEM so vendor SDK warnings
    # (-Wuseless-cast, -Wcast-qual, etc.) don't fire in our translation units.
    set_target_properties(no-os PROPERTIES SYSTEM TRUE)

    # Alias so framework modules linking "noos" (via BM_DEPENDENCIES) resolve
    # to the upstream "no-os" STATIC library target.
    if(NOT TARGET noos)
        add_library(noos INTERFACE)
        target_link_libraries(noos INTERFACE no-os)

        # Propagate memory layout linker flags from no-OS's platform definition.
        # Without these, the SDK linker script cannot resolve FLASH/SRAM regions.
        set(_mem_layout "${NOOS_ROOT}/drivers/platform/${PLATFORM}/${TARGET}/memory_layout.cmake")
        if(EXISTS "${_mem_layout}")
            include("${_mem_layout}")
            separate_arguments(_mem_flags UNIX_COMMAND "${MCU_LINKER_FLAGS}")
            target_link_options(noos INTERFACE ${_mem_flags})
        endif()
    endif()

    message(STATUS "[FindNOOS] no-OS library built at ${NOOS_ROOT}")

# ==============================================================================
# CMake Library Mode (Zephyr/POSIX - INTERFACE target with IIO sources)
# ==============================================================================

else()
    message(STATUS "[FindNOOS] CMake library mode (INTERFACE target)")

    # Download sources only (no CMake build — we just need the .c/.h files)
    find_program(PATCH_PROGRAM patch REQUIRED)
    FetchContent_Declare(
        no_os_project
        URL https://github.com/analogdevicesinc/no-OS/archive/${NOOS_COMMIT}.zip
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        PATCH_COMMAND ${PATCH_PROGRAM} -p1 -i
            "${CMAKE_CURRENT_LIST_DIR}/../lib/platforms/noos/noos.patch"
        SOURCE_SUBDIR _do_not_add  # nonexistent subdir prevents add_subdirectory
    )
    FetchContent_MakeAvailable(no_os_project)
    set(NOOS_ROOT "${no_os_project_SOURCE_DIR}" CACHE PATH "no-OS source root" FORCE)

    # Create INTERFACE target with IIO subsystem sources
    if(NOT TARGET noos)
        add_library(noos INTERFACE)

        set(_noos_sources
            ${NOOS_ROOT}/iio/iio.c
            ${NOOS_ROOT}/iio/iiod.c
            ${NOOS_ROOT}/iio/iio_app/iio_app.c
            ${NOOS_ROOT}/util/no_os_alloc.c
            ${NOOS_ROOT}/util/no_os_circular_buffer.c
            ${NOOS_ROOT}/util/no_os_mutex.c
            ${NOOS_ROOT}/util/no_os_util.c
            ${NOOS_ROOT}/drivers/api/no_os_uart.c
        )
        set_source_files_properties(${_noos_sources} PROPERTIES
            COMPILE_OPTIONS "-w"
        )
        target_sources(noos INTERFACE ${_noos_sources})

        target_include_directories(noos SYSTEM INTERFACE
            ${NOOS_ROOT}/include
            ${NOOS_ROOT}/iio
            ${NOOS_ROOT}/iio/iio_app
        )

        target_compile_definitions(noos INTERFACE IIO_SUPPORT)

        # Platform-specific adapters
        if(DXRT_PLATFORM STREQUAL "zephyr")
            target_link_libraries(noos INTERFACE zephyr_interface)
            target_include_directories(noos INTERFACE
                ${DataxRtFramework_SOURCE_DIR}/lib/modules/iio/zephyr
            )
            message(STATUS "[FindNOOS] Zephyr adapter configured")
        elseif(DXRT_PLATFORM STREQUAL "posix")
            target_compile_definitions(noos INTERFACE
                LINUX_PLATFORM
                NO_OS_NETWORKING
                DISABLE_SECURE_SOCKET
            )
            target_sources(noos INTERFACE
                ${NOOS_ROOT}/network/linux_socket/linux_socket.c
                ${NOOS_ROOT}/network/tcp_socket.c
                ${NOOS_ROOT}/drivers/platform/linux/linux_delay.c
            )
            target_include_directories(noos INTERFACE
                ${NOOS_ROOT}/network
                ${NOOS_ROOT}/network/linux_socket
                ${NOOS_ROOT}/drivers/platform/linux
                ${DataxRtFramework_SOURCE_DIR}/lib/modules/iio/posix
            )
            message(STATUS "[FindNOOS] POSIX adapter configured")
        endif()
    endif()
endif()

# Standard find_package handling
find_package_handle_standard_args(noos
    FOUND_VAR NOOS_FOUND
    REQUIRED_VARS NOOS_ROOT
    VERSION_VAR NOOS_VERSION
)
