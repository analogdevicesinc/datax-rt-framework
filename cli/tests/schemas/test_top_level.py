# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for top-level ComponentModel field constraints: version, id, type, description."""

from __future__ import annotations

import pytest
from pydantic import ValidationError

from datax_rt.schemas.v1.component import ComponentModel

_BUILD = {"class-name": "ValidNode", "header": "valid_node.hpp"}
_BASE = {
    "version": "1.0",
    "id": "valid-id",
    "type": "node",
    "description": "A description.",
    "build": _BUILD,
}


class TestVersion:
    def test_valid(self) -> None:
        m = ComponentModel.model_validate(_BASE)
        assert m.version == "1.0"

    def test_unsupported_version_rejected(self) -> None:
        with pytest.raises(ValidationError):
            ComponentModel.model_validate({**_BASE, "version": "2.0"})

    def test_missing_version_uses_default(self) -> None:
        m = ComponentModel.model_validate(
            {"id": "gain", "type": "node", "description": "T.", "build": _BUILD}
        )
        assert m.version == "1.0.0"


class TestId:
    """Tests the domain ID format: ^[a-z][a-z0-9-]*$, max 128 chars."""

    def test_simple_alpha(self) -> None:
        m = ComponentModel.model_validate({**_BASE, "id": "gain"})
        assert m.id == "gain"

    def test_with_hyphens(self) -> None:
        m = ComponentModel.model_validate({**_BASE, "id": "my-node-v2"})
        assert m.id == "my-node-v2"

    def test_starts_with_digit_rejected(self) -> None:
        with pytest.raises(ValidationError):
            ComponentModel.model_validate({**_BASE, "id": "1bad"})

    def test_uppercase_letter_rejected(self) -> None:
        with pytest.raises(ValidationError):
            ComponentModel.model_validate({**_BASE, "id": "BadId"})

    def test_underscore_rejected(self) -> None:
        with pytest.raises(ValidationError):
            ComponentModel.model_validate({**_BASE, "id": "bad_id"})

    def test_over_max_length_rejected(self) -> None:
        too_long = "a" + "b" * 128
        with pytest.raises(ValidationError):
            ComponentModel.model_validate({**_BASE, "id": too_long})


class TestType:
    def test_node_accepted(self) -> None:
        m = ComponentModel.model_validate(_BASE)
        assert m.type == "node"

    def test_unknown_type_rejected(self) -> None:
        with pytest.raises(ValidationError):
            ComponentModel.model_validate({**_BASE, "type": "operation"})

    def test_missing_type_defaults_to_node(self) -> None:
        m = ComponentModel.model_validate(
            {"version": "1.0", "id": "gain", "description": "T.", "build": _BUILD}
        )
        assert m.type == "node"


class TestBuildDefaults:
    def test_missing_build_block_defaults_all_build_fields(self) -> None:
        m = ComponentModel.model_validate(
            {
                "version": "1.0",
                "id": "gain-test",
                "type": "node",
                "description": "T.",
            }
        )
        assert m.build.class_name == "GainTestNode"
        assert m.build.cmake_module == "gain_test"

    def test_missing_class_name_defaults_from_id_and_type(self) -> None:
        m = ComponentModel.model_validate(
            {
                "version": "1.0",
                "id": "gain-test",
                "type": "node",
                "description": "T.",
                "build": {},
            }
        )
        assert m.build.class_name == "GainTestNode"

    def test_missing_cmake_module_defaults_from_id(self) -> None:
        m = ComponentModel.model_validate(
            {
                "version": "1.0",
                "id": "gain-test",
                "type": "node",
                "description": "T.",
                "build": {},
            }
        )
        assert m.build.cmake_module == "gain_test"


class TestDescription:
    def test_whitespace_only_stripped_to_empty(self) -> None:
        m = ComponentModel.model_validate({**_BASE, "description": "   "})
        assert m.description == ""

    def test_leading_trailing_whitespace_stripped(self) -> None:
        m = ComponentModel.model_validate({**_BASE, "description": "  hello  "})
        assert m.description == "hello"
