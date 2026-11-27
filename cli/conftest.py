# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Include optional framework package tests in default CLI test runs."""

from collections.abc import Callable
from pathlib import Path

import pytest

import datax_rt.settings

_ISOLATED_ENV = (
    "DATAX_RT_PACKAGE_PATH",
    "DATAX_RT_FRAMEWORK_ROOT",
    "DXRT_EXTRA_MODULES",
    "DXRT_EXTRA_TARGETS",
)


class _SettingsIsolation:
    @pytest.fixture(autouse=True)
    def reset_settings_cache(self, monkeypatch: pytest.MonkeyPatch) -> None:
        """Isolate settings for CLI and externally collected package tests."""
        for name in _ISOLATED_ENV:
            monkeypatch.delenv(name, raising=False)
        datax_rt.settings._settings = None  # noqa: SLF001


@pytest.fixture
def write_pkg_node() -> Callable[[Path], Path]:
    """Return a helper writing a ``pkg-node`` module (with CMakeLists) into a directory."""

    def write(modules: Path) -> Path:
        modules.mkdir(parents=True, exist_ok=True)
        (modules / "CMakeLists.txt").write_text("# modules\n")
        descriptor = modules / "pkg_node.yaml"
        descriptor.write_text(
            'version: "1.0"\nid: pkg-node\ntype: node\ndataflow:\n  output: [float]\n'
            "build:\n  class-name: PkgNode\n  header: pkg_node.hpp\n"
        )
        return descriptor

    return write


def pytest_configure(config: pytest.Config) -> None:
    """Register fixtures globally, including tests outside this directory."""
    config.pluginmanager.register(_SettingsIsolation(), "settings-isolation")


def pytest_sessionstart(session: pytest.Session) -> None:
    """Extend default collection without changing explicit test selections."""
    config = session.config
    if config.args_source is pytest.Config.ArgsSource.ARGS:
        return
    packages = Path(__file__).resolve().parent.parent / "packages"
    config.args.extend(
        str(path) for path in sorted(packages.glob("*/tests/python")) if path.is_dir()
    )
