# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Conventional package layouts and optional manifest discovery."""

import json
import logging
import os
import shutil
import subprocess
from collections.abc import Callable
from pathlib import Path

import pytest

from datax_rt.component.loader import load_registry
from datax_rt.core.build_resolution import resolve_build_configuration
from datax_rt.core.packages import (
    DiscoveryInputs,
    PackageError,
    RegistryLocations,
    discover_packages,
    load_package,
)
from datax_rt.settings import DXRTSettings

_REPO = Path(__file__).resolve().parents[2]


def _conventional(root: Path, kind: str) -> Path:
    root.mkdir(parents=True)
    if kind == "targets":
        target = root / "targets/chip"
        target.mkdir(parents=True)
        (target / "soc.yaml").write_text("subsystems: {}\n")
    else:
        modules = root / "modules"
        modules.mkdir()
        (modules / "probe.hpp").write_text("#pragma once\n")
        (modules / "CMakeLists.txt").write_text(
            "register_module(NAME convention_probe HEADERS ${CMAKE_CURRENT_SOURCE_DIR}/probe.hpp)\n"
        )
    return root


@pytest.mark.parametrize("kind", ["targets", "modules"])
@pytest.mark.parametrize("source", ["framework", "workspace", "explicit", "environment"])
def test_conventional_discovery(tmp_path: Path, kind: str, source: str) -> None:
    root = _conventional(tmp_path / "packages/sample", kind)
    inputs = DiscoveryInputs(include_persistent=False)
    locations = RegistryLocations()
    if source == "workspace":
        inputs = DiscoveryInputs(workspace_root=tmp_path, include_persistent=False)
    elif source == "framework":
        inputs = DiscoveryInputs(installed_package_parents=(root.parent,), include_persistent=False)
    elif source == "explicit":
        inputs = DiscoveryInputs(explicit_package_roots=(root,), include_persistent=False)
    else:
        locations = RegistryLocations(environment_package_roots=(root,))
    packages = discover_packages(inputs, locations=locations)
    assert [package.name for package in packages] == ["sample"]


def test_default_modules_never_uses_root_cmake(tmp_path: Path) -> None:
    root = _conventional(tmp_path / "sample", "modules")
    (root / "CMakeLists.txt").write_text('message(FATAL_ERROR "Wrong module entry point")\n')
    assert load_package(root).modules_dir == root / "modules"
    (root / "modules/CMakeLists.txt").unlink()
    assert load_package(root).modules_dir is None
    (root / "dxrt-package.yaml").write_text("layout:\n  modules: .\n")
    assert load_package(root).modules_dir == root


@pytest.mark.parametrize("source", ["workspace", "installed"])
def test_nonpackages_are_ignored(tmp_path: Path, source: str) -> None:
    parent = tmp_path / "packages"
    for name in ("empty", "cmake-only", "docs-only", "bad-marker"):
        (parent / name).mkdir(parents=True)
    (parent / "cmake-only/CMakeLists.txt").write_text("project(unrelated)\n")
    (parent / "docs-only/README.md").write_text("# Docs\n")
    (parent / "bad-marker/targets").write_text("not a directory\n")
    inputs = (
        DiscoveryInputs(workspace_root=tmp_path, include_persistent=False)
        if source == "workspace"
        else DiscoveryInputs(installed_package_parents=(parent,), include_persistent=False)
    )
    assert discover_packages(inputs, locations=RegistryLocations()) == ()
    for root in parent.iterdir():
        with pytest.raises(PackageError, match="not a package root"):
            discover_packages(
                DiscoveryInputs(explicit_package_roots=(root,), include_persistent=False),
                locations=RegistryLocations(),
            )


def test_manifest_overrides_and_errors(tmp_path: Path) -> None:
    root = _conventional(tmp_path / "sample", "modules")
    custom = root / "custom"
    custom.mkdir()
    (custom / "CMakeLists.txt").write_text("# Explicit module entry point\n")
    manifest = root / "dxrt-package.yaml"
    manifest.write_text("layout:\n  modules: custom\nprovides:\n  targets: [override]\n")
    package = load_package(root)
    assert package.modules_dir == custom
    assert package.targets == ("override",)
    manifest.write_text("layout:\n  modules: ../outside\n")
    with pytest.raises(PackageError, match="beneath"):
        load_package(root)
    manifest.write_text("name: []\n")
    with pytest.raises(PackageError, match="invalid name"):
        load_package(root)


def test_precedence_and_duplicate_names(tmp_path: Path) -> None:
    local = _conventional(tmp_path / "packages/sample", "modules")
    external = _conventional(tmp_path / "external/sample", "modules")
    inputs = DiscoveryInputs(
        workspace_root=tmp_path,
        installed_package_parents=(local.parent,),
        include_persistent=False,
    )
    packages = discover_packages(
        inputs, locations=RegistryLocations(environment_package_roots=(external,))
    )
    assert [package.root for package in packages] == [external]
    with pytest.raises(PackageError, match="sample"):
        discover_packages(
            DiscoveryInputs(explicit_package_roots=(local, external), include_persistent=False),
            locations=RegistryLocations(),
        )


