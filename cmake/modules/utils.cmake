# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

include_guard(GLOBAL)

#[=======================================================================[.rst:
dxrt_get
--------

Resolve a variable that configures the framework, or collect a list of values for it.

.. code-block:: cmake

   dxrt_get(<variable>
     [VAR <name>...]
     [ENV <name>... | NO_ENV]
     [DEFAULT <value>]
     [SOURCE_VAR <variable>]
     [REQUIRED]
   )
   dxrt_get(<variable> MERGE [REVERSE] [PATH_LIST] [VAR <name>...])

Single-value form: the first non-empty source wins, highest precedence first.

1. ``normal``: a normal variable, for example ``set()`` before ``find_package()``.
2. ``cache``: a ``-D`` option, a preset ``cacheVariables`` entry or a value kept from an earlier
   configure. CMake does not record which of them wrote an entry, so they share this source, and
   a normal variable equal to the cache value is reported as ``cache``.
3. ``environment``: ``$ENV{<name>}``. It is never written to the cache.
4. ``default``: the ``DEFAULT`` value. The caller chooses it, so a default derived from other data
   (a target description, another input) is computed before the call.

An empty value counts as unspecified, so a setting that needs a "disabled" state must have its own
named value.

Options:
  ``REQUIRED``
    Stop with a message naming the accepted sources when no source supplies a value.
  ``NO_ENV``
    Do not read the environment, for inputs only the caller or the target description may set.
  ``MERGE``
    Collect the values of all sources into a list instead of stopping at the first one, normal
    variable first. Duplicates are removed, keeping the highest-ranked occurrence. The
    single-value arguments ``ENV``, ``NO_ENV``, ``DEFAULT``, ``SOURCE_VAR`` and
    ``REQUIRED`` cannot be combined with it.
  ``REVERSE``
    With ``MERGE``, build the list from the lowest-ranked source up. Duplicates still keep their
    highest-ranked occurrence.
  ``PATH_LIST``
    With ``MERGE``, split environment values with the host path-list separator.

One-value arguments:
  ``DEFAULT <value>``
    Value used when no other source supplies one. An empty value is unspecified.
  ``SOURCE_VAR <variable>``
    Variable that receives ``normal``, ``cache``, ``environment``, ``default`` or
    ``unspecified``. Defaults to ``<variable>_SOURCE``.

Multi-value arguments:
  ``VAR <name>...``
    Names to look up as normal variables and cache entries. Defaults to ``<variable>``. Source
    precedence wins over name order: a normal variable for a later name beats a cache entry for
    an earlier one. Within one source the names are tried in order.
  ``ENV <name>...``
    Environment variables to read, in order. Defaults to the ``VAR`` names.

Outputs and side effects:
  Sets ``<variable>`` and ``SOURCE_VAR`` in the caller's scope. When no source supplies a value
  ``<variable>`` is left untouched and the source is ``unspecified``. Does not write to the
  cache or the environment.

Examples:

.. code-block:: cmake

   dxrt_get(DXRT_LOG_LEVEL DEFAULT 3)
   dxrt_get(DXRT_VENV ENV DXRT_VENV VIRTUAL_ENV)
   dxrt_get(DXRT_TARGET REQUIRED SOURCE_VAR target_source)
   dxrt_get(paths MERGE PATH_LIST VAR DXRT_EXTRA_MODULES)
