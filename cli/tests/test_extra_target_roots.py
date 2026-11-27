# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Extra target roots (DXRT_EXTRA_TARGETS) searched for SoC descriptors."""

import json
from pathlib import Path

import pytest

from datax_rt.core import AmbiguousProviderError, resolve_build_configuration
from datax_rt.core.cli_resolve_build import main

_SOC = "family: test\nsubsystems:\n  core0:\n    arch: arm\n"


def _soc(root: Path, name: str) -> Path:
    directory = root / name
    (directory / "board").mkdir(parents=True)
    (directory / "board" / "board.yaml").write_text("subsystems: [core0]\n", encoding="utf-8")
    (directory / "soc.yaml").write_text(_SOC, encoding="utf-8")
    return directory


def _framework(tmp_path: Path) -> Path:
    framework = tmp_path / "framework"
    _soc(framework / "lib" / "target", "chip")
    return framework


def _resolve(
    framework: Path, extra: list[Path] | None, target: str = "board/acme100/core0"
) -> dict[str, str]:
    return resolve_build_configuration(
        target,
        "posix",
        framework,
        environment_package_roots=[],
        package_registry_path=framework.parent / "absent-registry.json",
        extra_target_roots=extra,
    ).as_cmake_vars()


def test_soc_only_in_extra_root_resolves(tmp_path: Path) -> None:
    extra = tmp_path / "extra"
    soc_dir = _soc(extra, "acme100")
    variables = _resolve(_framework(tmp_path), [extra])
    assert Path(variables["DXRT_SOC_DIR"]) == soc_dir.resolve()
    assert Path(variables["DXRT_BOARD_DIR"]) == (soc_dir / "board").resolve()


def test_same_soc_in_framework_and_extra_root_is_ambiguous(tmp_path: Path) -> None:
    extra = tmp_path / "extra"
    _soc(extra, "chip")
    with pytest.raises(AmbiguousProviderError):
        _resolve(_framework(tmp_path), [extra], "board/chip/core0")


@pytest.mark.parametrize("via_package", [False, True])
def test_duplicate_extra_root_is_not_ambiguous(tmp_path: Path, *, via_package: bool) -> None:
    extra = tmp_path / "extra"
    soc_dir = _soc(extra, "acme100")
    roots = [extra, extra / ".." / "extra"]
    packages: list[Path] = []
    if via_package:
        (extra / "dxrt-package.yaml").write_text("layout:\n  targets: .\n", encoding="utf-8")
        packages, roots = [extra], [extra]
    variables = resolve_build_configuration(
        "board/acme100/core0",
        "posix",
        _framework(tmp_path),
        explicit_package_roots=packages,
        environment_package_roots=[],
        package_registry_path=tmp_path / "absent-registry.json",
        extra_target_roots=roots,
    ).as_cmake_vars()
    assert Path(variables["DXRT_SOC_DIR"]) == soc_dir.resolve()


def test_cli_accepts_extra_target_roots(tmp_path: Path) -> None:
    extra = tmp_path / "extra"
    soc_dir = _soc(extra, "acme100")
    framework = _framework(tmp_path)
    out = tmp_path / "out" / "build.json"
    main(
        [
            "--target",
            "board/acme100/core0",
            "--platform",
            "posix",
            "--framework-root",
            str(framework),
            "--environment-package-roots",
            "--installed-package-roots",
            "--extra-target-roots",
            str(extra),
            "--out",
            str(out),
        ]
    )
    assert str(soc_dir.resolve()) in json.dumps(json.loads(out.read_text(encoding="utf-8")))
