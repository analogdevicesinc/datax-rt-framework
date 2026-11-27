#!/bin/bash
# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Get list of files that would be part of a PR to main
# Outputs one file per line to stdout
#
# Usage: get-pr-files.sh <check-type> [base-branch]
#   check-type: license-check, clang-tidy, clang-format, etc.
#   base-branch: branch to compare against (default: main)

set -e

# Parse arguments
CHECK_TYPE="${1:-}"
MAIN_BRANCH="${2:-main}"

if [ -z "$CHECK_TYPE" ]; then
    echo "Error: check-type argument required" >&2
    echo "Usage: $0 <check-type> [base-branch]" >&2
    echo "  check-type: license-check, clang-tidy, clang-format, etc." >&2
    exit 1
fi

# Check if we're in a git repository
if ! git rev-parse --git-dir > /dev/null 2>&1; then
    echo "Error: Not in a git repository" >&2
    exit 1
fi

# Check if main branch exists
if ! git rev-parse --verify "${MAIN_BRANCH}" > /dev/null 2>&1; then
    echo "Error: Branch '${MAIN_BRANCH}' not found" >&2
    exit 1
fi

# Get all files that differ from main branch
# This includes committed changes on current branch
ALL_FILES=$(git diff --name-only "${MAIN_BRANCH}...HEAD")

# Filter files based on check type
case "$CHECK_TYPE" in
    license-check)
        # For license checking, output all files (filtering happens in Python script)
        echo "$ALL_FILES"
        ;;

    clang-tidy|clang-format)
        # For clang tools, filter to C/C++ files only
        echo "$ALL_FILES" | grep -E '\.(c|cpp|h|hpp)$' || true
        ;;

    docs-md)
        # Markdown docs only
        echo "$ALL_FILES" | grep -E '\.md$' || true
        ;;

    docs-rst)
        # RST docs only
        echo "$ALL_FILES" | grep -E '\.rst$' || true
        ;;

    *)
        # Unknown check type - output all files and let the caller handle it
        echo "$ALL_FILES"
        ;;
esac
