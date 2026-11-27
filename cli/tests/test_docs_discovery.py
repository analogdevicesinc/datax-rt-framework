# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Package discovery regressions for integrated Sphinx builds."""

import subprocess
import sys
from pathlib import Path
from xml.etree import ElementTree as ET

import pytest

pytest.importorskip("sphinx")


@pytest.fixture
def framework(tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> Path:
    monkeypatch.delenv("DATAX_RT_PACKAGE_PATH", raising=False)
    source = tmp_path / "doc"
    source.mkdir()
    (source / "conf.py").write_text("extensions = ['datax_rt.docs.package_docs']\n")
    (source / "index.rst").write_text("Framework\n=========\n")
    return tmp_path


def _package(root: Path, name: str = "sample") -> Path:
    root.mkdir(parents=True)
    (root / "dxrt-package.yaml").write_text(f"name: {name}\n")
    docs = root / "doc"
    docs.mkdir()
    (docs / "index.rst").write_text(f"{name}\n{'=' * len(name)}\n\nPackage content.\n")
    return root


def _build(framework: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(  # noqa: S603
        [
            sys.executable,
            "-m",
            "sphinx",
            "-M",
            "html",
            str(framework / "doc"),
            str(framework / "_build"),
            "-W",
        ],
        capture_output=True,
        text=True,
        check=False,
    )


@pytest.mark.parametrize("with_manifest", [True, False])
def test_local_packages_built_without_environment(framework: Path, *, with_manifest: bool) -> None:
    package = _package(framework / "packages" / "sample")
    if not with_manifest:
        (package / "dxrt-package.yaml").unlink()
        (package / "targets").mkdir()
    result = _build(framework)
    assert result.returncode == 0, result.stdout + result.stderr
    html = framework / "_build/html/packages/sample/index.html"
    assert "Package content." in html.read_text()
    (package / "doc/index.rst").write_text("sample\n======\n\nUpdated package content.\n")
    result = _build(framework)
    assert result.returncode == 0, result.stdout + result.stderr
    assert "Updated package content." in html.read_text()


def test_environment_packages_override_local(
    framework: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    _package(framework / "packages/sample")
    external = _package(framework / "external/sample")
    _package(framework / "packages/another", "another")
    (external / "doc/index.rst").write_text("sample\n======\n\nExternal package content.\n")
    monkeypatch.setenv("DATAX_RT_PACKAGE_PATH", str(external))
    result = _build(framework)
    assert result.returncode == 0, result.stdout + result.stderr
    assert (
        "External package content."
        in (framework / "_build/html/packages/sample/index.html").read_text()
    )
    assert (framework / "_build/html/packages/another/index.html").is_file()


def test_explicit_empty_roots_disable_discovery(framework: Path) -> None:
    _package(framework / "packages/sample")
    with (framework / "doc/conf.py").open("a") as config:
        config.write("dxrt_docs_package_roots = []\n")
    result = _build(framework)
    assert result.returncode == 0, result.stdout + result.stderr
    assert not (framework / "_build/html/packages").exists()


def test_no_packages_directory(framework: Path) -> None:
    result = _build(framework)
    assert result.returncode == 0, result.stdout + result.stderr
    assert not (framework / "_build/html/packages").exists()


@pytest.mark.parametrize("suffix", [".rst", ".md"])
def test_readme_package_owns_its_navigation(framework: Path, suffix: str) -> None:
    package = _package(framework / "packages/sample")
    (package / "doc/index.rst").unlink()
    (package / f"README{suffix}").write_text(
        "Sample Family\n=============\n\nPackage overview.\n"
        if suffix == ".rst"
        else "# Sample Family\n\nPackage overview.\n"
    )
    for section in ("api", "architecture", "examples", "getting-started", "developer-guide"):
        directory = package / "doc" / section
        directory.mkdir()
        (directory / "page.rst").write_text("Details\n=======\n\nSection details.\n")
    modules = package / "modules"
    modules.mkdir()
    (modules / "CMakeLists.txt").write_text("")
    (modules / "gain.yaml").write_text(
        'version: "1.0"\nid: gain\ntype: node\ndescription: Gain.\n'
        "build:\n  class-name: GainNode\n  header: modules/gain.hpp\n"
    )
    with (framework / "doc/conf.py").open("a") as config:
        config.write("extensions += ['myst_parser']\n")
        config.write("suppress_warnings = ['myst.xref_missing']\n")
    result = subprocess.run(  # noqa: S603 - fixed Sphinx command using local test fixtures
        [
            sys.executable,
            "-m",
            "sphinx",
            "-b",
            "xml",
            str(framework / "doc"),
            str(framework / "_xml"),
            "-W",
        ],
        capture_output=True,
        text=True,
        check=False,
    )
    assert result.returncode == 0, result.stdout + result.stderr
    tree = ET.parse(framework / "_xml/packages/index.xml")  # noqa: S314 - locally generated test XML
    entries = tree.findall(".//compound/compact_paragraph/bullet_list/list_item")
    assert len(entries) == 1
    children = entries[0].findall("./bullet_list/list_item/compact_paragraph/reference")
    assert [child.text for child in children] == [
        "Getting Started",
        "Examples",
        "Architecture",
        "Developer Guide",
        "API Reference",
    ]
    api_tree = ET.parse(framework / "_xml/packages/sample/api/index.xml")  # noqa: S314 - local test XML
    assert any(ref.text == "Component Catalog" for ref in api_tree.findall(".//reference"))


def test_invalid_local_package_is_reported(framework: Path) -> None:
    package = _package(framework / "packages/sample")
    (package / "dxrt-package.yaml").write_text("name: []\n")
    result = _build(framework)
    assert result.returncode != 0
    assert "sample" in result.stderr
    assert "invalid name" in result.stderr


def test_rst_readme_named_links(framework: Path) -> None:
    package = _package(framework / "packages/sample")
    (package / "doc/index.rst").unlink()
    (package / "doc/guide.rst").write_text("Guide\n=====\n\nPackage guide.\n")
    (package / "README.rst").write_text(
        "Sample Package\n==============\n\n"
        "Read the `Package guide`_ or visit `External reference`_.\n\n"
        ".. _Package guide: doc/guide.rst\n"
        ".. _External reference: https://example.com/reference\n"
    )
    result = _build(framework)
    assert result.returncode == 0, result.stdout + result.stderr
    html = (framework / "_build/html/packages/sample/index.html").read_text()
    assert 'href="guide.html"' in html
    assert 'href="https://example.com/reference"' in html


def test_readme_format_change_replaces_landing(framework: Path) -> None:
    with (framework / "doc/conf.py").open("a") as config:
        config.write("extensions.append('myst_parser')\n")
    package = _package(framework / "packages/sample")
    (package / "doc/index.rst").unlink()
    generated = framework / "doc/packages/sample"
    for suffix in (".md", ".rst", ".md"):
        for readme in package.glob("README.*"):
            readme.unlink()
        readme = package / f"README{suffix}"
        readme.write_text(
            "# Sample\n\nMarkdown content.\n"
            if suffix == ".md"
            else "Sample\n======\n\nRST content.\n"
        )
        result = _build(framework)
        assert result.returncode == 0, result.stdout + result.stderr
        assert (generated / f"index{suffix}").is_file()
        other = ".rst" if suffix == ".md" else ".md"
        assert not (generated / f"index{other}").exists()
