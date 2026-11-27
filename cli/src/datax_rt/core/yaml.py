# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Minimal, standard-library-only YAML reader.

Supported
---------
* block mappings (``key: value``), nested by indentation
* block sequences (``- item``), including sequences of mappings
* inline flow sequences (``[a, b, c]``)
* scalars: bare/quoted strings, ints, floats, ``true``/``false``, ``null``/``~``
* ``#`` comments and blank lines
* a top-level document that is a mapping

NOT supported
--------------------------------------------------
Encountering one of these does **not** raise. The offending key is dropped from
the parsed mapping, a warning is emitted, and the rest of the document parses
normally:

* block scalars (``|``, ``>``)
* anchors / aliases (``&a``, ``*a``) and tags (``!!str``)
* flow mappings (``{a: 1}``)
* multi-document streams (``---``) and complex keys
"""

from __future__ import annotations

__all__ = ["load_yaml", "loads"]

import logging
import re
from typing import TYPE_CHECKING, Any

if TYPE_CHECKING:
    from pathlib import Path


from collections.abc import Callable
from pathlib import Path

_log = logging.getLogger("datax_rt")

# Sentinel marking a line whose value uses an unsupported feature. The key is
# dropped from the resulting mapping (see _build_mapping).
_SKIP = object()
# YAML mapping separators require whitespace or end-of-line, unlike namespace colons.
_MAPPING_SEPARATOR = re.compile(r":(?=\s|$)")


type YAMLLoader = Callable[[Path], Any]


def load_yaml(path: Path) -> Any:  # noqa: ANN401
    """Load a YAML file using the minimal reader and return its contents."""
    return loads(path.read_text(encoding="utf-8"), source=str(path))


def loads(text: str, *, source: str = "<string>") -> Any:  # noqa: ANN401
    """Parse YAML *text* from the supported subset and return Python objects."""
    lines = _tokenize(text, source)
    value, _ = _parse_block(lines, 0, indent=0, source=source)
    return value if value is not None else {}


# ---------------------------------------------------------------------------
# Line tokenization
# ---------------------------------------------------------------------------


class _Line:
    """A significant (non-blank, non-comment) source line."""

    __slots__ = ("content", "indent", "number")

    def __init__(self, number: int, indent: int, content: str) -> None:
        self.number = number
        self.indent = indent
        self.content = content


def _tokenize(text: str, source: str) -> list[_Line]:
    """Split *text* into significant lines, dropping blanks and comment-only lines."""
    lines: list[_Line] = []
    for number, raw in enumerate(text.splitlines(), start=1):
        # Strip trailing newline already handled by splitlines; expand tabs so
        # indentation math is consistent.
        expanded = raw.replace("\t", "    ")
        stripped = expanded.strip()
        if not stripped or stripped.startswith("#"):
            continue
        if stripped in ("---", "..."):
            # Multi-document / document-end markers are unsupported. Treat the
            # first document only; warn and stop at a second document start.
            if lines:
                _warn(source, number, "multi-document stream; ignoring everything after '---'")
                break
            continue
        indent = len(expanded) - len(expanded.lstrip(" "))
        lines.append(_Line(number, indent, stripped))
    return lines


# ---------------------------------------------------------------------------
# Block parsing
# ---------------------------------------------------------------------------


def _parse_block(lines: list[_Line], index: int, indent: int, source: str) -> tuple[Any, int]:
    """Parse a block (mapping or sequence) whose items sit at column >= *indent*.

    Returns the parsed value and the index of the first line that no longer
    belongs to this block.
    """
    if index >= len(lines):
        return None, index

    first = lines[index]
    if first.indent < indent:
        return None, index

    if first.content.startswith("- "):
        return _parse_sequence(lines, index, first.indent, source)
    return _parse_mapping(lines, index, first.indent, source)


def _parse_sequence(
    lines: list[_Line], index: int, indent: int, source: str
) -> tuple[list[Any], int]:
    """Parse a block sequence (``- item`` lines) at column *indent*."""
    items: list[Any] = []
    while index < len(lines):
        line = lines[index]
        if line.indent < indent or not line.content.startswith("- "):
            break
        if line.indent > indent:
            # Deeper indentation that is not part of a recognized nested block.
            break

        rest = line.content[2:].strip()
        index += 1

        if not rest:
            # "-" alone: value is the nested block on the following lines.
            value, index = _parse_block(lines, index, indent + 1, source)
            items.append(value)
            continue

        if _is_mapping_entry(rest):
            # Inline mapping start on the dash line, e.g. "- id: foo".
            value, index = _parse_inline_mapping_item(lines, index, line.indent, rest, source)
            if value is not _SKIP:
                items.append(value)
            continue

        scalar = _parse_scalar(rest, source, line.number)
        if scalar is not _SKIP:
            items.append(scalar)

    return items, index


def _parse_inline_mapping_item(
    lines: list[_Line], index: int, dash_indent: int, rest: str, source: str
) -> tuple[Any, int]:
    """Parse a sequence item that begins a mapping on the dash line.

    ``rest`` is the text after ``- `` (e.g. ``id: foo``). Subsequent keys of the
    same mapping are indented past the dash.
    """
    mapping: dict[str, Any] = {}
    # The implied indent of keys in this mapping is the column where ``rest``
    # begins: dash_indent + len("- ").
    key_indent = dash_indent + 2
    index = _consume_mapping_entry(
        rest, lines, index, key_indent, mapping, source, lines[index - 1].number
    )
    # Continue with any further keys belonging to this same item.
    value, index = _parse_mapping(lines, index, key_indent, source, into=mapping)
    return value, index


def _parse_mapping(
    lines: list[_Line],
    index: int,
    indent: int,
    source: str,
    *,
    into: dict[str, Any] | None = None,
) -> tuple[dict[str, Any], int]:
    """Parse a block mapping whose keys sit at column *indent*."""
    mapping: dict[str, Any] = into if into is not None else {}

    while index < len(lines):
        line = lines[index]
        if line.indent < indent:
            break
        if line.indent > indent:
            # Stray deeper line with no owning key; skip defensively.
            _warn(source, line.number, "unexpected indentation; line skipped")
            index += 1
            continue
        if line.content.startswith("- "):
            # A sequence at this level does not belong to the mapping.
            break
        if not _is_mapping_entry(line.content):
            _warn(source, line.number, "not a 'key: value' entry; line skipped")
            index += 1
            continue

        index = _consume_mapping_entry(
            line.content, lines, index + 1, indent, mapping, source, line.number
        )

    return mapping, index


def _consume_mapping_entry(
    content: str,
    lines: list[_Line],
    next_index: int,
    indent: int,
    mapping: dict[str, Any],
    source: str,
    number: int,
) -> int:
    """Parse one ``key: value`` entry and store it; return the next line index.

    ``next_index`` is the index of the line *after* the key line.
    """
    raw_key, raw_value = _MAPPING_SEPARATOR.split(content, maxsplit=1)
    key = _parse_key(raw_key, source, number)
    value_text = raw_value.strip()

    if key is _SKIP:
        # Unsupported key form (e.g. complex/quoted-unsupported). Drop it but
        # still skip over any nested block it owns.
        _, next_index = _parse_value_block(lines, next_index, indent, source)
        return next_index

    if value_text == "":
        child, next_index = _parse_value_block(lines, next_index, indent, source)
        mapping[key] = child
        return next_index

    if _is_block_scalar_indicator(value_text):
        _warn(source, number, f"block scalar for key {key!r}; key skipped")
        # Consume the indented block scalar body so it is not mis-parsed.
        _, next_index = _skip_indented_block(lines, next_index, indent)
        return next_index

    if value_text.startswith("[") and not _flow_balanced(value_text):
        # Multi-line flow sequence continuing on following lines.
        text, next_index = _collect_flow(value_text, lines, next_index)
        scalar = _parse_scalar(text, source, number)
        if scalar is not _SKIP:
            mapping[key] = scalar
        return next_index

    scalar = _parse_scalar(value_text, source, number)
    if scalar is _SKIP:
        return next_index
    mapping[key] = scalar
    return next_index


def _parse_value_block(
    lines: list[_Line], index: int, key_indent: int, source: str
) -> tuple[Any, int]:
    """Parse the value that follows a ``key:`` with no inline value.

    The value may be (in order of precedence):

    * a multi-line flow sequence ``[ ... ]`` starting on the next line,
    * a nested mapping/sequence indented deeper than the key,
    * a block sequence at the *same* indentation as the key (valid YAML), or
    * nothing — in which case the value is ``None``.
    """
    if index >= len(lines):
        return None, index

    nxt = lines[index]

    if nxt.indent >= key_indent and nxt.content.startswith("["):
        if _flow_balanced(nxt.content):
            return _parse_scalar(nxt.content, source, nxt.number), index + 1
        text, index = _collect_flow(nxt.content, lines, index + 1)
        return _parse_scalar(text, source, nxt.number), index

    if nxt.indent > key_indent:
        return _parse_block(lines, index, nxt.indent, source)

    if nxt.indent == key_indent and nxt.content.startswith("- "):
        # Block sequence whose items align with the parent key column.
        return _parse_sequence(lines, index, key_indent, source)

    return None, index


def _flow_balanced(text: str) -> bool:
    """True if square brackets in *text* are balanced (ignoring quoted spans)."""
    depth = 0
    quote: str | None = None
    for ch in text:
        if quote is not None:
            if ch == quote:
                quote = None
        elif ch in "\"'":
            quote = ch
        elif ch == "[":
            depth += 1
        elif ch == "]":
            depth -= 1
    return depth == 0


def _collect_flow(first: str, lines: list[_Line], index: int) -> tuple[str, int]:
    """Accumulate lines from *index* onward until the flow sequence brackets close."""
    buf = first
    while not _flow_balanced(buf) and index < len(lines):
        buf += " " + lines[index].content
        index += 1
    return buf, index


def _skip_indented_block(lines: list[_Line], index: int, indent: int) -> tuple[None, int]:
    """Advance past all lines indented deeper than *indent* (block-scalar body)."""
    while index < len(lines) and lines[index].indent > indent:
        index += 1
    return None, index


# ---------------------------------------------------------------------------
# Scalars and helpers
# ---------------------------------------------------------------------------


def _is_mapping_entry(content: str) -> bool:
    """True if *content* looks like a ``key: value`` (or ``key:``) entry."""
    parts = _MAPPING_SEPARATOR.split(content, maxsplit=1)
    if len(parts) == 1:
        return False
    key = parts[0].strip()
    if not key:
        return False
    # "key:" or "key: value" — but not "[a, b]" or a bare scalar with a colon
    # inside quotes. Quoted keys are treated as unsupported (skipped) downstream.
    return not key.startswith(("[", "{", "-"))


def _is_block_scalar_indicator(value_text: str) -> bool:
    """True if a value is a block scalar header (``|`` or ``>``, with chomping)."""
    if not value_text:
        return False
    head = value_text[0]
    if head not in "|>":
        return False
    # Allow only block-scalar headers like '|', '>', '|-', '>-', '|+', '>2'.
    return all(ch in "|>+-0123456789" for ch in value_text)


def _parse_key(raw_key: str, source: str, number: int) -> Any:  # noqa: ANN401
    """Parse a mapping key; unsupported key forms return the _SKIP sentinel."""
    key = raw_key.strip()
    if key.startswith(("&", "*", "!", "?")):
        _warn(source, number, f"unsupported key form {key!r}; key skipped")
        return _SKIP
    return _unquote(key)


def _parse_scalar(text: str, source: str, number: int) -> Any:  # noqa: ANN401
    """Parse a scalar or inline flow sequence; unsupported forms return _SKIP."""
    text = _strip_inline_comment(text)

    if text.startswith("{"):
        _warn(source, number, "flow mapping is unsupported; value skipped")
        return _SKIP
    if text.startswith(("&", "*", "!")):
        _warn(source, number, f"anchor/alias/tag {text!r} is unsupported; value skipped")
        return _SKIP

    if text.startswith("["):
        return _parse_flow_sequence(text, source, number)

    return _parse_plain_scalar(text)


def _parse_flow_sequence(text: str, source: str, number: int) -> Any:  # noqa: ANN401
    """Parse an inline flow sequence ``[a, b, c]`` of scalars."""
    if not text.endswith("]"):
        _warn(source, number, "malformed flow sequence; value skipped")
        return _SKIP
    inner = text[1:-1].strip()
    if not inner:
        return []
    items: list[Any] = []
    for part in _split_flow(inner):
        scalar = _parse_plain_scalar(part.strip())
        items.append(scalar)
    return items


def _split_flow(inner: str) -> list[str]:
    """Split flow-sequence contents on commas, respecting quotes."""
    parts: list[str] = []
    buf: list[str] = []
    quote: str | None = None
    for ch in inner:
        if quote is not None:
            buf.append(ch)
            if ch == quote:
                quote = None
        elif ch in "\"'":
            quote = ch
            buf.append(ch)
        elif ch == ",":
            parts.append("".join(buf))
            buf = []
        else:
            buf.append(ch)
    if buf:
        parts.append("".join(buf))
    return parts


# YAML 1.2 core-schema constants (matching ruamel's default resolver). Only
# these spellings are special; ``yes``/``no``/``on``/``off`` stay strings.
_CONSTANTS: dict[str, Any] = {
    "": None,
    "~": None,
    "null": None,
    "Null": None,
    "NULL": None,
    "true": True,
    "True": True,
    "TRUE": True,
    "false": False,
    "False": False,
    "FALSE": False,
}


def _parse_plain_scalar(text: str) -> Any:  # noqa: ANN401
    """Convert a scalar token to int/float/bool/None/str (YAML 1.2 core schema)."""
    unquoted = _unquote(text)
    if unquoted is not text:
        # Quoted scalars are always strings, regardless of content.
        return unquoted

    if text in _CONSTANTS:
        return _CONSTANTS[text]

    number = _try_number(text)
    return number if number is not None else text


def _try_number(text: str) -> int | float | None:
    """Parse *text* as an int or float, or return None if it is neither."""
    as_int = _try_int(text)
    if as_int is not None:
        return as_int
    return _try_float(text)


def _unquote(text: str) -> str:
    """Strip matching single or double quotes; return *text* unchanged otherwise.

    Returns the *same object* when no quotes are stripped, so callers can detect
    "was this quoted?" via identity.
    """
    min_quoted_len = 2
    if len(text) >= min_quoted_len and text[0] == text[-1] and text[0] in "\"'":
        return text[1:-1]
    return text


def _try_int(text: str) -> int | None:
    try:
        # Reject floats like "1.0" and avoid bool/underscore surprises.
        if any(c in text for c in ".eExX"):
            return None
        return int(text)
    except ValueError:
        return None


def _try_float(text: str) -> float | None:
    try:
        return float(text)
    except ValueError:
        return None


def _strip_inline_comment(text: str) -> str:
    """Remove a trailing ``# comment`` not inside quotes or a flow sequence."""
    quote: str | None = None
    depth = 0
    for i, ch in enumerate(text):
        if quote is not None:
            if ch == quote:
                quote = None
        elif ch in "\"'":
            quote = ch
        elif ch == "[":
            depth += 1
        elif ch == "]":
            depth = max(0, depth - 1)
        elif ch == "#" and depth == 0 and i > 0 and text[i - 1] == " ":
            return text[:i].rstrip()
    return text.strip()


def _warn(source: str, number: int, message: str) -> None:
    _log.warning("yaml: %s:%d: %s", source, number, message)
