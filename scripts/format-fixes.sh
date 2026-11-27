#!/bin/bash
# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Auto-fix clang-format issues based on CI feedback
# Usage:
#   ./format-fixes.sh PR <branch-name>
#   ./format-fixes.sh PUSH <sha>

set -euo pipefail

if [ $# -ne 2 ]; then
    echo "Usage: $0 <PR|PUSH> <branch-name|sha>"
    echo "Examples:"
    echo "  $0 PR main"
    echo "  $0 PUSH abc1234"
    exit 1
fi

if ! command -v clang-format >& /dev/null ; then
    echo "ERROR: clang-format is required; install the internal CIM minimal,dev profiles." >&2
    exit 1
fi

EVENT_TYPE=$1
COMPARE_TO=$2

echo "Event type: $EVENT_TYPE"
echo "Comparing to: $COMPARE_TO"
echo ""

raw_files=$(mktemp)
trap 'rm -f "$raw_files"' EXIT
FILES=()

# Get the files to format based on event type
if [ "$EVENT_TYPE" == "PR" ]; then
    echo "Fetching branch: $COMPARE_TO..."
    git fetch origin "$COMPARE_TO"
    git diff --name-only -z "origin/$COMPARE_TO...HEAD" --diff-filter=ACMR > "$raw_files"
elif [ "$EVENT_TYPE" == "PUSH" ]; then
    echo "Comparing against SHA: $COMPARE_TO..."
    git diff --name-only -z "$COMPARE_TO" HEAD --diff-filter=ACMR > "$raw_files"
else
    echo "Error: Event type must be 'PR' or 'PUSH'"
    exit 1
fi

while IFS= read -r -d '' file; do
    case "$file" in
        *.cpp|*.hpp) FILES+=("$file") ;;
    esac
done < "$raw_files"

if [ ${#FILES[@]} -eq 0 ]; then
    echo "No C++ files to format"
    exit 0
fi

echo "Found ${#FILES[@]} file(s) to format:"
printf '  - %q\n' "${FILES[@]}"
echo ""

echo "Proceed with clang-format fixes? (y/n):"
read -r confirm
if [ "$confirm" != "y" ]; then
    echo "Aborted."
    exit 0
fi

echo "Running clang-format..."
clang-format -i -- "${FILES[@]}"

echo ""
echo "Files have been formatted."
echo ""
echo "Next steps:"
echo "  1. Review changes: git diff"
echo "  2. Stage changes: git add <files>"
echo "  3. Commit fixes: git commit -m 'Fix clang-format issues'"
