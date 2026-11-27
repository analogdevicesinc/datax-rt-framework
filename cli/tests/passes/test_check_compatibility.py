# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for check_compatibility pass — module platform/arch constraint enforcement."""

from __future__ import annotations

from pathlib import Path
from unittest.mock import patch

import pytest

from datax_rt.chain._types import ChainValidationError
from datax_rt.chain.check_compatibility import check_compatibility
from datax_rt.component.registry import ComponentRegistry
from datax_rt.core.models import CMakeModuleRegistration
from datax_rt.schemas.v1.chain import SignalChainModel
from datax_rt.schemas.v1.component.model import ComponentModel

_BUILD_NDSP = {
    "class-name": "NdspFFTNode",
    "header": "fft_ndsp_node.hpp",
    "cmake-module": "fft_ndsp",
}
_BUILD_GENERIC = {"class-name": "GainNode", "header": "gain_node.hpp", "cmake-module": "gain"}


def _component_ndsp() -> ComponentModel:
    return ComponentModel.model_validate(
        {
            "version": "1.0",
            "id": "fft-ndsp",
            "dataflow": {"input": ["float"], "output": ["float"]},
            "build": _BUILD_NDSP,
        }
    )


def _component_generic() -> ComponentModel:
    return ComponentModel.model_validate(
        {
            "version": "1.0",
            "id": "gain",
            "dataflow": {"input": ["float"], "output": ["float"]},
            "build": _BUILD_GENERIC,
        }
    )


def _registry() -> ComponentRegistry:
    reg = ComponentRegistry()
    reg.register(_component_ndsp())
    reg.register(_component_generic())
    return reg


def _soc_dir(tmp_path: Path, arch: str = "xtensa") -> Path:
    """Create a minimal soc directory with soc.yaml and a ``myboard`` board."""
    soc_path = tmp_path / "target" / "mysoc"
    (soc_path / "myboard").mkdir(parents=True)
    (soc_path / "soc.yaml").write_text(f"subsystems:\n  dsp:\n    arch: {arch}\n")
    (soc_path / "myboard" / "board.yaml").write_text("subsystems: [dsp]\n")
    return tmp_path / "target"


def _chain_model(platform: str = "zephyr", target: str = "myboard/mysoc/dsp") -> SignalChainModel:
    return SignalChainModel.model_validate(
        {
            "version": "1.0",
            "name": "test-chain",
            "platform": platform,
            "targets": [{"id": "t1", "target": target, "role": "parent"}],
            "chains": [
                {
                    "id": "c1",
                    "target": "t1",
                    "nodes": [{"id": "fft-ndsp"}],
                }
            ],
        }
    )


def _chain_model_generic(
    platform: str = "posix", target: str = "myboard/mysoc/dsp"
) -> SignalChainModel:
    return SignalChainModel.model_validate(
        {
            "version": "1.0",
            "name": "test-chain",
            "platform": platform,
            "targets": [{"id": "t1", "target": target, "role": "parent"}],
            "chains": [
                {
                    "id": "c1",
                    "target": "t1",
                    "nodes": [{"id": "gain"}],
                }
            ],
        }
    )


_MODULE_REGS = [
    CMakeModuleRegistration(
        name="fft_ndsp",
        cmake_path=Path("/fake/CMakeLists.txt"),
        requires_platform=("zephyr",),
        compatibility_arch=("xtensa",),
    ),
    CMakeModuleRegistration(
        name="gain",
        cmake_path=Path("/fake/CMakeLists.txt"),
    ),
]


@pytest.fixture
def _mock_settings(tmp_path: Path):
    targets_dir = _soc_dir(tmp_path, arch="xtensa")

    class FakeSettings:
        DATAX_RT_FRAMEWORK_ROOT = tmp_path
        DXRT_EXTRA_MODULES = None
        framework_targets_dir = targets_dir
        framework_modules_dir = None
        framework_package_modules_dirs = ()
        target_descriptor_roots = (targets_dir,)

    with patch("datax_rt.settings.get_settings", return_value=FakeSettings()):
        yield


@pytest.fixture
def _mock_settings_posix(tmp_path: Path):
    targets_dir = _soc_dir(tmp_path, arch="x86_64")

    class FakeSettings:
        DATAX_RT_FRAMEWORK_ROOT = tmp_path
        DXRT_EXTRA_MODULES = None
        framework_targets_dir = targets_dir
        framework_modules_dir = None
        framework_package_modules_dirs = ()
        target_descriptor_roots = (targets_dir,)

    with patch("datax_rt.settings.get_settings", return_value=FakeSettings()):
        yield


@pytest.fixture
def _mock_module_registry():
    with patch(
        "datax_rt.chain.check_compatibility._resolve_module_registry",
        return_value={reg.name: reg for reg in _MODULE_REGS},
    ):
        yield


