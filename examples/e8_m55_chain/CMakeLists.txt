# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.31)

set(DXRT_PLATFORM "zephyr")
set(DXRT_TARGET "ensemble_e8_dk/ae822fa0e5597ls0/rtss_he" CACHE STRING "Target board/SoC/subsystem")
find_package(DataxRtFramework 0.4.0 REQUIRED
    HINTS "$ENV{DATAX_RT_FRAMEWORK_ROOT}"
)

project(e8_m55_chain LANGUAGES C CXX)

target_link_libraries(app PRIVATE dxrt::shm_link)

# Select main source based on subsystem (last component of DXRT_TARGET)
if(DXRT_TARGET_SUBSYSTEM STREQUAL "rtss_he")
    set(MAIN_SOURCE src/main_rtss_he.cpp)

    target_link_libraries(app PRIVATE dxrt::sinewave)

elseif(DXRT_TARGET_SUBSYSTEM STREQUAL "rtss_hp")
    set(MAIN_SOURCE src/main_rtss_hp.cpp)

    target_link_libraries(app PRIVATE dxrt::gain dxrt::iio)
endif()

target_sources(app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/${MAIN_SOURCE}
)

target_include_directories(app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
