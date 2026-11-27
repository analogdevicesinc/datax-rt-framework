# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for codegen.generate — generate_chain."""

from __future__ import annotations

from pathlib import Path

import pytest

from datax_rt.chain.passes import resolve_external_paths
from datax_rt.codegen.generate import generate_chain
from datax_rt.component.registry import ComponentRegistry
from datax_rt.core.errors import InvalidSocDescriptorError
from datax_rt.schemas.v1.chain import SignalChainModel
from datax_rt.settings import DXRTSettings

_TWO_TARGET_CHAIN = {
    "version": "1.0",
    "name": "demo",
    "platform": "zephyr",
    "targets": [
        {"id": "mcu", "role": "parent", "target": "test_board/test_soc/mcu"},
        {"id": "dsp", "role": "child", "target": "test_board/test_soc/dsp"},
    ],
    "chains": [
        {
            "id": "main",
            "target": "mcu",
            "nodes": [
                {"id": "source", "target": "mcu"},
                {"id": "gain", "target": "dsp"},
                {"id": "fft", "target": "dsp"},
                {"id": "sink", "target": "mcu"},
            ],
        }
    ],
}

_POSIX_CHAIN = {
    "version": "1.0",
    "name": "posix-demo",
    "platform": "posix",
    "targets": [
        {"id": "host", "role": "parent", "target": "native_sim"},
    ],
    "chains": [
        {
            "id": "main",
            "target": "host",
            "nodes": [
                {"id": "source", "target": "host"},
                {"id": "sink", "target": "host"},
            ],
        }
    ],
}


_BUILD_MIN = {"class-name": "TestNode", "header": "test_node.hpp"}
_NODE_IDS = ["source", "gain", "fft", "sink"]

# An external node is configured entirely through its parameters map, like any
# other node: algorithm wiring (build + AlgorithmDescriptor) and tunable values.
_EXTERNAL_PARAMS = {
    "include": "gain_param/gain_param.h",
    "element-type": "real_T",
    "sources": ["gain_param/gain_param.c"],
    "headers": ["gain_param/gain_param.h"],
    "step": "gain_param_step",
    "initialize": "gain_param_initialize",
    "terminate": "gain_param_terminate",
    "input-symbol": "gain_param_In1",
    "output-symbol": "gain_param_Out1",
    # Param keys may use underscores so they can match C symbols verbatim.
    "algo-params": ["gain_val1", "gain_val2"],
    "gain_val1": 10.0,
    "gain_val2": 20.0,
}

_EXTERNAL_COMPONENT = {
    "version": "1.0",
    "id": "external",
    "build": {
        "class-name": "ExternalNode",
        "header": "external_node.hpp",
        "cmake-module": "external_node",
    },
}


def _external_chain(nodes: list[dict]) -> dict:
    return {
        "version": "1.0",
        "name": "extdemo",
        "platform": "posix",
        "targets": [{"id": "host", "role": "parent", "target": "native_sim"}],
        "chains": [{"id": "main", "target": "host", "nodes": nodes}],
    }


@pytest.fixture()
def chain_fixture() -> tuple[SignalChainModel, ComponentRegistry]:
    from datax_rt.component import load_registry
    from datax_rt.schemas.v1.component.model import ComponentModel

    model = SignalChainModel.model_validate(_TWO_TARGET_CHAIN)
    registry = load_registry()
    for node_id in _NODE_IDS:
        registry.register(
            ComponentModel.model_validate(
                {
                    "version": "1.0",
                    "id": node_id,
                    "build": {
                        "class-name": f"{node_id.capitalize()}Node",
                        "header": f"{node_id}_node.hpp",
                    },
                }
            )
        )
    return model, registry


@pytest.fixture()
def posix_fixture() -> tuple[SignalChainModel, ComponentRegistry]:
    from datax_rt.schemas.v1.component.model import ComponentModel

    model = SignalChainModel.model_validate(_POSIX_CHAIN)
    registry = ComponentRegistry()
    for node_id in ("source", "sink"):
        registry.register(
            ComponentModel.model_validate(
                {
                    "version": "1.0",
                    "id": node_id,
                    "build": {
                        "class-name": f"{node_id.capitalize()}Node",
                        "header": f"{node_id}_node.hpp",
                    },
                }
            )
        )
    return model, registry


