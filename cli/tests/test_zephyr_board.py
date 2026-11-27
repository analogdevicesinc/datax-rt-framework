# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Zephyr board metadata published by the resolver and consumed by CMake."""

import re
from pathlib import Path

import pytest

from datax_rt.core import (
    InvalidSocDescriptorError,
    ZephyrBoard,
    list_boards,
    resolve_build_configuration,
)
from datax_rt.core.board import validate_board
from datax_rt.core.board_resolution import resolve_zephyr_board
from datax_rt.core.target_resolution import resolve_target, validate_soc_descriptor
from datax_rt.core.yaml import load_yaml

_REPO = Path(__file__).resolve().parents[2]
_ZEPHYR = "    toolchain:\n      zephyr: zephyr\n"


def _soc(root: Path, name: str, subsystem: str, body: str, *, board: str = "acme") -> Path:
    directory = root / name
    (directory / board).mkdir(parents=True)
    (directory / board / "board.yaml").write_text(f"subsystems: [{subsystem}]\n", encoding="utf-8")
    soc_yaml = directory / "soc.yaml"
    soc_yaml.write_text(
        f"family: test\nsubsystems:\n  {subsystem}:\n    arch: arm\n{body}", encoding="utf-8"
    )
    return soc_yaml


def _framework(tmp_path: Path, body: str = _ZEPHYR) -> Path:
    framework = tmp_path / "framework"
    _soc(framework / "lib" / "target", "chip", "core0", body)
    return framework


def _resolve(framework: Path, target: str, platform: str) -> dict[str, str]:
    return resolve_build_configuration(
        target,
        platform,
        framework,
        environment_package_roots=[],
        package_registry_path=framework.parent / "absent-registry.json",
    ).as_cmake_vars()


def test_zephyr_board_is_the_target_board_with_soc_and_subsystem_qualifiers(
    tmp_path: Path,
) -> None:
    variables = _resolve(_framework(tmp_path), "acme/chip/core0", "zephyr")
    assert variables["DXRT_ZEPHYR_BOARD_TARGET"] == "acme/chip/core0"
    assert variables["DXRT_ZEPHYR_BOARD"] == "acme"
    assert variables["DXRT_ZEPHYR_BOARD_QUALIFIERS"] == "chip;core0"


def test_soc_qualifiers_override_the_default(tmp_path: Path) -> None:
    body = _ZEPHYR + "    zephyr:\n      qualifiers: [chip, core0, ns]\n"
    variables = _resolve(_framework(tmp_path, body), "acme/chip/core0", "zephyr")
    assert variables["DXRT_ZEPHYR_BOARD_TARGET"] == "acme/chip/core0/ns"
    assert variables["DXRT_ZEPHYR_BOARD_QUALIFIERS"] == "chip;core0;ns"


def test_target_without_zephyr_publishes_no_board(tmp_path: Path) -> None:
    framework = _framework(tmp_path, body="    toolchain:\n      bm: arm-none-eabi\n")
    variables = _resolve(framework, "acme/chip/core0", "bm")
    assert variables["DXRT_ZEPHYR_BOARD"] == ""
    assert variables["DXRT_ZEPHYR_BOARD_QUALIFIERS"] == ""
    assert variables["DXRT_ZEPHYR_BOARD_TARGET"] == ""


def test_resolver_emits_every_board_variable_cmake_reads(tmp_path: Path) -> None:
    """CMake only reads these names; a missing producer made every Zephyr configure fail."""
    wanted = set()
    for path in (_REPO / "cmake").rglob("*.cmake"):
        wanted.update(re.findall(r"\bDXRT_ZEPHYR_BOARD\w*", path.read_text(encoding="utf-8")))
    assert "DXRT_ZEPHYR_BOARD_TARGET" in wanted
    emitted = _resolve(_framework(tmp_path), "acme/chip/core0", "zephyr")
    assert wanted <= emitted.keys()