class TestCheckCompatibilityModuleConstraints:
    """Module-level REQUIRES_PLATFORM and COMPATIBILITY_ARCH checks."""

    @pytest.mark.usefixtures("_mock_settings", "_mock_module_registry")
    def test_valid_ndsp_on_xtensa_zephyr(self) -> None:
        model = _chain_model(platform="zephyr", target="myboard/mysoc/dsp")
        result = check_compatibility(model, registry=_registry())
        assert result is model

    @pytest.mark.usefixtures("_mock_settings", "_mock_module_registry")
    def test_ndsp_wrong_platform_raises(self) -> None:
        model = _chain_model(platform="posix", target="myboard/mysoc/dsp")
        with pytest.raises(ChainValidationError) as exc_info:
            check_compatibility(model, registry=_registry())
        assert "requires platform" in exc_info.value.errors[0]
        assert "posix" in exc_info.value.errors[0]

    @pytest.mark.usefixtures("_mock_settings_posix", "_mock_module_registry")
    def test_ndsp_wrong_arch_raises(self) -> None:
        model = _chain_model(platform="zephyr", target="myboard/mysoc/dsp")
        with pytest.raises(ChainValidationError) as exc_info:
            check_compatibility(model, registry=_registry())
        assert "requires arch" in exc_info.value.errors[0]
        assert "x86_64" in exc_info.value.errors[0]

    @pytest.mark.usefixtures("_mock_settings_posix", "_mock_module_registry")
    def test_generic_module_no_constraints_passes(self) -> None:
        model = _chain_model_generic(platform="posix", target="myboard/mysoc/dsp")
        result = check_compatibility(model, registry=_registry())
        assert result is model

    @pytest.mark.usefixtures("_mock_module_registry")
    def test_ndsp_wrong_platform_unresolvable_target_raises(self, tmp_path: Path) -> None:
        """REQUIRES_PLATFORM fires even when target can't be resolved (e.g. 'host')."""

        class FakeSettings:
            DATAX_RT_FRAMEWORK_ROOT = tmp_path
            DXRT_EXTRA_MODULES = None
            framework_targets_dir = None
            framework_modules_dir = None
            framework_package_modules_dirs = ()
            target_descriptor_roots = ()

        with patch("datax_rt.settings.get_settings", return_value=FakeSettings()):
            model = _chain_model(platform="posix", target="host")
            with pytest.raises(ChainValidationError) as exc_info:
                check_compatibility(model, registry=_registry())
            assert "requires platform" in exc_info.value.errors[0]
            assert "posix" in exc_info.value.errors[0]


def test_resolve_target_full_forwards_framework_target_root(tmp_path: Path) -> None:
    from datax_rt.chain.check_compatibility import _resolve_target_full

    with (
        patch("datax_rt.chain.check_compatibility.resolve_target"),
        patch("datax_rt.chain.check_compatibility.validate_board"),
        patch("datax_rt.chain.check_compatibility.resolve_compatibility") as resolve,
    ):
        _resolve_target_full("a/b/c", [tmp_path], tmp_path / "fw")
    assert resolve.call_args.kwargs["framework_target_root"] == tmp_path / "fw"


def _board_settings(target_root: Path) -> object:
    class FakeSettings:
        DATAX_RT_FRAMEWORK_ROOT = target_root.parent
        DXRT_EXTRA_MODULES = None
        framework_targets_dir = None
        framework_modules_dir = None
        framework_package_modules_dirs = ()
        target_descriptor_roots = (target_root,)
        module_roots = ()

    return FakeSettings()


def _board_soc(tmp_path: Path, board_yaml: str | None) -> Path:
    """A SoC ``mysoc`` with a ``dsp`` subsystem and a ``myboard`` directory."""
    root = tmp_path / "target"
    soc = root / "mysoc"
    (soc / "myboard").mkdir(parents=True)
    (soc / "soc.yaml").write_text(
        "family: test\nsubsystems:\n  dsp:\n    arch: xtensa\n  cpu:\n    arch: arm\n"
    )
    if board_yaml is not None:
        (soc / "myboard" / "board.yaml").write_text(board_yaml)
    return root


@pytest.mark.parametrize(
    ("board_yaml", "message"),
    [
        (None, "Board 'myboard' is not declared"),
        ("subsystems: [cpu]\n", "does not support subsystem 'dsp'"),
    ],
)
def test_board_errors_are_reported_not_skipped(
    board_yaml: str | None, message: str, tmp_path: Path
) -> None:
    """A target whose board cannot be resolved fails validation instead of skipping its checks."""
    settings = _board_settings(_board_soc(tmp_path, board_yaml))
    with (
        patch("datax_rt.settings.get_settings", return_value=settings),
        pytest.raises(ChainValidationError) as exc_info,
    ):
        check_compatibility(_chain_model_generic(), registry=_registry())
    assert any(message in error for error in exc_info.value.errors)
    assert exc_info.value.errors[0].startswith("[target t1]")


def test_target_whose_soc_is_not_under_any_root_is_skipped(tmp_path: Path) -> None:
    """A SoC this run cannot see may come from a package; the build still checks it."""
    settings = _board_settings(_board_soc(tmp_path, "subsystems: [dsp]\n"))
    model = _chain_model_generic(target="myboard/othersoc/dsp")
    with patch("datax_rt.settings.get_settings", return_value=settings):
        assert check_compatibility(model, registry=_registry()) is model
