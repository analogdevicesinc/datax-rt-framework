#!/bin/bash
# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Run clang-tidy over the compilation database of every preset built under build/.
# tests-linux is built first; build other presets (cmake --workflow, cim.mk) to lint them too.
# With no files, or when a header is listed, every TU under lib/, examples/ and tests/ is linted.
#
# Usage:
#   ./scripts/run-clang-tidy.sh --check|--fix [files...]
#   ./scripts/get-pr-files.sh clang-tidy origin/main |
#       ./scripts/run-clang-tidy.sh --check --fromstdin -
set -euo pipefail

case "${1:-}" in
    --check) args=(-warnings-as-errors='*') ;;
    --fix) args=(-fix -format -style=file) ;;
    *) echo "Usage: $0 --check|--fix [--fromstdin - | files...]" >&2; exit 2 ;;
esac
shift

ROOT=$(git rev-parse --show-toplevel)
export DATAX_RT_FRAMEWORK_ROOT=${DATAX_RT_FRAMEWORK_ROOT:-$ROOT}
if [[ "$(realpath "$DATAX_RT_FRAMEWORK_ROOT")" != "$ROOT" ]]; then
    echo "Set DATAX_RT_FRAMEWORK_ROOT to this checkout: $ROOT" >&2
    exit 2
fi

# cim.mk builds record the workspace's symlink to this checkout, not $ROOT: match both.
ROOTS=$ROOT
LINK=${DATAX_RT_FRAMEWORK_WORKSPACE:-}/datax-rt-framework
if [[ -n "${DATAX_RT_FRAMEWORK_WORKSPACE:-}" && "$(realpath "$LINK" 2>/dev/null)" == "$ROOT" ]]; then
    ROOTS="($ROOT|$LINK)"
fi
# tests/cmake holds standalone CMake fixtures, not framework code.
ALL="^$ROOTS/(lib|examples|tests/(?!cmake/))"
files=("$@")
if [[ "${files[*]}" == "--fromstdin -" ]]; then mapfile -t files; fi
filters=()
if [[ $# -eq 0 ]]; then
    filters=("$ALL")
else
    for file in "${files[@]}"; do
        case "$file" in
            *.h|*.hpp) filters=("$ALL"); break ;;
            *.c|*.cpp) filters+=("^$ROOTS/$(realpath --relative-to="$ROOT" "$file")\$") ;;
        esac
    done
    if [[ ${#filters[@]} -eq 0 ]]; then echo "No C/C++ files to lint."; exit 0; fi
fi

# Building also generates the headers the sources include.
for tool in run-clang-tidy.py clang-tidy clang-apply-replacements; do
    if ! command -v "$tool" >/dev/null; then
        echo "ERROR: $tool is required; install the internal CIM minimal,dev profiles." >&2
        exit 1
    fi
done
cd "$ROOT"
cmake --preset tests-linux > /dev/null
cmake --build build/tests-linux
status=0
for db in build/*/compile_commands.json; do
    build=${db%/*}
    # TODO: lint these too. Xtensa: clang-tidy 23 doesn't know xt-clang's flags and headers, and
    # the Xtensa clang-tidy 15 reports false positives. no-OS: clang can't find GCC's C++ headers.
    if grep -q '/xt-clang' "$db" || grep -q '^DXRT_PLATFORM:.*=noos$' "$build/CMakeCache.txt"; then
        echo "Skipping ${build#build/} (unsupported toolchain)"
        continue
    fi
    echo "Linting ${build#build/}"
    # -removed-arg: GCC-only flags (Arm presets) that clang rejects.
    run-clang-tidy.py -quiet -hide-progress -p "$build" "${args[@]}" \
        -clang-tidy-binary clang-tidy \
        -clang-apply-replacements-binary clang-apply-replacements \
        -removed-arg=-mfp16-format=ieee -removed-arg=-fno-reorder-functions \
        -removed-arg=-fno-defer-pop -removed-arg=-fno-printf-return-value \
        -extra-arg=-Wno-unknown-warning-option -extra-arg=-Wno-unused-command-line-argument \
        -extra-arg=-Wno-error=ignored-gch \
        "${filters[@]}" || status=1
done
exit "$status"
