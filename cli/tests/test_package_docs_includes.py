# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

from pathlib import Path

from datax_rt.core.packages import load_package
from datax_rt.docs.packages import prepare_package_docs


def test_prepared_docs_preserve_external_readme_include(tmp_path: Path) -> None:
    root = tmp_path / "package"
    docs = root / "doc"
    wrappers = docs / "examples"
    wrappers.mkdir(parents=True)
    readme = root / "examples" / "sample" / "README.rst"
    readme.parent.mkdir(parents=True)
    readme.write_text("Sample\n======\n\nOne tutorial.\n\n.. source-link-targets\n")
    (wrappers / "sample.rst").write_text(
        ".. include:: ../../examples/sample/README.rst\n"
        "   :end-before: .. source-link-targets\n\n"
        ".. include:: ../shared.rst\n"
    )
    (docs / "shared.rst").write_text("Shared text.\n")

    dest = tmp_path / "build" / "_src"
    package = load_package(root)
    prepare_package_docs(package, dest, doxygen_dir=tmp_path / "doxygen", run_doxygen=False)

    wrapper = dest / "examples" / "sample.rst"
    lines = wrapper.read_text().splitlines()
    include = lines[0].removeprefix(".. include:: ")
    assert (wrapper.parent / include).resolve() == readme
    assert lines[1] == "   :end-before: .. source-link-targets"
    assert lines[3] == ".. include:: ../shared.rst"
    assert (dest / "shared.rst").is_file()

    readme.write_text("Sample\n======\n\nUpdated tutorial.\n")
    assert "Updated tutorial." in (wrapper.parent / include).read_text()


def test_component_catalog_is_standalone(tmp_path: Path) -> None:
    root = tmp_path / "sample"
    modules = root / "modules"
    modules.mkdir(parents=True)
    (modules / "CMakeLists.txt").write_text("")
    (root / "dxrt-package.yaml").write_text("name: sample\nlayout:\n  modules: modules\n")
    (modules / "gain_node.yaml").write_text(
        'version: "1.0"\nid: gain\ntype: node\ndescription: Sample gain.\n'
        "build:\n  class-name: GainNode\n  header: modules/gain.hpp\n"
    )
    dest = tmp_path / "build"
    prepare_package_docs(
        load_package(root), dest, doxygen_dir=tmp_path / "doxygen", run_doxygen=False
    )
    components = dest / "autogen" / "components"
    catalog = (components / "index.md").read_text()
    assert "# Component Catalog" in catalog
    assert "sample Component Catalog" not in catalog
    pages = sorted(components.glob("*.md"))

    assert [page.name for page in pages] == ["gain.md", "index.md"]
    for page in pages:
        text = page.read_text()
        assert "component-yaml-syntax" not in text
        assert "Component Descriptor Reference" not in text