#]=======================================================================]
function(dxrt_get variable)
    # PARSE_ARGV keeps a list-valued DEFAULT as one argument.
    cmake_parse_arguments(PARSE_ARGV 1 DXRT_GET "MERGE;REVERSE;PATH_LIST;NO_ENV;REQUIRED"
        "DEFAULT;SOURCE_VAR" "VAR;ENV")
    # An empty DEFAULT is "unspecified", which is what the tier means anyway.
    list(REMOVE_ITEM DXRT_GET_KEYWORDS_MISSING_VALUES DEFAULT)
    if(DXRT_GET_UNPARSED_ARGUMENTS OR DXRT_GET_KEYWORDS_MISSING_VALUES)
        message(FATAL_ERROR "dxrt_get(${variable}): invalid arguments")
    endif()
    if(DXRT_GET_MERGE AND (DXRT_GET_NO_ENV OR DXRT_GET_ENV OR DXRT_GET_REQUIRED OR
       DXRT_GET_DEFAULT OR DXRT_GET_SOURCE_VAR))
        message(FATAL_ERROR
            "dxrt_get(${variable}): ENV, NO_ENV, DEFAULT, REQUIRED and SOURCE_VAR "
            "are single-value options and cannot be combined with MERGE")
    endif()
    if(DXRT_GET_NO_ENV AND DXRT_GET_ENV)
        message(FATAL_ERROR "dxrt_get(${variable}): ENV and NO_ENV are mutually exclusive")
    endif()

    if(DXRT_GET_REVERSE AND NOT DXRT_GET_MERGE)
        message(FATAL_ERROR "dxrt_get(... REVERSE) requires MERGE")
    endif()
    if(DXRT_GET_PATH_LIST AND NOT DXRT_GET_MERGE)
        message(FATAL_ERROR "dxrt_get(... PATH_LIST) requires MERGE")
    endif()

    if(NOT DEFINED DXRT_GET_VAR)
        set(DXRT_GET_VAR "${variable}")
    endif()
    if(NOT DXRT_GET_SOURCE_VAR)
        set(DXRT_GET_SOURCE_VAR "${variable}_SOURCE")
    endif()

    # Snapshot current-scope values before clearing, so they can be consulted
    # as the lowest-priority scope without being confused with cache entries.
    # Only snapshot variables that are actually defined — an undefined variable
    # must NOT be treated as an empty-string match for scope 3.
    foreach(_var IN LISTS DXRT_GET_VAR)
        if(DEFINED ${_var})
            set(_local_${_var} "${${_var}}")
        endif()
        unset(${_var})
    endforeach()

    set(${variable} "")

    if(DXRT_GET_MERGE)
        # Build the merged list scope by scope. REVERSE flips the construction
        # order (so the lowest-precedence scope leads) before deduplication.
        # Scope tokens are lowercase on purpose: a bare "CACHE" element would
        # be parsed by set() as the CACHE keyword.
        set(_scopes "local;cache;env")
        if(DXRT_GET_REVERSE)
            list(REVERSE _scopes)
        endif()

        foreach(_scope IN LISTS _scopes)
            foreach(_var IN LISTS DXRT_GET_VAR)
                if(_scope STREQUAL "cache")
                    if(DEFINED CACHE{${_var}} AND NOT "$CACHE{${_var}}" STREQUAL "")
                        list(APPEND ${variable} $CACHE{${_var}})
                    endif()
                elseif(_scope STREQUAL "env")
                    if(DEFINED ENV{${_var}})
                        set(_env_val "$ENV{${_var}}")
                        # Convert colon-separated Unix env var to a CMake list.
                        if(DXRT_GET_PATH_LIST)
                            cmake_path(CONVERT "${_env_val}" TO_CMAKE_PATH_LIST _env_val)
                        endif()
                        # NB: unlike the single-value path, MERGE does not write
                        # the resolved env value back to the cache. Under REVERSE
                        # the cache scope is read after env, so caching here would
                        # let the env value reappear as a phantom cache hit.
                        if(NOT "${_env_val}" STREQUAL "")
                            list(APPEND ${variable} ${_env_val})
                        endif()
                    endif()
                elseif(_scope STREQUAL "local")
                    if(DEFINED _local_${_var})
                        list(APPEND ${variable} ${_local_${_var}})
                    endif()
                endif()
            endforeach()
        endforeach()

        # Deduplicate while keeping the highest-precedence occurrence. When the
        # list was built in reverse scope order, reverse around the dedup so the
        # survivor is still the highest-precedence one.
        if(DXRT_GET_REVERSE)
            list(REVERSE ${variable})
            list(REMOVE_DUPLICATES ${variable})
            list(REVERSE ${variable})
        else()
            list(REMOVE_DUPLICATES ${variable})
        endif()
        set(${variable} "${${variable}}" PARENT_SCOPE)
        return()
    endif()

    # Single-value resolution. Sources are the OUTER loop so the highest-precedence source wins
    # across every name: a cache entry for any VAR outranks an environment value for any VAR.
    # A normal variable that equals the cache entry of the same name is the cache's own value
    # (CMake shows a cache entry as a normal variable when none shadows it), not a set().
    if(DXRT_GET_NO_ENV)
        set(_env_names)
    elseif(DEFINED DXRT_GET_ENV)
        set(_env_names ${DXRT_GET_ENV})
    else()
        set(_env_names ${DXRT_GET_VAR})
    endif()

    set(_source "unspecified")
    set(_value "")
    foreach(_scope IN ITEMS normal cache environment)
        if(_scope STREQUAL "normal")
            foreach(_var IN LISTS DXRT_GET_VAR)
                if(DEFINED _local_${_var} AND NOT "${_local_${_var}}" STREQUAL "" AND
                   NOT (DEFINED CACHE{${_var}} AND
                        "${_local_${_var}}" STREQUAL "$CACHE{${_var}}"))
                    set(_value "${_local_${_var}}")
                    set(_source "normal")
                    break()
                endif()
            endforeach()
        elseif(_scope STREQUAL "cache")
            foreach(_var IN LISTS DXRT_GET_VAR)
                if(DEFINED CACHE{${_var}} AND NOT "$CACHE{${_var}}" STREQUAL "")
                    set(_value "$CACHE{${_var}}")
                    set(_source "cache")
                    break()
                endif()
            endforeach()
        else()
            foreach(_env IN LISTS _env_names)
                if(DEFINED ENV{${_env}} AND NOT "$ENV{${_env}}" STREQUAL "")
                    set(_value "$ENV{${_env}}")
                    set(_source "environment")
                    break()
                endif()
            endforeach()
        endif()
        if(NOT _source STREQUAL "unspecified")
            break()
        endif()
    endforeach()
    if(_source STREQUAL "unspecified")
        if(NOT "${DXRT_GET_DEFAULT}" STREQUAL "")
            set(_value "${DXRT_GET_DEFAULT}")
            set(_source "default")
        endif()
    endif()

    if(DXRT_GET_REQUIRED AND _source STREQUAL "unspecified")
        list(GET DXRT_GET_VAR 0 _name)
        set(_accepted "a normal variable or a cache entry (-D${_name}=<value> or a preset)")
        if(_env_names)
            list(JOIN _env_names ", " _env_text)
            string(APPEND _accepted ", or the environment variable ${_env_text}")
        endif()
        message(FATAL_ERROR "[DXRT] ${_name} is not set.\n  Accepted: ${_accepted}.")
    endif()

    set(${DXRT_GET_SOURCE_VAR} "${_source}" PARENT_SCOPE)
    if(NOT _source STREQUAL "unspecified")
        set(${variable} "${_value}" PARENT_SCOPE)
    endif()
