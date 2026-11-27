# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for the stdlib-only YAML reader."""

from __future__ import annotations

import io
from pathlib import Path
from typing import Any

import pytest
from ruamel.yaml import YAML

from datax_rt.core import yaml

_REPO_ROOT = Path(__file__).resolve().parents[2]
_LIB_DIR = _REPO_ROOT / "lib"


# ---------------------------------------------------------------------------
# Supported subset
# ---------------------------------------------------------------------------


def test_block_mapping_and_scalars() -> None:
    data = yaml.loads(
        "family: test_family\n"
        "count: 3\n"
        "ratio: 1.5\n"
        "enabled: true\n"
        "disabled: false\n"
        "nothing: null\n"
        "tilde: ~\n"
    )
    assert data == {
        "family": "test_family",
        "count": 3,
        "ratio": 1.5,
        "enabled": True,
        "disabled": False,
        "nothing": None,
        "tilde": None,
    }


def test_nested_mapping_by_indentation() -> None:
    data = yaml.loads(
        "subsystems:\n  test_soc/dsp:\n    arch: xtensa\n  test_soc/cpu:\n    arch: arm\n"
    )
    assert data == {
        "subsystems": {
            "test_soc/dsp": {"arch": "xtensa"},
            "test_soc/cpu": {"arch": "arm"},
        }
    }


def test_block_sequence_of_scalars() -> None:
    data = yaml.loads("excluded:\n  - test_device\n  - foo_bar\n")
    assert data == {"excluded": ["test_device", "foo_bar"]}


def test_block_sequence_at_key_indent() -> None:
    # Valid YAML: sequence items aligned with the parent key column.
    data = yaml.loads("include:\n- path: ../gain_node.yaml\n  format: component\n")
    assert data == {"include": [{"path": "../gain_node.yaml", "format": "component"}]}


def test_block_sequence_of_mappings() -> None:
    data = yaml.loads("definitions:\n  - id: scale\n    type: float\n  - id: rate\n    type: int\n")
    assert data == {
        "definitions": [
            {"id": "scale", "type": "float"},
            {"id": "rate", "type": "int"},
        ]
    }


def test_inline_flow_sequence() -> None:
    data = yaml.loads("output: [float]\nbounds: [0.0, 1000.0]\nenv: [A, B, C]\n")
    assert data == {"output": ["float"], "bounds": [0.0, 1000.0], "env": ["A", "B", "C"]}


def test_multiline_flow_sequence() -> None:
    data = yaml.loads("enum:\n  [\n    lowpass,\n    highpass,\n    notch,\n  ]\n")
    assert data == {"enum": ["lowpass", "highpass", "notch"]}


def test_quoted_strings_preserve_type() -> None:
    data = yaml.loads("version: \"1.0\"\nname: 'gain'\n")
    assert data == {"version": "1.0", "name": "gain"}


def test_comments_and_blank_lines_ignored() -> None:
    data = yaml.loads("# header comment\n\nfamily: host  # trailing comment\n  \narch: native\n")
    assert data == {"family": "host", "arch": "native"}


def test_hash_inside_quotes_is_not_a_comment() -> None:
    data = yaml.loads('color: "#ff0000"\n')
    assert data == {"color": "#ff0000"}


def test_empty_document_returns_empty_mapping() -> None:
    assert yaml.loads("# only a comment\n") == {}


def test_yaml_12_core_schema_keeps_yes_no_as_strings() -> None:
    # YAML 1.2 (matching ruamel default) — only true/false/null are special.
    data = yaml.loads("a: yes\nb: no\nc: on\n")
    assert data == {"a": "yes", "b": "no", "c": "on"}


# ---------------------------------------------------------------------------
# Unsupported features: skipped (key dropped), never raising
# ---------------------------------------------------------------------------


def test_block_scalar_key_is_skipped(caplog: pytest.LogCaptureFixture) -> None:
    text = "id: gain\ndescription: >\n  multi line\n  folded text\nrest: kept\n"
    with caplog.at_level("WARNING", logger="datax_rt"):
        data = yaml.loads(text)
    assert data == {"id": "gain", "rest": "kept"}
    assert "description" not in data
    assert any("block scalar" in r.message for r in caplog.records)


def test_literal_block_scalar_key_is_skipped() -> None:
    text = "id: x\nnote: |\n  line one\n  line two\nkept: yes\n"
    assert yaml.loads(text) == {"id": "x", "kept": "yes"}


def test_flow_mapping_value_is_skipped(caplog: pytest.LogCaptureFixture) -> None:
    with caplog.at_level("WARNING", logger="datax_rt"):
        data = yaml.loads("a: {x: 1}\nb: 2\n")
    assert data == {"b": 2}
    assert any("flow mapping" in r.message for r in caplog.records)


def test_anchor_value_is_skipped() -> None:
    assert yaml.loads("a: &anchor 1\nb: 2\n") == {"b": 2}


def test_second_document_is_ignored(caplog: pytest.LogCaptureFixture) -> None:
    with caplog.at_level("WARNING", logger="datax_rt"):
        data = yaml.loads("a: 1\n---\nb: 2\n")
    assert data == {"a": 1}
    assert any("multi-document" in r.message for r in caplog.records)


def test_malformed_input_does_not_raise() -> None:
    # Garbage that is not a mapping entry is skipped, never an exception.
    data = yaml.loads("a: 1\nthis line has no colon\nb: 2\n")
    assert data == {"a": 1, "b": 2}


# ---------------------------------------------------------------------------
# Conformance against ruamel on checked-in descriptors
# ---------------------------------------------------------------------------


def _all_descriptor_paths() -> list[Path]:
    if not _LIB_DIR.is_dir():
        return []
    return sorted(_LIB_DIR.rglob("*.yaml"))


def _normalize(value: Any) -> Any:
    """Coerce ruamel's container/scalar subclasses to plain Python objects."""
    if isinstance(value, dict):
        return {k: _normalize(v) for k, v in value.items()}
    if isinstance(value, list):
        return [_normalize(v) for v in value]
    if value is None or isinstance(value, bool):
        return value
    if isinstance(value, int):
        return int(value)
    if isinstance(value, float):
        return float(value)
    return str(value)


def _restrict(reference: Any, subset: Any) -> Any:
    """Project *reference* (ruamel) onto the keys/shape the minimal reader kept.

    The minimal reader deliberately drops keys carrying unsupported features
    (e.g. ``description: >``). The conformance contract is equality only on the
    keys it *does* produce.
    """
    if isinstance(subset, dict) and isinstance(reference, dict):
        return {k: _restrict(reference.get(k), subset[k]) for k in subset}
    if isinstance(subset, list) and isinstance(reference, list) and len(subset) == len(reference):
        return [_restrict(r, s) for r, s in zip(reference, subset, strict=True)]
    return reference


@pytest.mark.parametrize(
    "path", _all_descriptor_paths(), ids=lambda p: str(p.relative_to(_REPO_ROOT))
)
def test_miniyaml_agrees_with_ruamel(path: Path) -> None:
    text = path.read_text(encoding="utf-8")

    ruamel_doc = _normalize(YAML().load(io.StringIO(text)) or {})
    mini_doc = _normalize(yaml.loads(text, source=str(path)))

    assert _restrict(ruamel_doc, mini_doc) == mini_doc, (
        f"{path}: minimal reader diverged from ruamel on a supported key"
    )
