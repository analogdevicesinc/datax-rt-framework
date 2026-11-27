# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.31)

# zephyr for the M55s, posix for the A32 (Linux) and the PC
set(DXRT_PLATFORM "zephyr" CACHE STRING "Platform (zephyr or posix)")
set(DXRT_TARGET "ensemble_e8_dk/ae822fa0e5597ls0/rtss_he" CACHE STRING "Target board/SoC/subsystem")
find_package(DataxRtFramework 0.4.0 REQUIRED
    HINTS "$ENV{DATAX_RT_FRAMEWORK_ROOT}"
)

project(e8_linux_chain LANGUAGES C CXX)

if(DXRT_TARGET_SUBSYSTEM STREQUAL "rtss_he")
    target_sources(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/main_rtss_he.cpp)
    target_link_libraries(app PRIVATE dxrt::sinewave)

elseif(DXRT_TARGET_SUBSYSTEM STREQUAL "rtss_hp")
    target_sources(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/main_rtss_hp.cpp)
    target_link_libraries(app PRIVATE dxrt::gain dxrt::iio)

elseif(DXRT_TARGET_SUBSYSTEM STREQUAL "apss")
    add_executable(app src/main_a32.cpp)
    target_link_libraries(app PRIVATE
        dxrt::gain dxrt::thread_per_task_executor dxrt::stream_transport
    )
    # It runs in place from the rootfs in MRAM, which stores it uncompressed
    target_link_options(app PRIVATE -Wl,--strip-all)

else()
    add_executable(app src/main_pc.cpp)
    target_link_libraries(app PRIVATE dxrt::stream_transport)
endif()

# host_config.hpp makes the shared-memory links (the PC just doesn't use them)
target_link_libraries(app PRIVATE dxrt::shm_link)

target_include_directories(app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