endfunction()


function(dxrt_add_example dir_name)
    if(_DXRT_EXTERNAL_USAGE)
        message(STATUS "[DXRT] External usage — in-source examples disabled")
        return()
    endif()
    get_filename_component(_example_dir "${dir_name}" ABSOLUTE
        BASE_DIR "${DataxRtFramework_SOURCE_DIR}/examples")
    if(IS_READABLE "${_example_dir}/CMakeLists.txt")
        message(STATUS "[DXRT] Building example: ${dir_name}")
        get_filename_component(_example_name "${_example_dir}" NAME)
        add_subdirectory("${_example_dir}" "${CMAKE_BINARY_DIR}/examples/${_example_name}")
        dxrt_copy_compile_commands()
    else()
        message(FATAL_ERROR
            "[DXRT] Example not found: ${dir_name}\n"
            "     Expected directory: ${_example_dir}"
        )
    endif()
endfunction()

# Symlinks compile_commands.json to the project root for clangd. This is a developer
# convenience only; when the source tree is read-only or immutable (e.g. the CI image
# build binds it in), a failed link must not abort configuration.
function(dxrt_copy_compile_commands)
    if(CMAKE_EXPORT_COMPILE_COMMANDS)
        set(_src "${CMAKE_BINARY_DIR}/compile_commands.json")
        set(_dst "${CMAKE_SOURCE_DIR}/compile_commands.json")
        file(CREATE_LINK "${_src}" "${_dst}" SYMBOLIC RESULT _link_result)
        if(_link_result STREQUAL "0")
            message(STATUS "[DXRT] compile_commands.json symlinked to project root")
        else()
            message(STATUS "[DXRT] compile_commands.json symlink skipped: ${_link_result}")
        endif()
    endif()
