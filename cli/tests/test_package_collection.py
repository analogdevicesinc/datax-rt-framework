# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Regression tests for optional package collection in framework checkouts."""

import shutil
import subprocess
import sys
from pathlib import Path

import pytest

_CLI = Path(__file__).resolve().parents[1]


@pytest.mark.parametrize("with_packages", [False, True])
@pytest.mark.parametrize("selection", [None, "tests", "tests/test_sample.py::test_public"])
def test_collection_and_settings_isolation(
    tmp_path: Path, *, with_packages: bool, selection: str | None
) -> None:
    cli = tmp_path / "cli"
    tests = cli / "tests"
    tests.mkdir(parents=True)
    shutil.copyfile(_CLI / "conftest.py", cli / "conftest.py")
    (cli / "pytest.ini").write_text(
        "[pytest]\ntestpaths = tests\naddopts = --import-mode=importlib\n"
    )
    (tests / "test_sample.py").write_text(
        "import datax_rt.settings\n"
        "def test_public():\n"
        "    assert datax_rt.settings._settings is None\n"
        "    datax_rt.settings._settings = object()\n"
    )
    if with_packages:
        # Matching module names ensure importlib collection works outside cli/.
        for package in ("sample", "another"):
            external = tmp_path / "packages" / package / "tests" / "python"
            external.mkdir(parents=True)
            (external / "fixture.txt").write_text(package)
            (external / "test_sample.py").write_text(
                "from pathlib import Path\n"
                "import datax_rt.settings\n"
                "def test_external():\n"
                "    assert datax_rt.settings._settings is None\n"
                f"    assert Path(__file__).with_name('fixture.txt').read_text() == {package!r}\n"
                "    datax_rt.settings._settings = object()\n"
            )
    command = [sys.executable, "-m", "pytest", "-q", "--basetemp", str(tmp_path / "run")]
    if selection is not None:
        command.append(selection)
    result = subprocess.run(command, cwd=cli, capture_output=True, text=True, check=False)  # noqa: S603
    assert result.returncode == 0, result.stdout + result.stderr
    expected = 3 if with_packages and selection is None else 1
    assert f"{expected} passed" in result.stdout
