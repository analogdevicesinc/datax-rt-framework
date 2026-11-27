# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Runs the standalone build-configuration resolver for modules/compatibility, keeping package-root
# discovery and the resolver command line in one place.
#
# Deliberately free of project(), so the pre-project() activation can use it before
# find_package(DataxRtFramework) has loaded the framework.

include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/logging.cmake")

# Collects package roots from the cache/variable and the environment into the two named output
# variables, rejecting entries that are not directories.
function(_dxrt_collect_explicit_package_roots explicit_var environment_var)
    set(_explicit)
    if(DEFINED CACHE{DATAX_RT_PACKAGE_PATH} AND NOT "$CACHE{DATAX_RT_PACKAGE_PATH}" STREQUAL "")
        file(TO_CMAKE_PATH "$CACHE{DATAX_RT_PACKAGE_PATH}" _explicit)
    elseif(DEFINED DATAX_RT_PACKAGE_PATH AND NOT DATAX_RT_PACKAGE_PATH STREQUAL "")
        file(TO_CMAKE_PATH "${DATAX_RT_PACKAGE_PATH}" _explicit)
    endif()
    set(_environment)
    if(DEFINED ENV{DATAX_RT_PACKAGE_PATH} AND NOT "$ENV{DATAX_RT_PACKAGE_PATH}" STREQUAL "")
        file(TO_CMAKE_PATH "$ENV{DATAX_RT_PACKAGE_PATH}" _environment)
    endif()

    foreach(_root IN LISTS _explicit _environment)
        if(NOT IS_DIRECTORY "${_root}")
            dxrt_log(FATAL
                "DATAX_RT_PACKAGE_PATH: '${_root}' is not a package directory.")
        endif()
    endforeach()

    set(${explicit_var} "${_explicit}" PARENT_SCOPE)
    set(${environment_var} "${_environment}" PARENT_SCOPE)
endfunction()

# Directories that may hold installed packages: the framework's own share dir and every
# <prefix>/share/dataxrt/packages on CMAKE_PREFIX_PATH.
function(_dxrt_collect_installed_package_roots framework_root out_var)
    set(_roots)
    get_filename_component(_share_root "${framework_root}/.." ABSOLUTE)
    if(IS_DIRECTORY "${_share_root}/packages")
        list(APPEND _roots "${_share_root}/packages")
    endif()

    set(_prefixes ${CMAKE_PREFIX_PATH})
    if(DEFINED ENV{CMAKE_PREFIX_PATH} AND NOT "$ENV{CMAKE_PREFIX_PATH}" STREQUAL "")
        file(TO_CMAKE_PATH "$ENV{CMAKE_PREFIX_PATH}" _environment_prefixes)
        list(APPEND _prefixes ${_environment_prefixes})
    endif()
    foreach(_prefix IN LISTS _prefixes)
        if(IS_DIRECTORY "${_prefix}/share/dataxrt/packages")
            list(APPEND _roots "${_prefix}/share/dataxrt/packages")
        endif()
    endforeach()

    list(REMOVE_DUPLICATES _roots)
    set(${out_var} "${_roots}" PARENT_SCOPE)
endfunction()