endfunction()

# Creates a <namespace>::<name> INTERFACE library (namespace defaults to dxrt), enforcing
# compat and platform constraints. Registered/skipped ids are bare for dxrt, qualified otherwise.
function(register_module)
    set(options "")
    set(single_value_keywords NAME NAMESPACE)
    set(multi_value_keywords SOURCES HEADERS DEPENDENCIES MODULE_DEPENDENCIES REQUIRES_PLATFORM
        INCLUDE_DIRS
        ZEPHYR_SOURCES ZEPHYR_HEADERS ZEPHYR_DEPENDENCIES ZEPHYR_INCLUDE_DIRS
        BM_SOURCES BM_HEADERS BM_DEPENDENCIES BM_INCLUDE_DIRS
        NOOS_SOURCES NOOS_HEADERS NOOS_DEPENDENCIES NOOS_INCLUDE_DIRS
        POSIX_SOURCES POSIX_HEADERS POSIX_DEPENDENCIES POSIX_INCLUDE_DIRS
        COMPATIBILITY_ARCH
    )
    cmake_parse_arguments(PARSE_ARGV 0 arg
        "${options}"
        "${single_value_keywords}"
        "${multi_value_keywords}"
    )
    block(SCOPE_FOR VARIABLES)

    if(NOT arg_NAME)
        message(FATAL_ERROR "register_module: NAME is required")
    endif()
    if("NAMESPACE" IN_LIST arg_KEYWORDS_MISSING_VALUES)
        message(FATAL_ERROR "register_module: NAMESPACE requires a value")
    endif()
    if(NOT DEFINED arg_NAMESPACE)
        set(arg_NAMESPACE dxrt)
    endif()
    if(NOT arg_NAMESPACE MATCHES "^[a-z][a-z0-9_]*$")
        message(FATAL_ERROR
            "register_module: invalid NAMESPACE '${arg_NAMESPACE}' for module '${arg_NAME}'; "
            "use lowercase letters, digits and underscores, starting with a letter")
    endif()
    if(arg_NAME MATCHES "::")
        message(FATAL_ERROR
            "register_module: NAME '${arg_NAME}' must not contain '::'; use NAMESPACE")
    endif()
    set(module_target "${arg_NAMESPACE}_${arg_NAME}_module")
    set(module_alias "${arg_NAMESPACE}::${arg_NAME}")
    set(module_id "${arg_NAME}")
    if(NOT arg_NAMESPACE STREQUAL "dxrt")
        set(module_id "${module_alias}")
    endif()

    # Two compatibility layers:
    #   1. Module-declared arch constraint (build.compat.arch in YAML) — skip if
    #      DXRT_ARCH is known and not in the module's allowed list.
    #   2. Board-declared exclusion list (excluded: in board YAML) — skip if the
    #      module name appears in DXRT_COMPAT_EXCLUDED.
    # Skipped names are tracked in DXRT_COMPAT_SKIPPED for dxrt_list_modules().
    if(arg_COMPATIBILITY_ARCH AND DEFINED DXRT_ARCH AND NOT DXRT_ARCH STREQUAL "")
        if(NOT DXRT_ARCH IN_LIST arg_COMPATIBILITY_ARCH)
            message(STATUS
                "[${module_id}] skipped: requires arch ${arg_COMPATIBILITY_ARCH}, "
                "target is ${DXRT_ARCH}"
            )
            string(REPLACE ";" ", " _arch_display "${arg_COMPATIBILITY_ARCH}")
            set_property(GLOBAL APPEND PROPERTY DXRT_COMPAT_SKIPPED
                "${module_id}:requires arch [${_arch_display}] (target is ${DXRT_ARCH})"
            )
            return()
        endif()
    endif()

    if(DEFINED DXRT_COMPAT_FAMILY AND DXRT_COMPAT_HAS_RULES)
        if(module_id IN_LIST DXRT_COMPAT_EXCLUDED)
            message(STATUS
                "[${module_id}] skipped: excluded for target ${DXRT_TARGET} "
                "(family ${DXRT_COMPAT_FAMILY})"
            )
            set_property(GLOBAL APPEND PROPERTY DXRT_COMPAT_SKIPPED
                "${module_id}:excluded for ${DXRT_TARGET} (family ${DXRT_COMPAT_FAMILY})"
            )
            return()
        endif()
    endif()

    if(DXRT_COMPAT_RESTRICTED AND module_id IN_LIST DXRT_COMPAT_RESTRICTED)
        set(_allowed "${DXRT_COMPAT_RESTRICTED_${module_id}}")
        set(_allowed_here FALSE)
        foreach(_subsys IN LISTS _allowed)
            if(DXRT_TARGET MATCHES "(^|/)${_subsys}$")
                set(_allowed_here TRUE)
                break()
            endif()
        endforeach()
        if(NOT _allowed_here)
            message(STATUS
                "[${module_id}] skipped: restricted to [${_allowed}], "
                "current target is ${DXRT_TARGET}"
            )
            string(REPLACE ";" ", " _allowed_display "${_allowed}")
            set_property(GLOBAL APPEND PROPERTY DXRT_COMPAT_SKIPPED
                "${module_id}:restricted to [${_allowed_display}] (target is ${DXRT_TARGET})"
            )
            return()
        endif()
    endif()

    if(DXRT_PLATFORM IN_LIST arg_REQUIRES_PLATFORM OR NOT arg_REQUIRES_PLATFORM)

        set(final_sources)
        set(final_headers)
        set(final_deps)
        set(final_include_dirs)

        string(TOUPPER "${DXRT_PLATFORM}" platform_upper)
        if(arg_${platform_upper}_SOURCES OR arg_${platform_upper}_HEADERS)
            set(final_sources ${arg_${platform_upper}_SOURCES})
            set(final_headers ${arg_${platform_upper}_HEADERS})
            set(final_deps ${arg_${platform_upper}_DEPENDENCIES})
            if(NOT final_deps AND arg_DEPENDENCIES)
                set(final_deps ${arg_DEPENDENCIES})
            endif()
            set(final_include_dirs ${arg_${platform_upper}_INCLUDE_DIRS})
            if(NOT final_include_dirs AND arg_INCLUDE_DIRS)
                set(final_include_dirs ${arg_INCLUDE_DIRS})
            endif()
        elseif(arg_SOURCES OR arg_HEADERS OR arg_MODULE_DEPENDENCIES)
            set(final_sources ${arg_SOURCES})
            set(final_headers ${arg_HEADERS})
            set(final_deps ${arg_DEPENDENCIES})
            set(final_include_dirs ${arg_INCLUDE_DIRS})
        else()
            message(STATUS "[${module_id}] Skipped - no implementation for platform ${DXRT_PLATFORM}")
            set_property(GLOBAL APPEND PROPERTY DXRT_COMPAT_SKIPPED
                "${module_id}:no implementation for platform ${DXRT_PLATFORM}"
            )
            return()
        endif()

        message(STATUS "[${module_id}] Using ${DXRT_PLATFORM} implementation")

        set(final_module_deps_linked)
        get_property(_registered GLOBAL PROPERTY DXRT_REGISTERED_COMPONENTS)
        get_property(_skipped GLOBAL PROPERTY DXRT_COMPAT_SKIPPED)
        list(JOIN _skipped ";" _skipped_text)
        foreach(module_dependency IN LISTS arg_MODULE_DEPENDENCIES)
            set(dependency_alias "${module_dependency}")
            if(NOT dependency_alias MATCHES "::")
                set(dependency_alias "dxrt::${dependency_alias}")
            endif()
            string(REGEX REPLACE "^dxrt::" "" dependency_id "${dependency_alias}")
            if(dependency_id IN_LIST _registered)
                list(APPEND final_module_deps_linked "${dependency_alias}")
                continue()
            endif()

            if(_skipped_text MATCHES "(^|;)${dependency_id}:")
                message(STATUS
                    "[${module_id}] skipped: module dependency ${module_dependency} unavailable")
                set_property(GLOBAL APPEND PROPERTY DXRT_COMPAT_SKIPPED
                    "${module_id}:module dependency ${module_dependency} unavailable"
                )
                return()
            endif()

            message(FATAL_ERROR
                "[${module_id}] module dependency '${module_dependency}' is not registered. "
                "Declare it before '${module_id}'."
            )
        endforeach()

        message(STATUS "[${module_id}] component registered")

        # Create component target
        add_library("${module_target}" INTERFACE)
        set_property(TARGET "${module_target}" PROPERTY DXRT_MODULE_ID "${module_id}")
        target_sources("${module_target}"
                INTERFACE ${final_sources}
                PUBLIC FILE_SET public_headers
                       TYPE HEADERS
                       FILES ${final_headers})

        # Base include dirs (lib/) propagate transitively from dxrt_core; any
        # extra dirs from *_INCLUDE_DIRS were collected in the platform block above.
        target_include_directories("${module_target}" INTERFACE ${final_include_dirs})
        target_link_libraries(
            "${module_target}"
            INTERFACE dxrt_core ${final_module_deps_linked}
        )

        # Package dependencies are only looked up for modules something links, at the
        # end of configure (see _dxrt_resolve_module_packages).
        if(final_deps)
            set_property(TARGET "${module_target}"
                PROPERTY DXRT_PACKAGE_DEPENDENCIES ${final_deps})
            get_property(_scheduled GLOBAL PROPERTY _DXRT_PACKAGE_RESOLVER_SCHEDULED)
            if(NOT _scheduled)
                set_property(GLOBAL PROPERTY _DXRT_PACKAGE_RESOLVER_SCHEDULED TRUE)
                cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}"
                    CALL _dxrt_resolve_module_packages)
            endif()
        endif()

        if(NOT TARGET "${module_alias}")
            add_library("${module_alias}" ALIAS "${module_target}")
        endif()

        # Track registered component for dxrt_list_modules()
        set_property(GLOBAL APPEND PROPERTY DXRT_REGISTERED_COMPONENTS "${module_id}")

        if(arg_REQUIRES_PLATFORM)
            foreach(platform IN LISTS arg_REQUIRES_PLATFORM)
                if(IS_READABLE "${CMAKE_SOURCE_DIR}/lib/platforms/${platform}/${platform}_platform.cmake")
                    include(${CMAKE_SOURCE_DIR}/lib/platforms/${platform}/${platform}_platform.cmake)
                endif()
            endforeach()
        endif()
    else()
        message(STATUS
            "[${module_id}] skipped: requires platform ${arg_REQUIRES_PLATFORM}, "
            "current target is ${DXRT_PLATFORM}"
        )
        string(REPLACE ";" ", " _platform_display "${arg_REQUIRES_PLATFORM}")
        set_property(GLOBAL APPEND PROPERTY DXRT_COMPAT_SKIPPED
            "${module_id}:requires platform [${_platform_display}] (current is ${DXRT_PLATFORM})"
        )
    endif()
    endblock()
