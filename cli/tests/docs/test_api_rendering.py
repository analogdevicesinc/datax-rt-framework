# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""API namespace pages must publish canonical C++ cross-reference targets."""

import shutil
import subprocess
import sys
from pathlib import Path

import pytest
from sphinx.util.inventory import InventoryFile


@pytest.fixture(scope="module")
def api_xml(tmp_path_factory: pytest.TempPathFactory) -> Path:
    doxygen = shutil.which("doxygen")
    if doxygen is None:
        pytest.skip("Doxygen is required to exercise API rendering")
    root = tmp_path_factory.mktemp("api-xml")
    header = root / "node.hpp"
    header.write_text("namespace ADI::dxrt { class AuditNode {}; }\n")
    result = subprocess.run(  # noqa: S603 - resolved Doxygen executable and generated input
        [doxygen, "-"],
        input=(
            f'INPUT = "{header}"\n'
            f'OUTPUT_DIRECTORY = "{root}"\n'
            "EXTRACT_ALL = YES\nGENERATE_XML = YES\nGENERATE_HTML = NO\n"
            "GENERATE_LATEX = NO\nQUIET = YES\n"
        ),
        text=True,
        capture_output=True,
        check=False,
    )
    assert result.returncode == 0, result.stdout + result.stderr
    return root / "xml"


@pytest.mark.parametrize(
    "page",
    [
        "doc/api/framework/core.rst",
        "doc/api/components/bm.rst",
        "doc/api/components/generic.rst",
        "doc/api/components/iio.rst",
        "doc/api/components/zephyr.rst",
    ],
)
def test_namespace_pages_publish_canonical_names(tmp_path: Path, api_xml: Path, page: str) -> None:
    repository = Path(__file__).resolve().parents[3]
    source = (repository / page).read_text()
    project = next(
        line.strip().removeprefix(":project: ")
        for line in source.splitlines()
        if line.strip().startswith(":project: ")
    )
    docs = tmp_path / "doc"
    docs.mkdir()
    # adi_doctools provides directives the pages use, such as ``description``.
    (docs / "conf.py").write_text(
        "extensions = ['adi_doctools', 'breathe']\n"
        "breathe_show_include = False\n"
        f"breathe_projects = {{{project!r}: {str(api_xml)!r}}}\n"
    )
    (docs / "index.rst").write_text(source + "\n:cpp:class:`ADI::dxrt::AuditNode`\n")
    output = tmp_path / "html"
    result = subprocess.run(  # noqa: S603 - fixed Sphinx command and local test fixtures
        [sys.executable, "-m", "sphinx", "-n", "-W", "-b", "html", str(docs), str(output)],
        text=True,
        capture_output=True,
        check=False,
    )
    assert result.returncode == 0, result.stdout + result.stderr
    with (output / "objects.inv").open("rb") as stream:
        inventory = InventoryFile.load(stream, "", lambda _base, location: location)
    assert "ADI::dxrt::AuditNode" in inventory["cpp:class"]
    assert "ADI::dxrt::ADI::dxrt::AuditNode" not in inventory["cpp:class"]
