# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Board directories: ``<soc_dir>/<board>/board.yaml`` declares a board and its subsystems."""

from pathlib import Path

import pytest

from datax_rt.core import (
    Board,
    BoardNotFoundError,
    InvalidBoardDescriptorError,
    InvalidTargetError,
    list_boards,
    load_board,
    resolve_build_configuration,
)
from datax_rt.core.board import validate_board
from datax_rt.core.target_resolution import resolve_target

_SOC = """family: test
subsystems:
  chip/core0:
    arch: arm
    toolchain:
      zephyr: zephyr
  chip/core1:
    arch: arm
    toolchain:
      zephyr: zephyr
"""


def _board(soc_dir: Path, name: str, text: str) -> Path:
    directory = soc_dir / name
    directory.mkdir(parents=True, exist_ok=True)
    (directory / "board.yaml").write_text(text, encoding="utf-8")
    return directory


@pytest.fixture
def framework(tmp_path: Path) -> Path:
    """A framework with SoC ``chip`` and boards ``acme`` (core0, core1) and ``acme_fpga`` (core0)."""
    root = tmp_path / "framework"
    soc_dir = root / "lib" / "target" / "vendor" / "chip"
    soc_dir.mkdir(parents=True)
    (soc_dir / "soc.yaml").write_text(_SOC, encoding="utf-8")
    _board(soc_dir, "acme", "subsystems: [core0, core1]\n")
    _board(soc_dir, "acme_fpga", "subsystems: [core0]\n")
    return root


def _soc_dir(framework: Path) -> Path:
    return framework / "lib" / "target" / "vendor" / "chip"


def _resolve(framework: Path, target: str) -> dict[str, str]:
    return resolve_build_configuration(
        target,
        "zephyr",
        framework,
        environment_package_roots=[],
        package_registry_path=framework.parent / "absent-registry.json",
    ).as_cmake_vars()


@pytest.mark.parametrize("target", ["acme/chip/core0", "acme/chip/core1", "acme_fpga/chip/core0"])
def test_each_board_of_a_soc_builds_for_its_own_zephyr_board(framework: Path, target: str) -> None:
    variables = _resolve(framework, target)
    assert variables["DXRT_ZEPHYR_BOARD_TARGET"] == target
    assert (
        Path(variables["DXRT_BOARD_DIR"]) == _soc_dir(framework) / target.split("/", maxsplit=1)[0]
    )


def test_board_rejects_a_subsystem_it_does_not_list(framework: Path) -> None:
    with pytest.raises(InvalidTargetError, match=r"'acme_fpga' does not support .*'core1'.*core0"):
        _resolve(framework, "acme_fpga/chip/core1")


def test_unknown_board_lists_the_declared_boards(framework: Path) -> None:
    with pytest.raises(BoardNotFoundError, match="available boards: acme, acme_fpga"):
        _resolve(framework, "nope/chip/core0")


def test_malformed_sibling_does_not_hide_the_missing_board(framework: Path) -> None:
    _board(_soc_dir(framework), "broken", "- core0\n")
    with pytest.raises(BoardNotFoundError, match="available boards: acme, acme_fpga, broken"):
        _resolve(framework, "nope/chip/core0")


def test_board_directory_without_descriptor_says_how_to_declare_it(framework: Path) -> None:
    (_soc_dir(framework) / "bare").mkdir()
    with pytest.raises(BoardNotFoundError, match=r"create .*bare/board\.yaml"):
        _resolve(framework, "bare/chip/core0")


def test_only_directories_with_a_descriptor_are_boards(framework: Path) -> None:
    utils = _soc_dir(framework) / "utils"
    utils.mkdir()
    (utils / "CMakeLists.txt").write_text("", encoding="utf-8")
    boards = list_boards(_soc_dir(framework))
    assert [board.name for board in boards] == ["acme", "acme_fpga"]
    assert boards[0] == Board("acme", _soc_dir(framework) / "acme", ("core0", "core1"))


def test_board_subsystems_must_be_declared_by_the_soc(framework: Path) -> None:
    _board(_soc_dir(framework), "acme", "subsystems: [core0, dsp]\n")
    with pytest.raises(InvalidBoardDescriptorError, match="'dsp' is not declared"):
        _resolve(framework, "acme/chip/core0")


def test_host_targets_have_no_board(tmp_path: Path) -> None:
    host = tmp_path / "host" / "x86_64"
    host.mkdir(parents=True)
    (host / "soc.yaml").write_text(
        "family: host\nsubsystems:\n  x86_64:\n    arch: x86_64\n", encoding="utf-8"
    )
    assert validate_board(resolve_target("host/x86_64", [tmp_path])) is None


@pytest.mark.parametrize(
    ("text", "message"),
    [
        ("- core0\n", "document root must be a mapping"),
        ("name: acme\n", "unknown key 'name'"),
        ("subsystems: core0\n", "non-empty list"),
        ("subsystems: []\n", "non-empty list"),
        ("subsystems: [chip/core0]\n", "bare name; use 'core0'"),
        ("subsystems: [core0, core0]\n", "lists a name twice"),
        ("subsystems: [1]\n", "must be a name"),
    ],
)
def test_malformed_board_descriptors_are_rejected(tmp_path: Path, text: str, message: str) -> None:
    _board(tmp_path, "acme", text)
    with pytest.raises(InvalidBoardDescriptorError, match=message):
        load_board(tmp_path, "acme")


def test_unreadable_board_descriptor_is_rejected(tmp_path: Path) -> None:
    directory = tmp_path / "acme"
    directory.mkdir()
    (directory / "board.yaml").write_bytes(b"subsystems: [\xff]\n")
    with pytest.raises(InvalidBoardDescriptorError, match="cannot be read"):
        load_board(tmp_path, "acme")


def test_missing_soc_directory_has_no_boards(tmp_path: Path) -> None:
    assert list_boards(tmp_path / "missing") == []
