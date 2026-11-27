# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Resolve ``register_module()`` declarations from module CMakeLists files."""

from __future__ import annotations

__all__ = ["resolve_cmake_modules"]

import logging
import re
import shlex
from pathlib import Path

from .models import DEFAULT_CMAKE_NAMESPACE, CMakeModuleRegistration

_REGISTER_MODULE_RE = re.compile(r"\bregister_module\s*\(", re.IGNORECASE)

_log = logging.getLogger("datax_rt")


def resolve_cmake_modules(module_roots: list[Path]) -> list[CMakeModuleRegistration]:
    """Parse ``register_module()`` calls from each module root's CMakeLists.txt.

    Args:
        module_roots: Directories that each contain a ``CMakeLists.txt`` file.

    Raises:
        FileNotFoundError: If a module root or its ``CMakeLists.txt`` file is missing.
        NotADirectoryError: If a module root is not a directory.
        ValueError: If a ``register_module()`` invocation does not include a name.
    """
    registrations: list[CMakeModuleRegistration] = []

    for root_str in module_roots:
        root = Path(root_str)
        if not root.exists():
            raise FileNotFoundError(f"module root not found: {root}")
        if not root.is_dir():
            raise NotADirectoryError(f"module root is not a directory: {root}")

        cmake_path = root / "CMakeLists.txt"
        if not cmake_path.is_file():
            raise FileNotFoundError(f"module CMakeLists.txt not found: {cmake_path}")

        registrations.extend(_parse_register_module_calls(cmake_path))

    return registrations


def _parse_register_module_calls(cmake_path: Path) -> list[CMakeModuleRegistration]:
    content = cmake_path.read_text()
    registrations: list[CMakeModuleRegistration] = []

    for body in _iter_macro_bodies(content):
        name = _extract_module_name(body)
        requires_platform = _extract_keyword_values(body, "REQUIRES_PLATFORM")
        compatibility_arch = _extract_keyword_values(body, "COMPATIBILITY_ARCH")
        namespace = _extract_keyword_values(body, "NAMESPACE")
        registrations.append(
            CMakeModuleRegistration(
                name=name,
                cmake_path=cmake_path,
                requires_platform=tuple(requires_platform),
                compatibility_arch=tuple(compatibility_arch),
                namespace=namespace[0] if namespace else DEFAULT_CMAKE_NAMESPACE,
            )
        )

    return registrations


def _iter_macro_bodies(content: str) -> list[str]:
    bodies: list[str] = []

    for match in _REGISTER_MODULE_RE.finditer(content):
        open_paren = match.end() - 1
        depth = 1
        cursor = open_paren + 1
        in_quote = False

        while cursor < len(content) and depth > 0:
            char = content[cursor]
            if char == '"':
                in_quote = not in_quote
            elif not in_quote:
                if char == "(":
                    depth += 1
                elif char == ")":
                    depth -= 1
            cursor += 1

        if depth != 0:
            raise ValueError(f"Unterminated register_module() call in {content!r}")

        bodies.append(content[open_paren + 1 : cursor - 1])

    return bodies


_CMAKE_KEYWORDS: set[str] = {
    "NAME",
    "NAMESPACE",
    "SOURCES",
    "HEADERS",
    "DEPENDENCIES",
    "REQUIRES_PLATFORM",
    "COMPATIBILITY_ARCH",
    "ZEPHYR_SOURCES",
    "ZEPHYR_HEADERS",
    "BM_SOURCES",
    "BM_HEADERS",
    "BM_DEPENDENCIES",
    "NOOS_SOURCES",
    "NOOS_HEADERS",
}


def _extract_keyword_values(body: str, keyword: str) -> list[str]:
    """Extract values following a CMake keyword until the next keyword or end."""
    lexer = shlex.shlex(body, posix=True)
    lexer.commenters = "#"
    lexer.whitespace_split = True
    tokens = list(lexer)
    upper_tokens = [t.upper() for t in tokens]

    if keyword not in upper_tokens:
        return []

    start = upper_tokens.index(keyword) + 1
    values: list[str] = []
    for token in tokens[start:]:
        if token.upper() in _CMAKE_KEYWORDS:
            break
        if token.startswith("$"):
            # A CMake variable reference (e.g. ${ALLOWED_ARCH}) cannot be
            # resolved by static parsing. Dropping it silently would yield an
            # empty constraint that disables the compatibility check entirely,
            # so warn rather than fail quietly.
            _log.warning(
                "cmake module parsing: ignoring unresolved variable reference "
                "%r in %s — compatibility constraint may be incomplete",
                token,
                keyword,
            )
            continue
        values.append(token)
    return values


def _extract_module_name(body: str) -> str:
    lexer = shlex.shlex(body, posix=True)
    lexer.commenters = "#"
    lexer.whitespace_split = True
    tokens = list(lexer)
    if not tokens:
        raise ValueError("register_module() call is missing arguments")

    upper_tokens = [token.upper() for token in tokens]
    if "NAME" in upper_tokens:
        name_index = upper_tokens.index("NAME") + 1
        if name_index >= len(tokens):
            raise ValueError("register_module(NAME ...) is missing the module name")
        return tokens[name_index]

    return tokens[0]
