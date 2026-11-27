#!/usr/bin/env bash
# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

set -euo pipefail

if ! command -v git &> /dev/null; then
    echo "Error: git command not found" >&2
    exit 1
fi

if ! command -v uv &> /dev/null; then
    echo "Error: uv command not found" >&2
    exit 1
fi

ROOT_DIR="$(git rev-parse --show-toplevel)"
cd "$ROOT_DIR/cli" || exit 1
uv run datax-rt schema export --output "$ROOT_DIR/schemas"
cd - > /dev/null || exit 1