def test_framework_boards_resolve() -> None:
    """Every framework board and subsystem it lists resolves; Zephyr ones publish their board."""
    checked = 0
    root = _REPO / "lib" / "target"
    for soc_yaml in sorted(root.rglob("soc.yaml")):
        soc_dir = soc_yaml.parent
        if soc_dir.parent.name == "host":
            continue
        for board in list_boards(soc_dir):
            for subsystem in board.subsystems:
                target = resolve_target(f"{board.name}/{soc_dir.name}/{subsystem}", [root])
                validate_soc_descriptor(soc_yaml, subsystem)
                validate_board(target)
                entry = next(
                    value
                    for key, value in load_yaml(soc_yaml)["subsystems"].items()
                    if key.rsplit("/", 1)[-1] == subsystem
                )
                has_zephyr = "zephyr" in (entry.get("toolchain") or {})
                assert (resolve_zephyr_board(target) is not None) == has_zephyr, target.target
                checked += 1
    assert checked


def test_framework_board_directories_declare_themselves() -> None:
    """A directory with board files but no ``board.yaml`` would be rejected as a target."""
    for soc_yaml in sorted((_REPO / "lib" / "target").rglob("soc.yaml")):
        for child in sorted(path for path in soc_yaml.parent.iterdir() if path.is_dir()):
            board_files = [*child.glob("CMakeLists.txt"), *child.glob(f"{child.name}_*")]
            if board_files:
                assert (child / "board.yaml").is_file(), f"{child} has no board.yaml"


def test_board_is_optional_without_a_zephyr_toolchain(tmp_path: Path) -> None:
    soc_yaml = _soc(tmp_path, "soc", "sub", "    toolchain:\n      bm: arm-none-eabi\n")
    validate_soc_descriptor(soc_yaml, "sub")
    target = resolve_target("acme/soc/sub", [tmp_path])
    assert resolve_zephyr_board(target) is None


@pytest.mark.parametrize(
    ("entry", "message"),
    [
        ("    zephyr: board\n", "must be a mapping"),
        ("    zephyr:\n      qualifiers: [x]\n      extra: 1\n", "unknown 'zephyr' key"),
        ("    zephyr:\n      board: b\n", "'zephyr.board' is not supported"),
        ("    zephyr:\n      board: b\n      qualifiers: [x]\n", "board.yaml"),
        ("    zephyr:\n      qualifiers: x\n", "'zephyr.qualifiers' must be"),
        ("    zephyr:\n      qualifiers: [a b]\n", "'zephyr.qualifiers' must be"),
        ("    zephyr:\n      qualifiers: [a/b]\n", "'zephyr.qualifiers' must be"),
    ],
)
def test_malformed_zephyr_entries_are_rejected(entry: str, message: str, tmp_path: Path) -> None:
    soc_yaml = _soc(tmp_path, "soc", "sub", _ZEPHYR + entry)
    with pytest.raises(InvalidSocDescriptorError, match=message):
        validate_soc_descriptor(soc_yaml, "sub")
    with pytest.raises(InvalidSocDescriptorError, match=message):
        resolve_zephyr_board(resolve_target("acme/soc/sub", [tmp_path]))


def test_zephyr_qualifiers_need_a_zephyr_toolchain(tmp_path: Path) -> None:
    body = "    toolchain:\n      bm: arm-none-eabi\n    zephyr:\n      qualifiers: [soc, sub]\n"
    soc_yaml = _soc(tmp_path, "soc", "sub", body)
    with pytest.raises(InvalidSocDescriptorError, match="no 'zephyr' toolchain"):
        validate_soc_descriptor(soc_yaml, "sub")


def test_soc_boards_section_is_rejected(tmp_path: Path) -> None:
    soc_yaml = _soc(tmp_path, "soc", "sub", _ZEPHYR)
    soc_yaml.write_text(
        soc_yaml.read_text(encoding="utf-8") + "boards:\n  other:\n    subsystems: []\n",
        encoding="utf-8",
    )
    with pytest.raises(InvalidSocDescriptorError, match="'boards' is not supported"):
        validate_soc_descriptor(soc_yaml, "sub")


def test_board_target_is_the_board_and_its_qualifiers() -> None:
    assert ZephyrBoard("acme", ("chip", "core0")).target == "acme/chip/core0"
    assert ZephyrBoard("acme").target == "acme"
