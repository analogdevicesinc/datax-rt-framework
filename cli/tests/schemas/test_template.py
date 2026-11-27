# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for TemplateModel — custom validators and alias logic."""

from __future__ import annotations

from pathlib import Path

import pytest
from pydantic import ValidationError

from datax_rt.schemas.v1.component.template import TemplateModel
from datax_rt.yaml import load_yaml

_FIXTURES = Path(__file__).parents[1] / "fixtures" / "schemas" / "component" / "template"


def _load(name: str) -> TemplateModel:
    return TemplateModel.model_validate(load_yaml(_FIXTURES / name))


class TestFixtures:
    def test_single_arg_fixture(self) -> None:
        m = _load("single_arg.yaml")
        assert m.arguments == ["T"]

    def test_multi_arg_fixture(self) -> None:
        m = _load("multi_arg.yaml")
        assert m.arguments == ["T", "U"]


class TestTemplateModel:
    def test_empty_arguments_rejected(self) -> None:
        with pytest.raises(ValidationError):
            TemplateModel.model_validate({"arguments": []})

    def test_invalid_argument_name_rejected(self) -> None:
        with pytest.raises(ValidationError):
            TemplateModel.model_validate({"arguments": ["sampleType"]})

    def test_duplicate_arguments_rejected(self) -> None:
        with pytest.raises(ValidationError):
            TemplateModel.model_validate({"arguments": ["T", "T"]})


class TestTemplateModelAliases:
    """Tests for _coerce_alias_dtypes and _check_aliases model_validators."""

    def test_single_alias_accepted(self) -> None:
        m = TemplateModel.model_validate(
            {
                "arguments": ["SampleType"],
                "aliases": {"counter-float": {"SampleType": "float"}},
            }
        )
        assert m.aliases is not None
        assert "counter-float" in m.aliases
        assert m.aliases["counter-float"] == {"SampleType": "float"}

    def test_multiple_aliases_accepted(self) -> None:
        m = TemplateModel.model_validate(
            {
                "arguments": ["SampleType"],
                "aliases": {
                    "counter-float": {"SampleType": "float"},
                    "counter-int32": {"SampleType": "int32_t"},
                },
            }
        )
        assert m.aliases is not None
        assert len(m.aliases) == 2

    def test_empty_aliases_rejected(self) -> None:
        with pytest.raises(ValidationError):
            TemplateModel.model_validate(
                {
                    "arguments": ["T"],
                    "aliases": {},
                }
            )

    def test_alias_with_unknown_arg_rejected(self) -> None:
        with pytest.raises(ValidationError):
            TemplateModel.model_validate(
                {
                    "arguments": ["SampleType"],
                    "aliases": {"bad-alias": {"Unknown": "float"}},
                }
            )

    def test_alias_with_invalid_dtype_rejected(self) -> None:
        with pytest.raises(ValidationError):
            TemplateModel.model_validate(
                {
                    "arguments": ["SampleType"],
                    "aliases": {"bad-alias": {"SampleType": "not_a_dtype"}},
                }
            )

    def test_alias_any_valid_dtype_accepted(self) -> None:
        m = TemplateModel.model_validate(
            {
                "arguments": ["SampleType"],
                "aliases": {"counter-int32": {"SampleType": "int32_t"}},
            }
        )
        assert m.aliases is not None
        assert m.aliases["counter-int32"] == {"SampleType": "int32_t"}

    def test_alias_key_must_be_valid_id(self) -> None:
        with pytest.raises(ValidationError):
            TemplateModel.model_validate(
                {
                    "arguments": ["T"],
                    "aliases": {"BadAlias": {"T": "float"}},
                }
            )

    def test_alias_missing_required_arg_rejected(self) -> None:
        with pytest.raises(ValidationError):
            TemplateModel.model_validate(
                {
                    "arguments": ["T", "U"],
                    "aliases": {"partial": {"T": "float"}},
                }
            )
