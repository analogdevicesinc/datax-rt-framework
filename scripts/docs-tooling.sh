#!/bin/bash
# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Lint and format Markdown/RST documentation with the repository's standard
# tools. Markdown is linted with pymarkdown and formatted with mdformat;
# reStructuredText is linted with doc8 and rstcheck because no RST formatter is
# configured. Tools run through uvx, so this script does not require a local
# virtual environment. It is the shared entry point for hooks, CI, and manual
# use.
#
# Usage:
#   ./docs-tooling.sh lint [files...]
#   ./docs-tooling.sh format [--check] [files...]
#   ./get-pr-files.sh docs-md origin/main | ./docs-tooling.sh format --check --fromstdin -
#   ./get-pr-files.sh docs-rst origin/main | ./docs-tooling.sh lint --fromstdin -
#
# Subcommands:
#   lint     Run pymarkdown on .md files and doc8 plus rstcheck on .rst files.
#   format   Run mdformat on .md files. .rst files are skipped because no RST
#            auto-formatter is configured; see doc/reference/documentation-tooling.rst.
#
# Options:
#   -h, --help       print this usage information and exit successfully
#   --check          format only: report files that would change without
#                    modifying them (exit 1 if any file is not already
#                    formatted)
#   --fromstdin -    Read the file list from stdin (one path per line)
#
# Files are selected by extension, so a mixed .md/.rst list works directly.
# Missing files and files with other extensions are skipped with a warning.
# The script changes to the repository root before resolving paths, so relative
# paths must be repository-root relative and callers may run it from anywhere.
# Configuration is read from .pymarkdown.json, .doc8.ini, .rstcheck.cfg, and
# .mdformat.toml at the root.
# A tool failure is returned to the caller; an empty or non-matching file list
# exits successfully after printing a message.
set -euo pipefail

readonly PROGRAM_NAME="${0##*/}"

die() {
    echo "Error: $1" >&2
    exit "${2:-1}"
}

usage() {
    echo "Usage: $PROGRAM_NAME lint [--fromstdin -] [files...]"
    echo "       $PROGRAM_NAME format [--check] [--fromstdin -] [files...]"
    echo
    echo "Options:"
    echo "  -h, --help       Print this usage information and exit."
    echo "  --check          Check Markdown formatting without modifying files."
    echo "  --fromstdin -    Read newline-delimited paths from standard input."
    echo
    echo "Paths may be supplied as arguments or as newline-delimited stdin input."
    echo "Only existing .md and .rst files are processed."
}

# Parse arguments after the subcommand into a file-list array and option flags.
# Usage:
#   parse_args <subcommand> <files-array-name> <check-var-name> <read-stdin-var-name> [args...]
parse_args() {
    local subcommand="$1"
    local -n files_ref="$2"
    local -n check_ref="$3"
    local -n read_stdin_ref="$4"
    shift 4

    check_ref=false
    read_stdin_ref=false

    while [[ $# -gt 0 ]]; do
        case "$1" in
            --check)
                [[ "$subcommand" == "format" ]] ||
                    die "--check is only valid with the 'format' subcommand"
                check_ref=true
                shift
                ;;
            --fromstdin)
                shift
                [[ "${1:-}" == "-" ]] ||
                    die "--fromstdin must be followed by - (to read from stdin)"
                read_stdin_ref=true
                shift
                ;;
            *)
                files_ref+=("$1")
                shift
                ;;
        esac
    done
}

# Append newline-delimited paths from stdin to a file-list array. Empty lines
# are ignored; paths containing newlines are not supported by this interface.
# Usage: read_stdin_files <files-array-name>
read_stdin_files() {
    local -n files_ref="$1"
    local file

    while IFS= read -r file || [[ -n "${file:-}" ]]; do
        [[ -n "$file" ]] && files_ref+=("$file")
    done
}

require_uvx() {
    command -v uvx >/dev/null 2>&1 ||
        die "uvx not found; install uv (https://astral.sh/uv) to run doc tooling."
}

# Split a file list into existing Markdown and RST files. Warn about and discard
# missing paths and unsupported extensions. Usage:
#   split_files <files-array-name> <md-out-array-name> <rst-out-array-name>
split_files() {
    local -n files_ref="$1"
    local -n md_ref="$2"
    local -n rst_ref="$3"
    local f

    for f in "${files_ref[@]}"; do
        if [[ ! -f "$f" ]]; then
            echo "Warning: skipping '$f' (not a file)" >&2
            continue
        fi
        case "$f" in
            *.md) md_ref+=("$f") ;;
            *.rst) rst_ref+=("$f") ;;
            *) echo "Warning: skipping '$f' (not .md or .rst)" >&2 ;;
        esac
    done
}

# Run the configured linters for each file type. Continue through all tools so
# one failure does not prevent the remaining checks; return failure afterwards
# if any tool failed. Usage: cmd_lint <md-files-array-name> <rst-files-array-name>
cmd_lint() {
    local -n md_ref="$1"
    local -n rst_ref="$2"
    local failed=0

    if [ ${#md_ref[@]} -gt 0 ]; then
        echo "==> pymarkdown scan (${#md_ref[@]} file(s))"
        uvx --from pymarkdownlnt pymarkdown --config .pymarkdown.json scan "${md_ref[@]}" || failed=1
    fi

    if [ ${#rst_ref[@]} -gt 0 ]; then
        echo "==> doc8 (${#rst_ref[@]} file(s))"
        uvx doc8 --config .doc8.ini "${rst_ref[@]}" || failed=1

        echo "==> rstcheck (${#rst_ref[@]} file(s))"
        uvx --with "rstcheck[sphinx]" rstcheck --config .rstcheck.cfg "${rst_ref[@]}" || failed=1
    fi

    return "$failed"
}

# Format Markdown files, optionally in check-only mode. Usage:
#   cmd_format <md-files-array-name> <check:true|false>
cmd_format() {
    local -n md_ref="$1"
    local check="$2"
    local mdformat_args

    [ ${#md_ref[@]} -eq 0 ] && return 0

    mdformat_args=(--with mdformat-gfm --with mdformat-myst --with mdformat-footnote mdformat)
    [[ "$check" == true ]] && mdformat_args+=(--check)

    uvx "${mdformat_args[@]}" "${md_ref[@]}"
}

main() {
    local repo_root
    repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
    cd "$repo_root"

    local subcommand="${1:-}"
    case "$subcommand" in
        lint|format) shift ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            echo "Error: first argument must be 'lint' or 'format'" >&2
            usage >&2
            exit 1
            ;;
    esac

    local check read_stdin
    local files=()
    parse_args "$subcommand" files check read_stdin "$@"

    [ "$read_stdin" = true ] && read_stdin_files files

    require_uvx

    local md_files=() rst_files=()
    split_files files md_files rst_files

    if [ ${#md_files[@]} -eq 0 ] && [ ${#rst_files[@]} -eq 0 ]; then
        echo "No matching .md/.rst files to $subcommand; nothing to do." >&2
        exit 0
    fi

    case "$subcommand" in
        lint) cmd_lint md_files rst_files ;;
        format) cmd_format md_files "$check" ;;
    esac
}

main "$@"
