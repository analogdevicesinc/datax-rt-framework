# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.31)

# A SoC that exists only under DXRT_EXTRA_TARGETS must be resolved by the build, with no
# package root involved.
set(fixture "${CASE_DIR}/targets")
file(REMOVE_RECURSE "${CASE_DIR}")
file(MAKE_DIRECTORY "${fixture}/acme/acme100/devkit")
file(WRITE "${fixture}/acme/acme100/devkit/board.yaml" "subsystems: [main]\n")
file(WRITE "${fixture}/acme/acme100/devkit/CMakeLists.txt"
    "message(STATUS \"devkit board added\")\n")
file(WRITE "${fixture}/acme/compatibility.yaml" "family: acme\nmembers: []\n")
file(WRITE "${fixture}/acme/acme100/CMakeLists.txt"
    "message(STATUS \"acme100 soc added\")\n")
file(WRITE "${fixture}/acme/acme100/soc.yaml" [=[
family: acme

subsystems:
  main:
    arch: x86_64
    links:
      - id: in-process
        link: in-process
    toolchain:
      posix:
        variant: gcc
        triplet: x86_64-linux-gnu
]=])

file(MAKE_DIRECTORY "${CASE_DIR}/source")
file(WRITE "${CASE_DIR}/source/CMakeLists.txt" [=[
cmake_minimum_required(VERSION 3.31)
list(APPEND CMAKE_MODULE_PATH "${FRAMEWORK_ROOT}/cmake")
find_package(DataxRtFramework 0.4.0 REQUIRED)
project(extra_targets NONE)
]=])

# Other checkouts' settings must not leak into the case.
unset(ENV{CMAKE_PREFIX_PATH})
unset(ENV{DATAX_RT_PACKAGE_PATH})
unset(ENV{DATAX_RT_FRAMEWORK_WORKSPACE})
unset(ENV{DXRT_EXTRA_TARGETS})

# Directory the configure runs from; a scenario may override it.
set(WORKING_DIR "${CASE_DIR}")

# Configures the case and returns the combined output in `output` and the exit code in `result`.
function(configure)
    execute_process(
        COMMAND "${CMAKE_COMMAND}" --fresh
            -S "${CASE_DIR}/source" -B "${CASE_DIR}/build"
            "-DDataxRtFramework_DIR=${FRAMEWORK_ROOT}/cmake"
            -DDXRT_TARGET=devkit/acme100/main
            -DDXRT_PLATFORM=posix
            ${ARGN}
        WORKING_DIRECTORY "${WORKING_DIR}"
        RESULT_VARIABLE result
        OUTPUT_VARIABLE output
        ERROR_VARIABLE error
    )
    set(result "${result}" PARENT_SCOPE)
    set(output "${output}${error}" PARENT_SCOPE)
endfunction()

# The SoC and its board must each be added once and resolved to the fixture.
function(expect_soc)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "Configure (${ARGV0}) failed:\n${output}")
    endif()
    foreach(marker IN ITEMS "acme100 soc" "devkit board")
        string(REGEX MATCHALL "${marker} added" markers "${output}")
        list(LENGTH markers marker_count)
        if(NOT marker_count EQUAL 1)
            message(FATAL_ERROR
                "Configure (${ARGV0}): ${marker} added ${marker_count} times, expected once:\n${output}")
        endif()
    endforeach()
    file(READ "${CASE_DIR}/build/generated/dxrt_build_config.json" config)
    string(JSON soc_dir GET "${config}" variables DXRT_SOC_DIR)
    file(REAL_PATH "${soc_dir}" actual)
    file(REAL_PATH "${fixture}/acme/acme100" expected)
    if(NOT actual STREQUAL expected)
        message(FATAL_ERROR "Configure (${ARGV0}): DXRT_SOC_DIR is '${actual}', expected '${expected}'")
    endif()
endfunction()

if(ROUTE STREQUAL "routes")
    configure("-DDXRT_EXTRA_TARGETS=${fixture}")
    expect_soc(variable)

    set(ENV{DXRT_EXTRA_TARGETS} "${fixture}")
    configure()
    expect_soc(environment)

    # The SoC is in the second entry of a colon-separated environment value.
    file(MAKE_DIRECTORY "${CASE_DIR}/empty")
    set(ENV{DXRT_EXTRA_TARGETS} "${CASE_DIR}/empty:${fixture}")
    configure()
    expect_soc(environment_list)
elseif(ROUTE STREQUAL "not_directory")
    file(WRITE "${CASE_DIR}/not_a_directory" "")
    set(ENV{DXRT_EXTRA_TARGETS} "${CASE_DIR}/not_a_directory")
    configure()
    if(result EQUAL 0 OR NOT output MATCHES "is not a directory")
        message(FATAL_ERROR "Expected a not-a-directory failure (exit ${result}):\n${output}")
    endif()
elseif(ROUTE STREQUAL "package_root")
    # The same directory is a package root and an extra root, under two spellings.
    file(WRITE "${fixture}/dxrt-package.yaml" "layout:\n  targets: .\n")
    file(MAKE_DIRECTORY "${CASE_DIR}/sub")
    file(CREATE_LINK "${fixture}" "${CASE_DIR}/link" SYMBOLIC)
    set(ENV{DATAX_RT_PACKAGE_PATH} "${CASE_DIR}/link")
    set(ENV{DXRT_EXTRA_TARGETS} "${CASE_DIR}/sub/../targets")
    configure()
    expect_soc(package_root)
elseif(ROUTE STREQUAL "relative")
    # A relative entry is taken from the source directory (../targets), not the working
    # directory, which is chosen so that ../targets does not exist there.
    file(MAKE_DIRECTORY "${CASE_DIR}/work/deep")
    set(WORKING_DIR "${CASE_DIR}/work/deep")
    configure("-DDXRT_EXTRA_TARGETS=../targets")
    expect_soc(relative)
    # expect_soc normalises with REAL_PATH, so check the raw value separately.
    file(READ "${CASE_DIR}/build/generated/dxrt_build_config.json" config)
    string(JSON soc_dir GET "${config}" variables DXRT_SOC_DIR)
    if(NOT IS_ABSOLUTE "${soc_dir}")
        message(FATAL_ERROR "DXRT_SOC_DIR is not absolute: '${soc_dir}'")
    endif()
else()
    message(FATAL_ERROR "Unknown route: ${ROUTE}")
endif()
