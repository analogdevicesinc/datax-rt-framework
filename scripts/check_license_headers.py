#!/usr/bin/env python3
# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""
License header checker and fixer for datax-rt-framework.

This script checks that all source files have the correct license header format
and can automatically fix files with missing or outdated headers.
"""

import argparse
import os
import re
import subprocess
import sys
from datetime import datetime
from pathlib import Path
from typing import List, Tuple, Optional


# License header templates
# Note: {year} will be replaced with actual year/range at runtime
C_HEADER_TEMPLATE = """/*
* Copyright (c) {year} Analog Devices, Inc.
*
* SPDX-License-Identifier: BSD-3-Clause
*/
"""

HASH_HEADER_TEMPLATE = """# Copyright (c) {year} Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause
"""

# File extensions and their corresponding header types
C_EXTENSIONS = {'.c', '.cpp', '.h', '.hpp','.overlay'}
HASH_EXTENSIONS = {'.py', '.sh', '.cmake','.yaml','.yml','.conf'}
SPECIAL_FILES = {'CMakeLists.txt'}

# Directories to exclude (paths containing these patterns will be skipped)
EXCLUDE_PATTERNS = [
    '.devcontainer/',
    '.git',
    '.vscode',
    'build/',
    'build-',
    '_deps/',
    'deps/',
    '.venv/',
    'venv/',
    'doc/.venv/',
    '.cache/',
    'CMakeFiles/',
    '.devcontainer/patches/',
    'tmp/',
    'conf.py',
]

# File patterns to exclude (non-source files)
EXCLUDE_FILE_PATTERNS = [
    '.md',
    '.txt',
    '.png',
    '.jpg',
    '.jpeg',
    '.svg',
    '.gif',
    '.ico',
    '.json',
    '.xml',
    '.html',
    '.css',
    '.rst',
    '.bin',
    '.zip',
    '.csv',
    'LICENSE',
    '.gitignore',
    '.gitmodules',
    '.clang-format',
    '.cmake-format',
]


def get_tracked_files() -> List[str]:
    """Get list of all git-tracked files."""
    try:
        result = subprocess.run(
            ['git', 'ls-files'],
            capture_output=True,
            text=True,
            check=True
        )
        return result.stdout.strip().split('\n')
    except subprocess.CalledProcessError as e:
        print(f"Error running git ls-files: {e}", file=sys.stderr)
        sys.exit(1)


def read_files_from_stdin() -> List[str]:
    """Read list of files from stdin, one per line."""
    files = []
    for line in sys.stdin:
        line = line.strip()
        if line:
            files.append(line)
    return files


def get_current_year() -> int:
    """Get the current year."""
    return datetime.now().year


def extract_copyright_year(content: str) -> Optional[str]:
    """Extract the copyright year/range from existing header.

    Returns:
        Year string (e.g., '2026' or '2026-2027') or None if not found
    """
    # Look for copyright pattern in first 20 lines
    lines = content.split('\n')[:20]
    for line in lines:
        # Match patterns like "Copyright (c) 2026" or "Copyright (c) 2024-2026"
        match = re.search(r'Copyright\s*\(c\)\s*(\d{4}(?:-\d{4})?)\s+Analog Devices', line)
        if match:
            return match.group(1)
    return None


def compute_year_range(existing_year: Optional[str], current_year: int) -> str:
    """Compute the appropriate year range for a license header.

    Args:
        existing_year: Existing year string from header (e.g., '2026' or '2024-2026')
        current_year: Current year (e.g., 2028)

    Returns:
        Year string to use in header (e.g., '2026-2028' or '2028')
    """
    if not existing_year:
        # No existing header - use current year
        return str(current_year)

    # Check if it's already a range
    if '-' in existing_year:
        start_year = existing_year.split('-')[0]
        # Update end year to current year
        if int(start_year) == current_year:
            return str(current_year)
        return f"{start_year}-{current_year}"
    else:
        # Single year
        year = int(existing_year)
        if year == current_year:
            return str(current_year)
        return f"{existing_year}-{current_year}"


def should_check_file(filepath: str) -> bool:
    """Determine if a file should be checked for license headers."""
    # Check if file is in excluded directory
    for pattern in EXCLUDE_PATTERNS:
        if pattern in filepath:
            return False

    path = Path(filepath)
    
    # Check if it's a special file
    if path.name in SPECIAL_FILES:
        return True

    # Check if filename matches excluded patterns
    for pattern in EXCLUDE_FILE_PATTERNS:
        if path.name == pattern or path.name.endswith(pattern):
            return False


    # Check if extension matches
    return path.suffix in C_EXTENSIONS or path.suffix in HASH_EXTENSIONS


def get_expected_header(filepath: str, content: str = None) -> Optional[str]:
    """Get the expected license header for a file based on its type.

    Args:
        filepath: Path to the file
        content: File content (optional, used to extract existing year)

    Returns:
        Expected header string with appropriate year
    """
    path = Path(filepath)
    current_year = get_current_year()

    # Extract existing year if content provided
    existing_year = extract_copyright_year(content) if content else None
    year_string = compute_year_range(existing_year, current_year)

    if path.suffix in C_EXTENSIONS:
        return C_HEADER_TEMPLATE.replace('{year}', year_string)
    elif path.suffix in HASH_EXTENSIONS or path.name in SPECIAL_FILES:
        return HASH_HEADER_TEMPLATE.replace('{year}', year_string)

    return None


def has_shebang(content: str) -> bool:
    """Check if file content starts with a shebang."""
    return content.startswith('#!')


def extract_shebang(content: str) -> Tuple[str, str]:
    """Extract shebang line from content if present.

    Returns:
        Tuple of (shebang_line, remaining_content)
    """
    if has_shebang(content):
        lines = content.split('\n', 1)
        if len(lines) == 2:
            return lines[0] + '\n', lines[1]
        else:
            return lines[0] + '\n', ''
    return '', content


def normalize_header(header: str) -> str:
    """Normalize a header for comparison by removing whitespace variations."""
    # Remove all whitespace and comment markers for comparison
    normalized = re.sub(r'\s+', ' ', header)
    normalized = normalized.replace('/*', '').replace('*/', '').replace('*', '').replace('#', '')
    return normalized.strip().lower()


def check_header(content: str, expected_header: str) -> bool:
    """Check if content has the correct license header.

    For year checking, we verify:
    - Copyright line exists with Analog Devices
    - SPDX identifier is correct
    - Year is appropriate (current year or range ending in current year)
    """
    # Get the first few lines of content (enough to contain the header)
    lines = content.split('\n')
    header_line_count = expected_header.count('\n') + 25  # Add buffer
    first_lines = '\n'.join(lines[:header_line_count])

    # Check for SPDX identifier
    has_spdx = 'SPDX-License-Identifier: BSD-3-Clause' in first_lines

    # Extract copyright year from content
    existing_year = extract_copyright_year(content)
    current_year = get_current_year()

    if not existing_year:
        # No copyright found
        return False

    # Verify year is current or ends with current year
    year_valid = False
    if '-' in existing_year:
        # Range format: should end with current year
        end_year = int(existing_year.split('-')[1])
        year_valid = (end_year == current_year)
    else:
        # Single year: should be current year
        year_valid = (int(existing_year) == current_year)

    return has_spdx and year_valid


def fix_header(filepath: str, expected_header: str) -> bool:
    """Fix the license header in a file.

    Returns:
        True if file was modified, False otherwise
    """
    try:
        with open(filepath, 'r', encoding='utf-8') as f:
            content = f.read()
    except Exception as e:
        print(f"Error reading {filepath}: {e}", file=sys.stderr)
        return False

    # Extract shebang if present
    shebang, content_without_shebang = extract_shebang(content)

    # Check if we need to remove old header
    lines = content_without_shebang.split('\n')
    start_idx = 0

    # Skip empty lines at the beginning
    while start_idx < len(lines) and not lines[start_idx].strip():
        start_idx += 1

    # Check if there's an old header to remove
    if start_idx < len(lines):
        first_line = lines[start_idx].strip()

        # Detect C-style comment header
        if first_line.startswith('/*'):
            # Find the end of the comment block
            end_idx = start_idx
            while end_idx < len(lines):
                if '*/' in lines[end_idx]:
                    end_idx += 1
                    break
                end_idx += 1
            # Skip the old header and any trailing empty lines
            while end_idx < len(lines) and not lines[end_idx].strip():
                end_idx += 1
            content_without_header = '\n'.join(lines[end_idx:])

        # Detect hash-style comment header
        elif first_line.startswith('#'):
            # Look ahead to see if this is a license header
            # (check first 10 lines for Copyright or SPDX)
            is_header = False
            check_end = min(start_idx + 10, len(lines))
            for i in range(start_idx, check_end):
                if 'Copyright' in lines[i] or 'SPDX-License-Identifier' in lines[i]:
                    is_header = True
                    break

            if is_header:
                # Find the end of the header (consecutive # comment lines)
                end_idx = start_idx
                while end_idx < len(lines):
                    stripped = lines[end_idx].strip()
                    # Stop at first line that's not a # comment or is just a blank #
                    if not stripped.startswith('#'):
                        break
                    end_idx += 1
                # Skip any trailing empty lines
                while end_idx < len(lines) and not lines[end_idx].strip():
                    end_idx += 1
                content_without_header = '\n'.join(lines[end_idx:])
            else:
                # Not a header, just a regular comment
                content_without_header = content_without_shebang
        else:
            # No existing header found
            content_without_header = content_without_shebang
    else:
        content_without_header = content_without_shebang

    # Construct new content
    new_content = shebang
    if shebang:
        new_content += '\n'
    new_content += expected_header.lstrip('\n')

    # Add a blank line after header if content doesn't start with one
    if content_without_header and not content_without_header.startswith('\n'):
        new_content += '\n'

    new_content += content_without_header

    # Write the fixed content
    try:
        with open(filepath, 'w', encoding='utf-8') as f:
            f.write(new_content)
        return True
    except Exception as e:
        print(f"Error writing {filepath}: {e}", file=sys.stderr)
        return False


def main():
    parser = argparse.ArgumentParser(
        description='Check and fix license headers in source files.'
    )
    parser.add_argument(
        '--check',
        action='store_true',
        help='Check mode: verify headers and exit with error if violations found'
    )
    parser.add_argument(
        '--fix',
        action='store_true',
        help='Fix mode: automatically add or update headers'
    )
    parser.add_argument(
        '--files',
        type=str,
        metavar='FILE',
        help='Read list of files to check from FILE (use "-" for stdin). If not specified, checks all tracked files.'
    )

    args = parser.parse_args()

    if not args.check and not args.fix:
        parser.error('Must specify either --check or --fix')

    if args.check and args.fix:
        parser.error('Cannot specify both --check and --fix')

    # Get files to check
    if args.files:
        if args.files == '-':
            # Read from stdin
            all_files = read_files_from_stdin()
        else:
            print("Use - as arg to read files from stdin.");
            sys.exit(1)
        # Filter to only checkable files
        files_to_check = [f for f in all_files if should_check_file(f)]
    else:
        # Get all tracked files
        all_files = get_tracked_files()
        files_to_check = [f for f in all_files if should_check_file(f)]

    print(f"Checking {len(files_to_check)} files for license headers...")

    violations = []
    fixed = []

    for filepath in files_to_check:
        if not os.path.exists(filepath):
            continue

        try:
            with open(filepath, 'r', encoding='utf-8') as f:
                content = f.read()
        except Exception as e:
            print(f"Warning: Could not read {filepath}: {e}", file=sys.stderr)
            continue

        # Get expected header with appropriate year
        expected_header = get_expected_header(filepath, content)
        if not expected_header:
            continue

        if not check_header(content, expected_header):
            violations.append(filepath)

            if args.fix:
                if fix_header(filepath, expected_header):
                    fixed.append(filepath)
                    print(f"Fixed: {filepath}")
                else:
                    print(f"Failed to fix: {filepath}", file=sys.stderr)

    # Report results
    if args.check:
        if violations:
            print(f"\nFound {len(violations)} files with missing or incorrect license headers:")
            for filepath in violations:
                print(f"  - {filepath}")
            print("\nTo fix these issues locally, run:")
            print("  cd $(git rev-parse --show-toplevel) && ./scripts/get-pr-files.sh license-check | python3 scripts/check_license_headers.py --fix --files -")
            sys.exit(1)
        else:
            print("All files have correct license headers!")
            sys.exit(0)

    elif args.fix:
        if fixed:
            print(f"\nFixed {len(fixed)} files")
        if len(violations) > len(fixed):
            failed_count = len(violations) - len(fixed)
            print(f"Failed to fix {failed_count} files", file=sys.stderr)
            sys.exit(1)
        else:
            print("All license headers are now correct!")
            sys.exit(0)
            


if __name__ == '__main__':
    main()
