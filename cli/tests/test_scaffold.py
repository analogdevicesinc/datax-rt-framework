# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for chain create."""

from __future__ import annotations

from pathlib import Path

import pytest

from datax_rt.codegen.init import chain_init


class TestCreateChain:
    def test_creates_signal_chain_yaml(self, tmp_path: Path) -> None:
        target = tmp_path / "my-app"
        chain_init(target, "my-app", "posix")
        assert (target / "signal_chain.yaml").is_file()

    def test_yaml_contains_app_name(self, tmp_path: Path) -> None:
        target = tmp_path / "demo"
        chain_init(target, "demo", "zephyr")
        content = (target / "signal_chain.yaml").read_text()
        assert "name: demo" in content

    def test_yaml_contains_platform(self, tmp_path: Path) -> None:
        target = tmp_path / "demo"
        chain_init(target, "demo", "posix")
        content = (target / "signal_chain.yaml").read_text()
        assert "platform: posix" in content

    def test_yaml_contains_settings_block(self, tmp_path: Path) -> None:
        target = tmp_path / "demo"
        chain_init(target, "demo", "posix")
        content = (target / "signal_chain.yaml").read_text()
        assert "settings:" in content

    def test_raises_if_directory_exists(self, tmp_path: Path) -> None:
        target = tmp_path / "existing"
        target.mkdir()
        with pytest.raises(FileExistsError):
            chain_init(target, "existing", "posix")
