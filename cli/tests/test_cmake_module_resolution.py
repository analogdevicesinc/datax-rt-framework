# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

from __future__ import annotations

from pathlib import Path

from datax_rt.core.cmake_module_resolution import resolve_cmake_modules


def test_resolve_cmake_modules_collects_named_and_positional_registrations(tmp_path: Path) -> None:
    module_a = tmp_path / "module_a"
    module_a.mkdir()
    (module_a / "CMakeLists.txt").write_text(
        """
        register_module(NAME alpha SOURCES alpha.c)
        register_module(beta SOURCES beta.c)
        """.strip()
    )

    module_b = tmp_path / "module_b"
    module_b.mkdir()
    (module_b / "CMakeLists.txt").write_text(
        """
        register_module(
            NAME gamma
            SOURCES gamma.c
        )
        """.strip()
    )

    registrations = resolve_cmake_modules([module_a, module_b])

    assert [registration.name for registration in registrations] == ["alpha", "beta", "gamma"]
    assert registrations[0].cmake_path == module_a / "CMakeLists.txt"
    assert registrations[2].cmake_path == module_b / "CMakeLists.txt"


def test_resolve_cmake_modules_extracts_requires_platform(tmp_path: Path) -> None:
    mod = tmp_path / "modules"
    mod.mkdir()
    (mod / "CMakeLists.txt").write_text(
        """
register_module(
    NAME fft_ndsp
    SOURCES fft.c
    REQUIRES_PLATFORM zephyr
    COMPATIBILITY_ARCH xtensa
)
register_module(
    NAME gain
    SOURCES gain.c
)
register_module(
    NAME uart
    SOURCES uart.c
    REQUIRES_PLATFORM bm zephyr
)
        """.strip()
    )

    registrations = resolve_cmake_modules([mod])

    assert registrations[0].name == "fft_ndsp"
    assert registrations[0].requires_platform == ("zephyr",)
    assert registrations[0].compatibility_arch == ("xtensa",)

    assert registrations[1].name == "gain"
    assert registrations[1].requires_platform == ()
    assert registrations[1].compatibility_arch == ()

    assert registrations[2].name == "uart"
    assert registrations[2].requires_platform == ("bm", "zephyr")
