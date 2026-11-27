# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Source to activate; use --cleanup to leave the workspace.
# Bash and zsh locate this file. Other shells need WORKSPACE=<dir> . <dir>/dxrt-setup.sh.
# shellcheck shell=bash
# shellcheck disable=SC1090,SC1091 # generated layers and user configuration

if [ -n "${BASH_VERSION:-}" ] && [ "${BASH_SOURCE[0]}" = "$0" ]; then
    echo "Usage: source dxrt-setup.sh [--cleanup [workspace]]" >&2
    exit 1
fi

dxrt_envcleanup() {
    local dxrt_old="${1:-${DATAX_RT_FRAMEWORK_WORKSPACE:-${WORKSPACE:-}}}"
    local dxrt_var dxrt_added dxrt_entry dxrt_remaining dxrt_result dxrt_separator
    # Exported path records survive child shells; only entries activation added are removed.
    for dxrt_var in PATH LD_LIBRARY_PATH CMAKE_PREFIX_PATH; do
        dxrt_added=$(printenv "DXRT_SETUP_${dxrt_var}" || :)
        while [ -n "${dxrt_added}" ]; do
            dxrt_entry="${dxrt_added%%:*}"
            case "${dxrt_added}" in
                *:*) dxrt_added="${dxrt_added#*:}" ;;
                *) dxrt_added="" ;;
            esac
            dxrt_remaining=$(printenv "${dxrt_var}" || :)
            dxrt_result="" dxrt_separator=""
            while :; do
                if [ "${dxrt_remaining%%:*}" != "${dxrt_entry}" ]; then
                    dxrt_result="${dxrt_result}${dxrt_separator}${dxrt_remaining%%:*}"
                    dxrt_separator=:
                fi
                case "${dxrt_remaining}" in
                    *:*) dxrt_remaining="${dxrt_remaining#*:}" ;;
                    *) break ;;
                esac
            done
            export "${dxrt_var}=${dxrt_result}"
        done
        unset "DXRT_SETUP_${dxrt_var}"
    done
    if [ -n "${DXRT_SETUP_CMAKE_BUILD_PARALLEL_LEVEL:-}" ]; then
        unset CMAKE_BUILD_PARALLEL_LEVEL DXRT_SETUP_CMAKE_BUILD_PARALLEL_LEVEL
    fi
    if [ -n "${dxrt_old}" ] && [ -f "${dxrt_old}/dxrt-envcleanup.sh" ]; then
        . "${dxrt_old}/dxrt-envcleanup.sh" || {
            echo "[dxrt-setup] ERROR: failed to clean ${dxrt_old}." >&2
            return 1
        }
    fi
    unset WORKSPACE DATAX_RT_FRAMEWORK_WORKSPACE DATAX_RT_FRAMEWORK_DIR MSDK_DIR
}

if [ "${1:-}" = --cleanup ]; then
    dxrt_envcleanup "${2:-}"
    return
fi

if [ -n "${ZSH_VERSION:-}" ]; then
    # shellcheck disable=SC2296 # zsh's sourced-file path
    dxrt_script_path="${(%):-%N}"
    # shellcheck disable=SC1087,SC2154,SC2193 # zsh associative array
    if [ "$options[posixargzero]" != on ]; then
        setopt posixargzero
        dxrt_invoked_as=$(basename -- "$0")
        unsetopt posixargzero
    else
        dxrt_invoked_as=$(basename -- "$0")
    fi
    if [ "${dxrt_invoked_as}" = dxrt-setup.sh ]; then
        echo "Usage: source dxrt-setup.sh [--cleanup [workspace]]" >&2
        exit 1
    fi
    unset dxrt_invoked_as
elif [ -n "${BASH_VERSION:-}" ]; then
    dxrt_script_path="${BASH_SOURCE[0]}"
elif [ -z "${WORKSPACE:-}" ]; then
    echo "[dxrt-setup] ERROR: set WORKSPACE=<dir> before sourcing under this shell." >&2
    return 1
fi

# Prepend a colon-separated list in its original order, without duplicate entries.
dxrt_setup_prepend_to() {
    local dxrt_var="$1" dxrt_list="$2" dxrt_reverse="" dxrt_entry dxrt_current dxrt_added
    while [ -n "${dxrt_list}" ]; do
        dxrt_entry="${dxrt_list%%:*}"
        case "${dxrt_list}" in
            *:*) dxrt_list="${dxrt_list#*:}" ;;
            *) dxrt_list="" ;;
        esac
        [ -z "${dxrt_entry}" ] || dxrt_reverse="${dxrt_entry}:${dxrt_reverse}"
    done
    while [ -n "${dxrt_reverse}" ]; do
        dxrt_entry="${dxrt_reverse%%:*}"
        dxrt_reverse="${dxrt_reverse#*:}"
        dxrt_current=$(printenv "${dxrt_var}" || :)
        case ":${dxrt_current}:" in
            *":${dxrt_entry}:"*) continue ;;
        esac
        export "${dxrt_var}=${dxrt_entry}${dxrt_current:+:${dxrt_current}}"
        dxrt_added=$(printenv "DXRT_SETUP_${dxrt_var}" || :)
        export "DXRT_SETUP_${dxrt_var}=${dxrt_entry}${dxrt_added:+:${dxrt_added}}"
    done
}