# _dxrt_resolve_build(
#     PYTHON <interpreter> SCRIPT <cli_resolve_build.py> FRAMEWORK_ROOT <dir>
#     TARGET <target> PLATFORM <platform>
#     [EXTRA_TARGET_ROOTS <dir>...]
#     OUT <file>)
#
# EXTRA_TARGET_ROOTS are additional directories searched for SoC descriptors (DXRT_EXTRA_TARGETS);
# every entry must be a directory.
#
# Writes OUT, a JSON file read with the private registry helpers from json.cmake.
# Reads DXRT_REQUIRED_PACKAGE_IDS from the caller's scope; when it is undefined every discovered
# package is considered.
function(_dxrt_resolve_build)
    cmake_parse_arguments(PARSE_ARGV 0 arg ""
        "PYTHON;SCRIPT;FRAMEWORK_ROOT;TARGET;PLATFORM;OUT" "EXTRA_TARGET_ROOTS")
    if(arg_UNPARSED_ARGUMENTS OR arg_KEYWORDS_MISSING_VALUES)
        dxrt_log(FATAL
            "Invalid arguments to _dxrt_resolve_build. "
            "Unparsed: '${arg_UNPARSED_ARGUMENTS}'; "
            "missing values for: '${arg_KEYWORDS_MISSING_VALUES}'."
        )
    endif()

    foreach(_required IN ITEMS PYTHON SCRIPT FRAMEWORK_ROOT TARGET PLATFORM OUT)
        if(NOT arg_${_required})
            dxrt_log(FATAL "_dxrt_resolve_build: ${_required} is required")
        endif()
    endforeach()

    _dxrt_collect_explicit_package_roots(_explicit_roots _environment_roots)
    _dxrt_collect_installed_package_roots("${arg_FRAMEWORK_ROOT}" _installed_roots)

    # The workspace is an explicit input, never guessed from the framework location: a variable,
    # cache entry or preset, then DATAX_RT_FRAMEWORK_WORKSPACE. Without either, the resolver looks
    # for a datax-rt-workspace.yaml above the framework and otherwise runs without a workspace.
    dxrt_get(_workspace_root VAR DATAX_RT_FRAMEWORK_WORKSPACE)
    set(_workspace_args)
    if(_workspace_root)
        list(APPEND _workspace_args --workspace-root "${_workspace_root}")
    endif()

    set(_selected_args)
    if(DEFINED DXRT_REQUIRED_PACKAGE_IDS)
        set(_ids ${DXRT_REQUIRED_PACKAGE_IDS})
        list(REMOVE_DUPLICATES _ids)
        list(APPEND _selected_args --selected-package-ids ${_ids})
    else()
        dxrt_log(INFO "No packages were selected; considering every discovered package")
    endif()

    set(_extra_target_args)
    set(_extra_roots)
    foreach(_root IN LISTS arg_EXTRA_TARGET_ROOTS)
        # Relative entries are taken from the top-level source directory, not the working one.
        cmake_path(ABSOLUTE_PATH _root BASE_DIRECTORY "${CMAKE_SOURCE_DIR}" NORMALIZE)
        if(NOT IS_DIRECTORY "${_root}")
            dxrt_log(FATAL "DXRT_EXTRA_TARGETS: '${_root}' is not a directory.")
        endif()
        list(APPEND _extra_roots "${_root}")
    endforeach()
    if(_extra_roots)
        list(APPEND _extra_target_args --extra-target-roots ${_extra_roots})
    endif()

    cmake_path(GET arg_OUT PARENT_PATH _out_dir)
    file(MAKE_DIRECTORY "${_out_dir}")
    execute_process(
        COMMAND "${arg_PYTHON}" "${arg_SCRIPT}"
            --target "${arg_TARGET}"
            --platform "${arg_PLATFORM}"
            --framework-root "${arg_FRAMEWORK_ROOT}"
            ${_workspace_args}
            --explicit-package-roots ${_explicit_roots}
            --environment-package-roots ${_environment_roots}
            ${_selected_args}
            ${_extra_target_args}
            --installed-package-roots ${_installed_roots}
            --out "${arg_OUT}"
        RESULT_VARIABLE _result
        OUTPUT_VARIABLE _output
        ERROR_VARIABLE _error
    )
    # The resolver reports each package one tier shadows on stdout, as "[dxrt-resolve-build] ...".
    string(REGEX REPLACE "\n+$" "" _output "${_output}")
    if(_output)
        string(REPLACE "\n" ";" _notes "${_output}")
        foreach(_note IN LISTS _notes)
            message(STATUS "${_note}")
        endforeach()
    endif()
    if(_result)
        # _result is the exit status, or the system's error text when the interpreter could not
        # be started, in which case _error is empty and only the path explains the failure.
        dxrt_log(FATAL
            "Build configuration resolution failed for "
            "'${arg_TARGET}' / '${arg_PLATFORM}' (${arg_PYTHON}, exit status: ${_result}):\n"
            "${_error}"
        )
    endif()
endfunction()

# Fails, naming the interpreter, unless <python> starts and is at least <minimum>. The resolver
# imports the CLI package, which needs a recent Python; without this check an old interpreter
# only shows up as an ImportError traceback.
function(_dxrt_check_python_interpreter python minimum)
    execute_process(
        COMMAND "${python}" -c "import sys; print('%d.%d.%d' % sys.version_info[:3])"
        RESULT_VARIABLE _result
        OUTPUT_VARIABLE _version
        ERROR_VARIABLE _error
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )
    if(_result)
        dxrt_log(FATAL
            "Cannot run the Python interpreter '${python}' "
            "(exit status: ${_result}):\n${_error}"
        )
    endif()
    if(_version VERSION_LESS minimum)
        dxrt_log(FATAL
            "The Python interpreter '${python}' is ${_version}, but the build resolver "
            "needs ${minimum} or newer. Set DXRT_VENV or DXRT_PYTHON_EXECUTABLE to a newer one."
        )
    endif()
endfunction()
