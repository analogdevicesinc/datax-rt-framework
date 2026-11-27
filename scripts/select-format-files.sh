#!/bin/bash
# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

set -euo pipefail

if [[ $# -ne 3 ]]; then
    echo "Usage: $0 <push|pull_request|workflow_dispatch> <before-or-base-sha> <output-file>" >&2
    exit 1
fi

event="$1" before="$2" selected="$3"
raw=$(mktemp)
trap 'rm -f "$raw"' EXIT

merge_base() {
    git merge-base HEAD origin/main
}

case "$event" in
    pull_request)
        if [[ ! "$before" =~ ^[0-9a-f]{40}$ ]]; then
            echo "Error: Invalid pull request base SHA" >&2
            exit 1
        fi
        if ! base=$(git merge-base HEAD "$before"); then
            echo "Error: Cannot find merge-base of HEAD and pull request base $before" >&2
            exit 1
        fi
        git diff --name-only -z --diff-filter=ACMR "$base" HEAD > "$raw"
        ;;
    push)
        if [[ ! "$before" =~ ^[0-9a-f]{40}$ ]]; then
            echo "Error: Invalid pre-push commit SHA" >&2
            exit 1
        fi
        if [[ "$before" =~ ^0+$ ]] || ! git cat-file -e "$before^{commit}" 2>/dev/null; then
            if ! base=$(merge_base); then
                echo "Error: Cannot find merge-base of HEAD and origin/main" >&2
                exit 1
            fi
            if [[ "$before" =~ ^0+$ ]]; then
                echo "First push; checking C++ files changed since origin/main." >&2
            else
                echo "Pre-push commit $before is unavailable; checking changes since origin/main." >&2
            fi
            git diff --name-only -z --diff-filter=ACMR "$base" HEAD > "$raw"
        else
            git diff --name-only -z --diff-filter=ACMR "$before" HEAD > "$raw"
        fi
        ;;
    workflow_dispatch)
        git ls-files -z -- '*.cpp' '*.hpp' > "$raw"
        ;;
    *)
        echo "Error: Unsupported event type: $event" >&2
        exit 1
        ;;
esac

: > "$selected"
count=0
while IFS= read -r -d '' file; do
    case "$file" in
        *.cpp|*.hpp)
            printf '%s\0' "$file" >> "$selected"
            count=$((count + 1))
            ;;
    esac
done < "$raw"
printf 'count=%s\n' "$count"
