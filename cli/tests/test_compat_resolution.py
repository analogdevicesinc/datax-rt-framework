# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

from __future__ import annotations

from pathlib import Path

import pytest

from datax_rt.core.compatibility_resolution import resolve_compatibility
from datax_rt.core.models import DXRTTarget


def _target(soc_dir: Path, subsystem: str = "mcu") -> DXRTTarget:
    target = f"board/{soc_dir.name}/{subsystem}"
    return DXRTTarget(
        target=target,
        arch="arm",
        family="family",
        soc_dir=str(soc_dir),
        board_dir=str(soc_dir / "board"),
    )


def test_soc_excluded_replaces_family_and_keeps_subsystem_exclusions(
    tmp_path: Path,
) -> None:
    family_dir = tmp_path / "family"
    soc_dir = family_dir / "soc"
    soc_dir.mkdir(parents=True)

    (family_dir / "compatibility.yaml").write_text(
        "family: family\n"
        "excluded:\n"
        "  - family_only\n"
        "restricted:\n"
        "  family_component:\n"
        "    - soc/mcu\n"
    )
    (soc_dir / "soc.yaml").write_text(
        "family: family\nsubsystems:\n  mcu:\n    excluded:\n      - soc_yaml_only\n"
    )
    (soc_dir / "compatibility.yaml").write_text(
        "excluded:\n  - soc_only\nsubsystems:\n  mcu:\n    excluded:\n      - subsystem_only\n"
    )

    rules = resolve_compatibility(_target(soc_dir))

    assert rules.excluded == ["soc_only", "soc_yaml_only", "subsystem_only"]


def test_soc_restricted_overrides_only_present_components(tmp_path: Path) -> None:
    family_dir = tmp_path / "family"
    soc_dir = family_dir / "soc"
    soc_dir.mkdir(parents=True)

    (family_dir / "compatibility.yaml").write_text(
        "family: family\n"
        "restricted:\n"
        "  inherited_component:\n"
        "    - soc/mcu\n"
        "  overridden_component:\n"
        "    - soc/dsp\n"
    )
    (soc_dir / "soc.yaml").write_text("family: family\n")
    (soc_dir / "compatibility.yaml").write_text(
        "restricted:\n  overridden_component:\n    - soc/mcu\n"
    )

    rules = resolve_compatibility(_target(soc_dir))

    assert rules.restricted == {
        "inherited_component": ["soc/mcu"],
        "overridden_component": ["soc/mcu"],
    }


@pytest.mark.parametrize(
    "body", ["excluded:\n  - invalid-name\n", "restricted:\n  invalid-name:\n    - soc/mcu\n"]
)
def test_invalid_component_name_raises(tmp_path: Path, body: str) -> None:
    family_dir = tmp_path / "family"
    soc_dir = family_dir / "soc"
    soc_dir.mkdir(parents=True)

    (family_dir / "compatibility.yaml").write_text(f"family: family\n{body}")
    (soc_dir / "soc.yaml").write_text("family: family\n")

    with pytest.raises(ValueError, match="invalid component name"):
        resolve_compatibility(_target(soc_dir))


def _out_of_tree(tmp_path: Path, package_family: str | None = None) -> tuple[Path, Path]:
    """Return ``(framework_target_root, soc_dir)`` for an out-of-tree SoC of family ``fam``."""
    root = tmp_path / "framework" / "lib" / "target"
    (root / "fam").mkdir(parents=True)
    (root / "fam" / "compatibility.yaml").write_text(
        "excluded:\n  - fw_excluded\nrestricted:\n  keep:\n    - a/b\n  swap:\n    - a/c\n"
    )
    package_targets = tmp_path / "pkg" / "targets"
    soc_dir = package_targets / "soc"
    soc_dir.mkdir(parents=True)
    (soc_dir / "soc.yaml").write_text("family: fam\n")
    if package_family is not None:
        (package_targets / "compatibility.yaml").write_text(package_family)
    return root, soc_dir


def test_out_of_tree_soc_inherits_framework_family(tmp_path: Path) -> None:
    root, soc_dir = _out_of_tree(tmp_path)
    rules = resolve_compatibility(_target(soc_dir), framework_target_root=root)
    assert rules.excluded == ["fw_excluded"]
    assert rules.restricted == {"keep": ["a/b"], "swap": ["a/c"]}
    assert resolve_compatibility(_target(soc_dir)).excluded == []


@pytest.mark.parametrize(
    ("package_family", "excluded", "restricted"),
    [
        (
            "excluded:\n  - pkg\nrestricted:\n  swap:\n    - x/y\n",
            ["pkg"],
            {"keep": ["a/b"], "swap": ["x/y"]},
        ),
        (
            "restricted:\n  other:\n    - x/y\n",
            ["fw_excluded"],
            {"keep": ["a/b"], "swap": ["a/c"], "other": ["x/y"]},
        ),
        ("excluded: []\n", [], {"keep": ["a/b"], "swap": ["a/c"]}),
    ],
    ids=["replace", "absent-key-keeps", "opt-out"],
)
def test_package_family_layering(
    tmp_path: Path, package_family: str, excluded: list[str], restricted: dict[str, list[str]]
) -> None:
    root, soc_dir = _out_of_tree(tmp_path, package_family)
    rules = resolve_compatibility(_target(soc_dir), framework_target_root=root)
    assert rules.excluded == excluded
    assert rules.restricted == restricted


@pytest.mark.parametrize(
    ("soc_path", "soc_family", "family_dirs"),
    [
        ("family/soc", "family", ["family"]),
        ("A/soc", "B", ["B"]),
        ("fam/soc", "brand_new", []),
    ],
    ids=["plain", "family-differs-from-dir", "new-family"],
)
def test_in_tree_is_unchanged_by_framework_root(
    tmp_path: Path, soc_path: str, soc_family: str, family_dirs: list[str]
) -> None:
    root = tmp_path / "lib" / "target"
    soc_dir = root / soc_path
    soc_dir.mkdir(parents=True)
    for name in family_dirs:
        (root / name).mkdir(exist_ok=True)
        (root / name / "compatibility.yaml").write_text("excluded:\n  - fam_x\n")
    (soc_dir / "soc.yaml").write_text(f"family: {soc_family}\n")
    assert resolve_compatibility(
        _target(soc_dir), framework_target_root=root
    ) == resolve_compatibility(_target(soc_dir))


def test_build_resolution_applies_framework_family_exclusion(tmp_path: Path) -> None:
    from datax_rt.core import resolve_build_configuration

    framework = tmp_path / "framework"
    fam = framework / "lib" / "target" / "fam"
    fam.mkdir(parents=True)
    (fam / "compatibility.yaml").write_text("excluded:\n  - fw_excluded\n")
    package = tmp_path / "pkg"
    soc_dir = package / "targets" / "chip"
    (soc_dir / "acme").mkdir(parents=True)
    (soc_dir / "acme" / "board.yaml").write_text("subsystems: [core0]\n")
    (package / "dxrt-package.yaml").write_text("name: pkg\n")
    (soc_dir / "soc.yaml").write_text(
        "family: fam\nsubsystems:\n  core0:\n    arch: arm\n    toolchain:\n      zephyr: zephyr\n"
    )
    config = resolve_build_configuration(
        "acme/chip/core0",
        "zephyr",
        framework,
        explicit_package_roots=[package],
        environment_package_roots=[],
        package_registry_path=tmp_path / "absent.json",
    )
    assert "fw_excluded" in config.compat.excluded