endfunction()

# Appends every target <dir> and its subdirectories define to <out_var>.
function(_dxrt_collect_targets dir out_var)
    get_property(_targets DIRECTORY "${dir}" PROPERTY BUILDSYSTEM_TARGETS)
    get_property(_subdirs DIRECTORY "${dir}" PROPERTY SUBDIRECTORIES)
    foreach(_subdir IN LISTS _subdirs)
        _dxrt_collect_targets("${_subdir}" _sub_targets)
        list(APPEND _targets ${_sub_targets})
    endforeach()
    set(${out_var} ${_targets} PARENT_SCOPE)
endfunction()

# Deferred to the end of configure by register_module(): finds the packages of the
# modules that some non-INTERFACE target links, directly or transitively, and links
# them in. Modules nothing links never look up their packages.
function(_dxrt_resolve_module_packages)
    _dxrt_collect_targets("${CMAKE_SOURCE_DIR}" _all_targets)

    set(_pending)
    foreach(_target IN LISTS _all_targets)
        get_target_property(_type ${_target} TYPE)
        if(NOT _type STREQUAL "INTERFACE_LIBRARY")
            list(APPEND _pending ${_target})
        endif()
    endforeach()

    set(_visited)
    set(_linked_modules)
    while(_pending)
        list(POP_FRONT _pending _target)
        get_target_property(_aliased ${_target} ALIASED_TARGET)
        if(_aliased)
            set(_target ${_aliased})
        endif()
        if(_target IN_LIST _visited)
            continue()
        endif()
        list(APPEND _visited ${_target})

        get_target_property(_package_deps ${_target} DXRT_PACKAGE_DEPENDENCIES)
        if(_package_deps)
            list(APPEND _linked_modules ${_target})
        endif()

        get_target_property(_links ${_target} LINK_LIBRARIES)
        get_target_property(_interface_links ${_target} INTERFACE_LINK_LIBRARIES)
        foreach(_item IN LISTS _links _interface_links)
            # Links made from another directory carry a ::@(<dir-id>) suffix, and a
            # generator expression may name targets anywhere inside it.
            string(REGEX REPLACE "::@.*$" "" _item "${_item}")
            string(REGEX MATCHALL "[A-Za-z0-9_.+-]+(::[A-Za-z0-9_.+-]+)*" _names "${_item}")
            foreach(_name IN LISTS _names)
                if(TARGET ${_name})
                    list(APPEND _pending ${_name})
                endif()
            endforeach()
        endforeach()
    endwhile()

    foreach(_module IN LISTS _linked_modules)
        get_target_property(_name "${_module}" DXRT_MODULE_ID)
        get_target_property(_package_deps ${_module} DXRT_PACKAGE_DEPENDENCIES)
        foreach(_dependency IN LISTS _package_deps)
            if(NOT ${_dependency}_FOUND)
                find_package(${_dependency})
            endif()
            if(NOT ${_dependency}_FOUND)
                message(FATAL_ERROR "[${_name}] dependency not found: ${_dependency}")
            endif()
            message(STATUS "[${_dependency}] found for component [${_name}]")
            target_link_libraries(${_module} INTERFACE ${_dependency})
        endforeach()
    endforeach()
endfunction()