@pytest.fixture()
def external_registry() -> ComponentRegistry:
    from datax_rt.schemas.v1.component.model import ComponentModel

    registry = ComponentRegistry()
    for node_id in ("source", "sink"):
        registry.register(
            ComponentModel.model_validate(
                {
                    "version": "1.0",
                    "id": node_id,
                    "build": {
                        "class-name": f"{node_id.capitalize()}Node",
                        "header": f"{node_id}_node.hpp",
                    },
                }
            )
        )
    registry.register(ComponentModel.model_validate(_EXTERNAL_COMPONENT))
    return registry


class TestExternalNode:
    """Codegen for an external node configured through its parameters map."""

    def _model(self, params: dict | None = None) -> SignalChainModel:
        return SignalChainModel.model_validate(
            _external_chain(
                [
                    {"id": "source", "target": "host"},
                    {
                        "id": "external",
                        "target": "host",
                        "parameters": params or dict(_EXTERNAL_PARAMS),
                    },
                    {"id": "sink", "target": "host"},
                ]
            )
        )

    def test_main_emits_descriptor_and_extern_c(
        self, external_registry: ComponentRegistry, tmp_path: Path
    ) -> None:
        generate_chain(self._model(), external_registry, tmp_path)

        main = (tmp_path / "extdemo" / "extdemo_host" / "src" / "main.cpp").read_text()
        # Algorithm header is included under extern "C".
        assert 'extern "C" {' in main
        assert '#include "gain_param/gain_param.h"' in main
        # Tunable params become an AlgorithmParameter[] bound by address.
        assert "AlgorithmParameter ext_NodeExternal_params[]" in main
        assert '{"gain_val1", &gain_val1}' in main
        # Descriptor wires up the entry points and IO base pointers.
        assert "AlgorithmDescriptor ext_NodeExternal_desc{" in main
        assert ".step = gain_param_step," in main
        assert ".ext_inputs = &gain_param_In1," in main
        assert ".element_size = sizeof(real_T)," in main
        assert ".in_block = 1," in main
        assert ".out_block = 1," in main
        assert ".num_params = 2," in main
        # NodeFactory registers ExternalNode<T> with the descriptor.
        assert '.add<ExternalNode<real_T>>(NodeExternal, "EXTERNAL", ext_NodeExternal_desc)' in main

    def test_block_sizes_reach_the_descriptor(
        self, external_registry: ComponentRegistry, tmp_path: Path
    ) -> None:
        params = dict(_EXTERNAL_PARAMS, **{"in-block": 256, "out-block": 128})
        generate_chain(self._model(params), external_registry, tmp_path)

        main = (tmp_path / "extdemo" / "extdemo_host" / "src" / "main.cpp").read_text()
        assert ".in_block = 256," in main
        assert ".out_block = 128," in main

    def test_zero_block_size_is_not_replaced(
        self, external_registry: ComponentRegistry, tmp_path: Path
    ) -> None:
        # ExternalNode::configure rejects 0, so it must reach the descriptor as 0.
        params = dict(_EXTERNAL_PARAMS, **{"in-block": 0, "out-block": 0})
        generate_chain(self._model(params), external_registry, tmp_path)

        main = (tmp_path / "extdemo" / "extdemo_host" / "src" / "main.cpp").read_text()
        assert ".in_block = 0," in main
        assert ".out_block = 0," in main

    def test_tunable_values_flow_as_parameter_values(
        self, external_registry: ComponentRegistry, tmp_path: Path
    ) -> None:
        generate_chain(self._model(), external_registry, tmp_path)

        # Values declared in the node's parameters map are emitted as runtime
        # ParameterValues whose names match the AlgorithmParameter table (the
        # node-param id with hyphens normalized), so they can be (re)tuned.
        host_config = (tmp_path / "extdemo" / "host_config.hpp").read_text()
        assert '{.name = "gain_val1", .value = "10.0"}' in host_config
        assert '{.name = "gain_val2", .value = "20.0"}' in host_config

    @pytest.mark.parametrize(
        ("include_value", "invalid_line"),
        [
            (None, '#include "None"'),
            ("", '#include ""'),
            (123, '#include "123"'),
        ],
    )
    def test_main_skips_invalid_external_include_values(
        self,
        external_registry: ComponentRegistry,
        tmp_path: Path,
        include_value: object,
        invalid_line: str,
    ) -> None:
        params = dict(_EXTERNAL_PARAMS)
        params["include"] = include_value

        generate_chain(self._model(params), external_registry, tmp_path)

        main = (tmp_path / "extdemo" / "extdemo_host" / "src" / "main.cpp").read_text()
        assert invalid_line not in main

    def test_cmake_registers_algorithm_sources(
        self, external_registry: ComponentRegistry, tmp_path: Path
    ) -> None:
        generate_chain(self._model(), external_registry, tmp_path)

        cmake = (tmp_path / "extdemo" / "extdemo_host" / "CMakeLists.txt").read_text()
        assert "register_module(" in cmake
        assert "NAME ext_NodeExternal" in cmake
        assert "${CMAKE_CURRENT_SOURCE_DIR}/gain_param/gain_param.c" in cmake
        assert "dxrt::ext_NodeExternal" in cmake
        # The framework wrapper module is a dependency of the generated module,
        # not a standalone link target.
        assert "MODULE_DEPENDENCIES" in cmake
        assert "external_node" in cmake
        assert "dxrt::external_node" not in cmake
        # Algorithm source directory is added to the include path.
        assert "${CMAKE_CURRENT_SOURCE_DIR}/gain_param" in cmake

    def test_compile_options_emitted(
        self, external_registry: ComponentRegistry, tmp_path: Path
    ) -> None:
        params = {**_EXTERNAL_PARAMS, "compile-options": ["-ffast-math", "-O2"]}
        generate_chain(self._model(params), external_registry, tmp_path)

        cmake = (tmp_path / "extdemo" / "extdemo_host" / "CMakeLists.txt").read_text()
        assert "target_compile_options(dxrt_ext_NodeExternal_module INTERFACE" in cmake
        assert "-ffast-math" in cmake
        assert "-O2" in cmake

    def test_no_compile_options_when_absent(
        self, external_registry: ComponentRegistry, tmp_path: Path
    ) -> None:
        generate_chain(self._model(), external_registry, tmp_path)

        cmake = (tmp_path / "extdemo" / "extdemo_host" / "CMakeLists.txt").read_text()
        assert "target_compile_options(dxrt_ext_NodeExternal_module INTERFACE" not in cmake

    def test_multiple_external_instances_get_distinct_modules(
        self, external_registry: ComponentRegistry, tmp_path: Path
    ) -> None:
        # Two external nodes are independent algorithms with their own sources.
        node = {"id": "external", "target": "host", "parameters": dict(_EXTERNAL_PARAMS)}
        model = SignalChainModel.model_validate(_external_chain([dict(node), dict(node)]))
        generate_chain(model, external_registry, tmp_path)

        app = tmp_path / "extdemo" / "extdemo_host"
        cmake = (app / "CMakeLists.txt").read_text()
        main = (app / "src" / "main.cpp").read_text()
        # Distinct, instance-tagged modules and descriptors — no name collision.
        assert "NAME ext_NodeExternal1" in cmake
        assert "NAME ext_NodeExternal2" in cmake
        assert "ext_NodeExternal1_desc" in main
        assert "ext_NodeExternal2_desc" in main

    def test_copies_algorithm_sources_into_target(
        self, external_registry: ComponentRegistry, tmp_path: Path
    ) -> None:
        # Relative sources/headers are resolved (to absolute paths) by the chain
        # pass before codegen, which then copies them into the app tree.
        chain_dir = tmp_path / "chain"
        algo_dir = chain_dir / "gain_param"
        algo_dir.mkdir(parents=True)
        (algo_dir / "gain_param.c").write_text("/* algo */\n")
        (algo_dir / "gain_param.h").write_text("/* header */\n")

        model = resolve_external_paths(self._model(), yaml_dir=chain_dir)

        output = tmp_path / "out"
        generate_chain(model, external_registry, output)

        target = output / "extdemo" / "extdemo_host"
        cmake = (target / "CMakeLists.txt").read_text()
        assert "${CMAKE_CURRENT_SOURCE_DIR}/gain_param/gain_param.c" in cmake
        assert (target / "gain_param" / "gain_param.c").read_text() == "/* algo */\n"
        assert (target / "gain_param" / "gain_param.h").read_text() == "/* header */\n"

    def test_absolute_sources_copied_preserving_parent_dir_name(
        self, external_registry: ComponentRegistry, tmp_path: Path
    ) -> None:
        # An external algorithm can live anywhere on disk, given by absolute path.
        # The immediate parent directory's name is preserved as the destination
        # subdir, so absolute sources don't collide when copied into the app tree.
        algo_dir = tmp_path / "elsewhere" / "gain_param"
        algo_dir.mkdir(parents=True)
        (algo_dir / "gain_param.c").write_text("/* algo */\n")
        (algo_dir / "gain_param.h").write_text("/* header */\n")

        params = dict(_EXTERNAL_PARAMS)
        params["sources"] = [str(algo_dir / "gain_param.c")]
        params["headers"] = [str(algo_dir / "gain_param.h")]
        params["include"] = "gain_param/gain_param.h"

        output = tmp_path / "out"
        generate_chain(
            self._model(params),
            external_registry,
            output,
        )

        target = output / "extdemo" / "extdemo_host"
        cmake = (target / "CMakeLists.txt").read_text()
        assert "${CMAKE_CURRENT_SOURCE_DIR}/gain_param/gain_param.c" in cmake
        assert (target / "gain_param" / "gain_param.c").read_text() == "/* algo */\n"
        assert (target / "gain_param" / "gain_param.h").read_text() == "/* header */\n"

    def test_no_copy_without_source_dir(
        self, external_registry: ComponentRegistry, tmp_path: Path
    ) -> None:
        # Without the chain pass resolving relative paths to real files first,
        # copy_external_sources can't find them and skips copying.
        generate_chain(self._model(), external_registry, tmp_path)

        target = tmp_path / "extdemo" / "extdemo_host"
        assert not (target / "gain_param").exists()