def test_conventional_module_is_actually_registered(tmp_path: Path) -> None:
    root = _conventional(tmp_path / "framework/packages/sample", "modules")
    framework = root.parents[1]
    host_target = framework / "lib/target/x86_64"
    host_target.mkdir(parents=True)
    (host_target / "soc.yaml").write_text(
        "family: host\nsubsystems:\n  x86_64:\n    arch: x86_64\n"
    )
    registry = tmp_path / "registry.json"
    resolve_build_configuration(
        "host/x86_64",
        "posix",
        framework,
        environment_package_roots=[],
        package_registry_path=tmp_path / "absent-registry.json",
        selected_package_ids=["sample"],
        registry_output=registry,
    )
    record = json.loads(registry.read_text())["packages"][0]
    modules = record["integrations"]["modules"]
    assert modules == [str(root / "modules")]
    source = tmp_path / "probe"
    source.mkdir()
    (source / "CMakeLists.txt").write_text(
        "cmake_minimum_required(VERSION 3.31)\n"
        "project(probe LANGUAGES NONE)\n"
        "set(DXRT_PLATFORM posix)\n"
        f'include("{_REPO.as_posix()}/cmake/modules/utils.cmake")\n'
        f'add_subdirectory("{modules[0]}" modules)\n'
        "if(NOT TARGET dxrt::convention_probe)\n"
        '  message(FATAL_ERROR "Conventional module was not registered")\n'
        "endif()\n"
    )
    result = subprocess.run(  # noqa: S603
        [shutil.which("cmake"), "-S", str(source), "-B", str(tmp_path / "build")],
        capture_output=True,
        text=True,
        check=False,
    )
    assert result.returncode == 0, result.stdout + result.stderr


def _env_settings(
    monkeypatch: pytest.MonkeyPatch, *roots: Path, extra: Path | None = None
) -> DXRTSettings:
    monkeypatch.setenv("DATAX_RT_PACKAGE_PATH", os.pathsep.join(str(r) for r in roots))
    return DXRTSettings(DATAX_RT_FRAMEWORK_ROOT=None, DXRT_EXTRA_MODULES=[extra] if extra else None)


def test_settings_include_environment_package_dirs(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    root = _conventional(tmp_path / "pkg", "modules")
    (root / "targets/chip").mkdir(parents=True)
    (root / "targets/chip/soc.yaml").write_text("subsystems: {}\n")
    settings = _env_settings(monkeypatch, root)
    assert settings.module_descriptor_paths == [root / "modules", root / "targets"]
    assert settings.target_descriptor_roots == [root / "targets"]


@pytest.mark.parametrize(("node_dir", "expected"), [(".", ["."]), ("targets", [".", "targets"])])
def test_layout_modules_dot_registers_node_once(
    tmp_path: Path,
    monkeypatch: pytest.MonkeyPatch,
    caplog: pytest.LogCaptureFixture,
    write_pkg_node: Callable[[Path], Path],
    node_dir: str,
    expected: list[str],
) -> None:
    root = tmp_path / "pkg"
    write_pkg_node(root / node_dir)
    (root / "CMakeLists.txt").write_text("# root\n")
    (root / "dxrt-package.yaml").write_text("layout:\n  modules: .\n")
    settings = _env_settings(monkeypatch, root)
    assert settings.module_descriptor_paths == [root / e for e in expected]
    monkeypatch.setattr("datax_rt.settings._settings", settings)
    assert [c.id for c in load_registry() if c.id == "pkg-node"] == ["pkg-node"]
    assert not [r for r in caplog.records if r.levelno >= logging.WARNING]


def test_settings_order_and_dedupe(tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> None:
    fw = tmp_path / "fw"
    (fw / "lib/modules").mkdir(parents=True)
    pkg = _conventional(tmp_path / "pkg", "modules")
    extra = tmp_path / "extra"
    extra.mkdir()
    link = tmp_path / "link"
    link.symlink_to(pkg / "modules")
    monkeypatch.setenv("DATAX_RT_PACKAGE_PATH", str(pkg))
    settings = DXRTSettings(DATAX_RT_FRAMEWORK_ROOT=fw, DXRT_EXTRA_MODULES=[extra, link])
    assert settings.module_descriptor_paths == [
        fw / "lib/modules",
        fw / "lib/target",
        pkg / "modules",
        extra,
    ]
    assert settings.module_roots == [fw / "lib/modules", pkg / "modules", extra]


def test_settings_non_package_on_path_raises(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    bad = tmp_path / "plain"
    bad.mkdir()
    with pytest.raises(PackageError):
        _ = _env_settings(monkeypatch, bad).module_descriptor_paths
