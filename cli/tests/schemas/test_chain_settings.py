# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for ChainSettingsModel — custom _coerce_log_level and JSON schema logic."""

from __future__ import annotations

import pytest
from pydantic import ValidationError

from datax_rt.schemas.v1 import ChainSettingsModel, SignalChainModel

_BASE_CHAIN: dict = {
    "version": "1.0",
    "name": "my-app",
    "platform": "posix",
    "targets": [{"id": "main", "role": "parent", "target": "host"}],
    "chains": [{"id": "main", "target": "main", "nodes": [{"id": "gain"}]}],
}


class TestChainSettingsModel:
    def test_log_level_alias_kebab(self) -> None:
        m = ChainSettingsModel.model_validate({"log-level": "INF"})
        assert m.log_level == 3

    def test_log_level_int(self) -> None:
        m = ChainSettingsModel.model_validate({"log-level": 3})
        assert m.log_level == 3

    def test_log_level_null_rejected(self) -> None:
        with pytest.raises(ValidationError):
            ChainSettingsModel.model_validate({"log-level": None})

    def test_log_level_invalid_string_rejected(self) -> None:
        with pytest.raises(ValidationError):
            ChainSettingsModel.model_validate({"log-level": "VERBOSE"})

    def test_json_schema_log_level_excludes_null(self) -> None:
        schema = ChainSettingsModel.model_json_schema()
        log_field = schema["properties"]["log-level"]
        any_of = log_field.get("anyOf", [])
        assert not any(entry.get("type") == "null" for entry in any_of)


class TestSignalChainModelSettings:
    def test_settings_with_log_level_kebab(self) -> None:
        m = SignalChainModel.model_validate({**_BASE_CHAIN, "settings": {"log-level": "WRN"}})
        assert m.settings is not None
        assert m.settings.log_level == 2

    def test_settings_full_kebab(self) -> None:
        m = SignalChainModel.model_validate({**_BASE_CHAIN, "settings": {"log-level": "DBG"}})
        assert m.settings is not None
        assert m.settings.log_level == 4