class TestGenerateChain:
    def test_generates_output_structure(
        self, chain_fixture: tuple[SignalChainModel, ComponentRegistry], tmp_path: Path
    ) -> None:
        model, registry = chain_fixture

        generate_chain(model, registry, tmp_path)

        app_dir = tmp_path / "demo"
        assert app_dir.is_dir()
        assert (app_dir / "demo_mcu").is_dir()
        assert (app_dir / "demo_dsp").is_dir()
        assert (app_dir / "cim.mk").is_file()
        assert (app_dir / "host_config.hpp").is_file()

        for target in ("mcu", "dsp"):
            sub = app_dir / f"demo_{target}"
            assert (sub / "CMakeLists.txt").is_file()
            assert (sub / "src" / "main.cpp").is_file()
            assert (sub / "prj.conf").is_file()

    def test_host_config_contains_all_hosts_and_nodes(
        self, chain_fixture: tuple[SignalChainModel, ComponentRegistry], tmp_path: Path
    ) -> None:
        model, registry = chain_fixture

        generate_chain(model, registry, tmp_path)

        host_config = (tmp_path / "demo" / "host_config.hpp").read_text()
        assert "HostIdmcu" in host_config
        assert "HostIddsp" in host_config
        assert "NodeSource" in host_config
        assert "NodeGain" in host_config
        assert "NodeFft" in host_config
        assert "NodeSink" in host_config
        assert "PIPELINE" in host_config

    def test_main_includes_host_config(
        self, chain_fixture: tuple[SignalChainModel, ComponentRegistry], tmp_path: Path
    ) -> None:
        model, registry = chain_fixture

        generate_chain(model, registry, tmp_path)

        main = (tmp_path / "demo" / "demo_mcu" / "src" / "main.cpp").read_text()
        assert '#include "host_config.hpp"' in main
        assert "NodeFactory" in main

    def test_main_does_not_duplicate_shared_defs(
        self, chain_fixture: tuple[SignalChainModel, ComponentRegistry], tmp_path: Path
    ) -> None:
        model, registry = chain_fixture

        generate_chain(model, registry, tmp_path)

        main = (tmp_path / "demo" / "demo_mcu" / "src" / "main.cpp").read_text()
        assert "enum Host" not in main
        assert "enum NodeIds" not in main

    def test_makefile_has_all_targets(
        self, chain_fixture: tuple[SignalChainModel, ComponentRegistry], tmp_path: Path
    ) -> None:
        model, registry = chain_fixture

        generate_chain(model, registry, tmp_path)

        mk = (tmp_path / "demo" / "cim.mk").read_text()
        assert "demo-mcu-build" in mk
        assert "demo-dsp-build" in mk
        assert "demo-build:" in mk

    def test_makefile_has_help_rule(
        self, chain_fixture: tuple[SignalChainModel, ComponentRegistry], tmp_path: Path
    ) -> None:
        import shutil
        import subprocess

        model, registry = chain_fixture

        generate_chain(model, registry, tmp_path)

        cim_mk = tmp_path / "demo" / "cim.mk"
        mk = cim_mk.read_text()
        assert "grep -qw" not in mk
        make = shutil.which("make")
        if make is not None:
            result = subprocess.run(  # noqa: S603
                [make, "-n", "-f", str(cim_mk), "demo-help"],
                capture_output=True,
                text=True,
                check=False,
            )
            assert result.returncode == 0, result.stderr
            assert "Targets:" in result.stdout

    def test_cmakelists_has_target_ref(
        self, chain_fixture: tuple[SignalChainModel, ComponentRegistry], tmp_path: Path
    ) -> None:
        model, registry = chain_fixture

        generate_chain(model, registry, tmp_path)

        cmake = (tmp_path / "demo" / "demo_mcu" / "CMakeLists.txt").read_text()
        assert "test_board/test_soc/mcu" in cmake

    def test_zephyr_cmake_links_component_libraries(
        self, chain_fixture: tuple[SignalChainModel, ComponentRegistry], tmp_path: Path
    ) -> None:
        model, registry = chain_fixture

        generate_chain(model, registry, tmp_path)

        cmake = (tmp_path / "demo" / "demo_mcu" / "CMakeLists.txt").read_text()
        # Zephyr targets are not executables (the Zephyr build system owns the
        # app target); sources and component libs are attached to `app`.
        assert "add_executable(app" not in cmake
        assert "target_link_libraries(app PRIVATE" in cmake
        assert "target_sources(app PRIVATE" in cmake
        assert "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp" in cmake

    def test_posix_no_prj_conf(
        self, posix_fixture: tuple[SignalChainModel, ComponentRegistry], tmp_path: Path
    ) -> None:
        model, registry = posix_fixture

        generate_chain(model, registry, tmp_path)

        sub = tmp_path / "posix-demo" / "posix-demo_host"
        prj_conf = sub / "prj.conf"
        assert not prj_conf.exists()

    def test_with_framework_root(
        self,
        chain_fixture: tuple[SignalChainModel, ComponentRegistry],
        tmp_path: Path,
        monkeypatch: pytest.MonkeyPatch,
    ) -> None:
        fw_root = tmp_path / "framework"
        fw_root.mkdir()
        (fw_root / "CMakeLists.txt").write_text(
            "project(datax_rt_framework VERSION 1.0.0 LANGUAGES C CXX)\n"
        )

        output = tmp_path / "output"
        model, registry = chain_fixture

        settings = DXRTSettings(DATAX_RT_FRAMEWORK_ROOT=fw_root, DXRT_EXTRA_TARGETS=None)
        monkeypatch.setattr("datax_rt.codegen.generate.get_settings", lambda: settings)

        generated = generate_chain(model, registry, output)
        assert len(generated) > 0
        assert (output / "demo" / "demo_mcu" / "CMakeLists.txt").is_file()

    def test_invalid_soc_descriptor_raises(
        self,
        chain_fixture: tuple[SignalChainModel, ComponentRegistry],
        tmp_path: Path,
        monkeypatch: pytest.MonkeyPatch,
    ) -> None:
        fw_root = tmp_path / "framework"
        soc_dir = fw_root / "lib" / "target" / "test_soc"
        soc_dir.mkdir(parents=True)
        bad_soc = soc_dir / "soc.yaml"
        # A link profile without its required 'link' key.
        bad_soc.write_text("subsystems:\n  test_soc/mcu:\n    links:\n      - id: shm\n")

        model, registry = chain_fixture
        settings = DXRTSettings(DATAX_RT_FRAMEWORK_ROOT=fw_root)
        monkeypatch.setattr("datax_rt.codegen.generate.get_settings", lambda: settings)

        with pytest.raises(InvalidSocDescriptorError, match=r"(?s)soc\.yaml.*links\.0\.link"):
            generate_chain(model, registry, tmp_path / "output")

    def test_copies_board_files_from_framework(
        self,
        chain_fixture: tuple[SignalChainModel, ComponentRegistry],
        tmp_path: Path,
        monkeypatch: pytest.MonkeyPatch,
    ) -> None:
        fw_root = tmp_path / "framework"
        fw_root.mkdir()
        (fw_root / "CMakeLists.txt").write_text(
            "project(datax_rt_framework VERSION 1.0.0 LANGUAGES C CXX)\n"
        )

        target_dir = fw_root / "lib" / "target" / "soc" / "test_board"
        target_dir.mkdir(parents=True)
        (target_dir / "test_board_test_soc_mcu.conf").write_text("CONFIG_FPU=y\n")
        (target_dir / "test_board_test_soc_mcu.overlay").write_text("/ {};\n")
        (target_dir / "test_board_test_soc_dsp.conf").write_text("CONFIG_DSP=y\n")
        (target_dir / "test_board_test_soc_dsp.overlay").write_text("/ {};\n")

        output = tmp_path / "output"
        model, registry = chain_fixture

        settings = DXRTSettings(DATAX_RT_FRAMEWORK_ROOT=fw_root, DXRT_EXTRA_TARGETS=None)
        monkeypatch.setattr("datax_rt.codegen.generate.get_settings", lambda: settings)

        generated = generate_chain(model, registry, output)

        app_dir = output / "demo"
        mcu_boards = app_dir / "demo_mcu" / "boards"
        assert (mcu_boards / "test_board_test_soc_mcu.conf").is_file()
        assert (mcu_boards / "test_board_test_soc_mcu.overlay").is_file()
        assert (mcu_boards / "test_board_test_soc_mcu.conf").read_text() == "CONFIG_FPU=y\n"

        dsp_boards = app_dir / "demo_dsp" / "boards"
        assert (dsp_boards / "test_board_test_soc_dsp.conf").is_file()
        assert (dsp_boards / "test_board_test_soc_dsp.overlay").is_file()

        board_files = [p for p in generated if "boards" in str(p)]
        assert (mcu_boards / "app.overlay").is_file()
        assert (dsp_boards / "app.overlay").is_file()
        assert len(board_files) == 6

    def test_no_board_files_without_framework_root(
        self,
        chain_fixture: tuple[SignalChainModel, ComponentRegistry],
        tmp_path: Path,
        monkeypatch: pytest.MonkeyPatch,
    ) -> None:
        model, registry = chain_fixture

        settings = DXRTSettings(DATAX_RT_FRAMEWORK_ROOT=None, DXRT_EXTRA_TARGETS=None)
        monkeypatch.setattr("datax_rt.codegen.generate.get_settings", lambda: settings)

        generate_chain(model, registry, tmp_path)

        app_dir = tmp_path / "demo"
        assert not (app_dir / "demo_mcu" / "boards" / "test_board_test_soc_mcu.conf").exists()
        assert not (app_dir / "demo_mcu" / "boards" / "test_board_test_soc_mcu.overlay").exists()
        assert not (app_dir / "demo_dsp" / "boards" / "test_board_test_soc_dsp.conf").exists()
        assert not (app_dir / "demo_dsp" / "boards" / "test_board_test_soc_dsp.overlay").exists()
