# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

from pathlib import Path

import pytest

from datax_rt.codegen.docs import generate_component_docs


@pytest.mark.parametrize("reference", ["../../reference/component-yaml-syntax.md", "../syntax.rst"])
def test_component_catalog_uses_descriptor_reference(tmp_path: Path, reference: str) -> None:
    directory = tmp_path / "modules"
    directory.mkdir()
    (directory / "gain_node.yaml").write_text(
        'version: "1.0"\nid: gain\ntype: node\ndescription: Sample gain.\n'
        "build:\n  class-name: GainNode\n  header: modules/gain.hpp\n"
    )
    pages = generate_component_docs([directory], tmp_path / "out", descriptor_reference=reference)

    assert sorted(page.name for page in pages) == ["gain.md", "index.md"]
    for page in pages:
        assert page.read_text().count(f"[Component Descriptor Reference]({reference})") == 1
