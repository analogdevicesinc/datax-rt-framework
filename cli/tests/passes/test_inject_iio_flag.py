# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for the resolve_iio_config pass."""

from __future__ import annotations

import pytest

from datax_rt.chain.passes import resolve_iio_config
from datax_rt.component.registry import ComponentRegistry
from datax_rt.schemas.v1.chain import IioModel, SignalChainModel
from datax_rt.schemas.v1.component.model import ComponentModel


def _make_component(
    component_id: str,
    cmake_module: str | None = None,
    parameters: dict | None = None,
) -> ComponentModel:
    build: dict = {
        "class-name": f"{component_id.capitalize()}Node",
        "header": f"{component_id}.hpp",
    }
    if cmake_module is not None:
        build["cmake-module"] = cmake_module
    data: dict = {"version": "1.0", "id": component_id, "build": build}
    if parameters is not None:
        data["parameters"] = parameters
    return ComponentModel.model_validate(data)


@pytest.fixture()
def registry_with_iio() -> ComponentRegistry:
    registry = ComponentRegistry()
    registry.register(_make_component("source"))
    registry.register(
        _make_component(
            "iio-sink",
            cmake_module="iio",
            parameters={
                "definitions": [
                    {"id": "tap-buffer-size", "type": "uint", "default": 1024},
                ]
            },
        )
    )
    registry.register(_make_component("gain"))
    return registry


_CHAIN_WITH_IIO_NODE = {
    "version": "1.0",
    "name": "demo",
    "platform": "zephyr",
    "targets": [{"id": "mcu", "role": "parent", "target": "test_board/test_soc/mcu"}],
    "chains": [
        {
            "id": "main",
            "target": "mcu",
            "nodes": [
                {"id": "source", "target": "mcu"},
                {"id": "iio-sink", "target": "mcu"},
            ],
        }
    ],
}

_CHAIN_WITHOUT_IIO = {
    "version": "1.0",
    "name": "demo",
    "platform": "zephyr",
    "targets": [{"id": "mcu", "role": "parent", "target": "test_board/test_soc/mcu"}],
    "chains": [
        {
            "id": "main",
            "target": "mcu",
            "nodes": [
                {"id": "source", "target": "mcu"},
                {"id": "gain", "target": "mcu"},
            ],
        }
    ],
}

_CHAIN_WITH_EXPLICIT_IIO_ON_TARGET = {
    "version": "1.0",
    "name": "demo",
    "platform": "zephyr",
    "targets": [{"id": "mcu", "role": "parent", "target": "test_board/test_soc/mcu", "iio": True}],
    "chains": [
        {
            "id": "main",
            "target": "mcu",
            "nodes": [
                {"id": "source", "target": "mcu"},
                {"id": "gain", "target": "mcu"},
            ],
        }
    ],
}


class TestResolveIioConfig:
    def test_detects_and_resolves_iio_from_node(self, registry_with_iio: ComponentRegistry) -> None:
        model = SignalChainModel.model_validate(_CHAIN_WITH_IIO_NODE)
        result = resolve_iio_config(model, registry=registry_with_iio)

        iio = result.targets[0].iio
        assert iio is not None
        assert isinstance(iio, IioModel)
        assert iio.sink_class_name == "Iio-sinkNode"
        assert iio.sink_header == "iio-sink.hpp"
        assert iio.sink_cmake_module == "iio"
        assert iio.parameters == {"tap-buffer-size": 1024}

    def test_skips_targets_without_iio_nodes(self, registry_with_iio: ComponentRegistry) -> None:
        model = SignalChainModel.model_validate(_CHAIN_WITHOUT_IIO)
        result = resolve_iio_config(model, registry=registry_with_iio)

        assert result.targets[0].iio is None
        assert result is model

    def test_resolves_explicit_iio_on_target(self, registry_with_iio: ComponentRegistry) -> None:
        model = SignalChainModel.model_validate(_CHAIN_WITH_EXPLICIT_IIO_ON_TARGET)
        result = resolve_iio_config(model, registry=registry_with_iio)

        iio = result.targets[0].iio
        assert iio is not None
        assert iio.sink_class_name == "Iio-sinkNode"
        assert iio.sink_header == "iio-sink.hpp"

    def test_does_not_overwrite_already_resolved(
        self, registry_with_iio: ComponentRegistry
    ) -> None:
        iio_with_custom = IioModel(sink_class_name="CustomSink")
        model = SignalChainModel.model_validate(_CHAIN_WITH_EXPLICIT_IIO_ON_TARGET)
        model = model.model_copy(
            update={"targets": [model.targets[0].model_copy(update={"iio": iio_with_custom})]}
        )
        result = resolve_iio_config(model, registry=registry_with_iio)

        assert result.targets[0].iio.sink_class_name == "CustomSink"
        assert result is model
