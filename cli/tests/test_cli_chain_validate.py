# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for the `datax-rt chain validate` CLI command."""

from __future__ import annotations

from collections.abc import Callable
from pathlib import Path

import pytest
from typer.testing import CliRunner

from datax_rt.cli import app, main
from datax_rt.cli import chain as chain_cli

runner = CliRunner()


def test_validate_uses_shared_loader(monkeypatch, tmp_path: Path) -> None:
    path = tmp_path / "signal_chain.yaml"
    path.write_text("version: '1.0'\n")

    called: dict[str, object] = {}

    def fake_load_validated_chain(
        chain: Path,
        *,
        error_label: str | None = None,
    ) -> tuple[object, object]:
        called["chain"] = chain
        called["error_label"] = error_label
        return object(), object()

    monkeypatch.setattr(chain_cli, "_load_validated_chain", fake_load_validated_chain)

    result = runner.invoke(app, ["chain", "validate", str(path)])

    assert result.exit_code == 0
    assert called == {"chain": path, "error_label": str(path)}
    assert f"OK   {path}" in result.output


def test_validate_and_generate_use_package_path_node_and_target(
    monkeypatch, tmp_path: Path, write_pkg_node: Callable[[Path], Path]
) -> None:
    pkg = tmp_path / "pkg"
    write_pkg_node(pkg / "modules")
    (pkg / "targets/pkgsoc").mkdir(parents=True)
    (pkg / "targets/pkgsoc/soc.yaml").write_text("subsystems:\n  dsp:\n    arch: xtensa\n")
    (pkg / "targets/pkgsoc/pkgboard").mkdir()
    (pkg / "targets/pkgsoc/pkgboard/board.yaml").write_text("subsystems: [dsp]\n")
    chain = tmp_path / "chain.yaml"
    chain.write_text(
        "version: '1.0'\nname: pkgchain\nplatform: zephyr\n"
        "targets:\n  - {id: t1, role: parent, target: pkgboard/pkgsoc/dsp}\n"
        "chains:\n  - id: c1\n    target: t1\n    nodes:\n      - {id: pkg-node}\n"
    )
    monkeypatch.setenv("DATAX_RT_PACKAGE_PATH", str(pkg))

    validated = runner.invoke(app, ["chain", "validate", str(chain)])
    assert validated.exit_code == 0, validated.output

    out = tmp_path / "out"
    generated = runner.invoke(app, ["chain", "generate", str(chain), "--output", str(out)])
    assert generated.exit_code == 0, generated.output
    assert (out / "pkgchain").is_dir()


def test_bad_package_path_entry_exits_cleanly(
    monkeypatch: pytest.MonkeyPatch, tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    bad = tmp_path / "plain"
    bad.mkdir()
    monkeypatch.setenv("DATAX_RT_PACKAGE_PATH", str(bad))
    monkeypatch.setattr("sys.argv", ["datax-rt", "component", "list"])
    with pytest.raises(SystemExit) as excinfo:
        main()
    assert excinfo.value.code == 1
    err = capsys.readouterr().err
    assert "Error:" in err
    assert "not a package root" in err