dxrt_setup_activate() {
    local dxrt_workspace="${WORKSPACE:-}" dxrt_file dxrt_required
    if [ -n "${dxrt_script_path:-}" ]; then
        dxrt_workspace=$(cd "$(dirname -- "${dxrt_script_path}")" && pwd) || return
    fi
    if [ ! -f "${dxrt_workspace}/dxrt-env.sh" ]; then
        echo "[dxrt-setup] ERROR: dxrt-env.sh not found in ${dxrt_workspace}." >&2
        return 1
    fi
    if [ -f "${dxrt_workspace}/dxrt-envcleanup.sh" ]; then
        dxrt_required=$(sed -n 's/^# Required layer: //p' \
            "${dxrt_workspace}/dxrt-envcleanup.sh") || return
        while IFS= read -r dxrt_file; do
            [ -n "${dxrt_file}" ] || continue
            if [ ! -f "${dxrt_workspace}/${dxrt_file}" ]; then
                echo "[dxrt-setup] ERROR: missing environment layer ${dxrt_file};" \
                    "run make install-env-vars." >&2
                return 1
            fi
        done <<EOF
${dxrt_required}
EOF
    fi
    if [ -n "${DATAX_RT_FRAMEWORK_WORKSPACE:-}" ]; then
        dxrt_envcleanup "${DATAX_RT_FRAMEWORK_WORKSPACE}" || return
    fi
    export WORKSPACE="${dxrt_workspace}"
    if [ -n "${ZSH_VERSION:-}" ]; then
        setopt localoptions nullglob
    fi
    for dxrt_file in "${WORKSPACE}/dxrt-env.sh" "${WORKSPACE}/dxrt-env.d/"*.sh; do
        [ -f "${dxrt_file}" ] || continue
        . "${dxrt_file}" || {
            echo "[dxrt-setup] ERROR: failed to source ${dxrt_file}." >&2
            return 1
        }
    done

    dxrt_setup_prepend_to CMAKE_PREFIX_PATH \
        "${DATAX_RT_FRAMEWORK_ROOT}/cmake:${WORKSPACE}/cmake-packages"
    dxrt_setup_prepend_to PATH "${DXRT_VENV}/bin"
    if [ -x "${WORKSPACE}/toolchains/uv/uv" ]; then
        dxrt_setup_prepend_to PATH "${WORKSPACE}/toolchains/uv"
    fi
    if [ -x "${WORKSPACE}/toolchains/ccache/ccache" ]; then
        dxrt_setup_prepend_to PATH "${WORKSPACE}/toolchains/ccache"
    fi
    dxrt_setup_prepend_to PATH "${ARM_NONE_EABI_DIR}/bin"
    if [ -n "${DXRT_LLVM_BIN:-}" ] && [ -d "${DXRT_LLVM_BIN}" ]; then
        dxrt_setup_prepend_to PATH "${DXRT_LLVM_BIN}"
    fi
    dxrt_setup_prepend_to PATH "${JLINK_DIR}"
    if [ -n "${CARGO_HOME:-}" ]; then
        dxrt_setup_prepend_to PATH "${CARGO_HOME}/bin"
    fi
    dxrt_setup_prepend_to PATH "${DXRT_EXTRA_PATH:-}"
    dxrt_setup_prepend_to LD_LIBRARY_PATH "${DXRT_EXTRA_LD_LIBRARY_PATH:-}"
    dxrt_setup_prepend_to PATH "${DATAX_RT_FRAMEWORK_ROOT}/scripts"
    # cmake --build runs one job per CPU, as Ninja does; the Makefile generator otherwise runs one
    # job in total, and --parallel without a count starts unlimited ones
    if [ -z "${CMAKE_BUILD_PARALLEL_LEVEL:-}" ]; then
        CMAKE_BUILD_PARALLEL_LEVEL=$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 1)
        export CMAKE_BUILD_PARALLEL_LEVEL
        export DXRT_SETUP_CMAKE_BUILD_PARALLEL_LEVEL=1
    fi

    if [ ! -f "${DATAX_RT_FRAMEWORK_ROOT}/cmake/DataxRtFrameworkConfig.cmake" ]; then
        echo "[dxrt-setup] WARNING: framework not found at" \
            "DATAX_RT_FRAMEWORK_ROOT=${DATAX_RT_FRAMEWORK_ROOT}; run make sdk-envsetup." >&2
    fi
    dxrt_file="${XDG_CONFIG_HOME:-${HOME}/.config}/datax-rt/config"
    if [ -f "${dxrt_file}" ]; then
        . "${dxrt_file}" || {
            echo "[dxrt-setup] ERROR: failed to source ${dxrt_file}." >&2
            return 1
        }
    fi
}

dxrt_setup_activate
dxrt_setup_status=$?
unset dxrt_script_path
unset -f dxrt_setup_prepend_to dxrt_setup_activate
return "${dxrt_setup_status}"
