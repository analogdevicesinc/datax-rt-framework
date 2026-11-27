# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for chain CLI framework example name collisions."""

from __future__ import annotations

from pathlib import Path

import pytest
from typer.testing import CliRunner

from datax_rt import settings as settings_module
from datax_rt.cli import app

runner = CliRunner()
_REAL_ROOT = Path(__file__).resolve().parents[2]

_CHAIN = """\
version: "1.0"
name: {name}
platform: posix
targets:
  - id: t1
    target: {target}
    role: parent
chains:
  - id: c1
    target: t1
    nodes:
      - id: gain
"""


def _configure(monkeypatch: pytest.MonkeyPatch, root: Path, workspace: Path | None) -> None:
    for var in ("DXRT_EXTRA_TARGETS", "DXRT_EXTRA_MODULES", "DATAX_RT_FRAMEWORK_WORKSPACE"):
        monkeypatch.delenv(var, raising=False)
    monkeypatch.setenv("DATAX_RT_FRAMEWORK_ROOT", str(root))
    if workspace is not None:
        monkeypatch.setenv("DATAX_RT_FRAMEWORK_WORKSPACE", str(workspace))
    monkeypatch.setattr(settings_module, "_settings", None)


@pytest.fixture()
def framework(monkeypatch: pytest.MonkeyPatch, tmp_path: Path) -> tuple[Path, Path]:
    """Hermetic framework root with one example and the real ``lib``, plus a workspace."""
    root = tmp_path / "fw"
    (root / "examples" / "host_posix").mkdir(parents=True)
    (root / "lib").symlink_to(_REAL_ROOT / "lib")  # component registry for generate
    workspace = tmp_path / "ws"
    workspace.mkdir()
    _configure(monkeypatch, root, workspace)
    yield root, workspace
    monkeypatch.setattr(settings_module, "_settings", None)


def _write_chain(tmp_path: Path, name: str) -> Path:
    path = tmp_path / "chain.yaml"
    path.write_text(_CHAIN.format(name=name, target="host"))
    return path


@pytest.mark.parametrize("name", ["host_posix", "host-posix"])
def test_init_collision_fails(framework: tuple[Path, Path], name: str) -> None:
    _, workspace = framework
    result = runner.invoke(app, ["chain", "init", "--app-name", name])
    assert result.exit_code == 1
    assert "collides with framework example examples/host_posix" in result.output
    assert not (workspace / "apps" / name).exists()


def test_generate_collision_in_apps_dir_fails(framework: tuple[Path, Path], tmp_path: Path) -> None:
    _, workspace = framework
    chain = _write_chain(tmp_path, "host_posix")
    result = runner.invoke(app, ["chain", "generate", str(chain)])
    assert result.exit_code == 1
    assert "error: name 'host_posix' collides with framework example" in result.output
    assert not (workspace / "apps" / "host_posix").exists()


@pytest.mark.usefixtures("framework")
def test_generate_collision_custom_output_only_warns(tmp_path: Path) -> None:
    chain = _write_chain(tmp_path, "host_posix")
    out = tmp_path / "out"
    result = runner.invoke(app, ["chain", "generate", str(chain), "-o", str(out)])
    assert result.exit_code == 0, result.output
    assert "warning: name 'host_posix' matches framework example" in result.output
    assert "its make targets would override the example's" in result.output
    assert "error: name" not in result.output
    assert (out / "host_posix" / "cim.mk").is_file()
