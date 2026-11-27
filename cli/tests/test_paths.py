# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Shared path deduplication through the public core API."""

from pathlib import Path

import pytest

import datax_rt.core
from datax_rt.core import dedupe_paths


@pytest.mark.parametrize("paths", [[], [Path("missing")], [Path("missing")] * 2])
def test_dedupe_paths_accepts_empty_and_nonexistent_paths(paths: list[Path]) -> None:
    assert dedupe_paths(paths) == paths[:1]
    assert "dedupe_paths" in datax_rt.core.__all__


@pytest.mark.parametrize("alias_first", [False, True])
def test_dedupe_paths_preserves_order_and_first_spelling(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch, *, alias_first: bool
) -> None:
    directory = tmp_path / "directory"
    directory.mkdir()
    alias = tmp_path / "alias"
    alias.symlink_to(directory, target_is_directory=True)
    monkeypatch.chdir(tmp_path)
    first, duplicate = (Path("alias"), directory) if alias_first else (directory, Path("alias"))
    other = Path("missing")
    paths = [first, other, duplicate, first]

    result = dedupe_paths(paths)

    assert result == [first, other]
    assert result[0] is first
    assert paths == [first, other, duplicate, first]
