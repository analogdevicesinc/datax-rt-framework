#!/usr/bin/env bash

# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

set -euo pipefail

if [[ $# -ne 4 ]]; then
    echo "usage: $0 <test-name> <source-dir> <build-dir> <project-root>" >&2
    exit 2
fi

test_name="$1"
source_dir="$2"
build_dir="$3"
project_root="$4"

rm -rf "$build_dir"

cmake \
    -S "$source_dir" \
    -B "$build_dir" \
    -DPROJECT_ROOT="$project_root"

cmake --build "$build_dir"