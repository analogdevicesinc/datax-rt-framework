# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Framework additions must not mutate standalone documentation defaults."""

import runpy
from copy import deepcopy
from pathlib import Path

from datax_rt.codegen.renderer import Renderer
from datax_rt.docs import defaults


def test_framework_configuration_does_not_mutate_shared_defaults() -> None:
    settings = (
        "extensions",
        "source_suffix",
        "exclude_patterns",
        "suppress_warnings",
        "breathe_projects",
        "intersphinx_mapping",
    )
    before = {name: deepcopy(getattr(defaults, name)) for name in settings}
    conf = Path(__file__).resolve().parents[3] / "doc/conf.py"
    framework = runpy.run_path(str(conf))
    framework["extensions"].append("test-only-extension")
    framework["source_suffix"][".test"] = "test"
    framework["exclude_patterns"].append("test-only-path")
    framework["suppress_warnings"].append("test-only-warning")
    framework["breathe_projects"]["test-only-project"] = "test/xml"
    framework["intersphinx_mapping"]["test-only-inventory"] = ("https://example.com/", None)
    assert {name: getattr(defaults, name) for name in settings} == before
    assert framework["rst_epilog"] == defaults.rst_epilog


def test_standalone_configuration_shares_external_references(tmp_path: Path) -> None:
    config = tmp_path / "conf.py"
    config.write_text(
        Renderer().render("docs/package/conf.py.j2", {"project": repr("Example Package")})
    )
    standalone = runpy.run_path(str(config))
    assert "sphinx.ext.intersphinx" in standalone["extensions"]
    assert standalone["intersphinx_mapping"] == {
        "sphinx": ("https://www.sphinx-doc.org/en/master/", None),
        "doctools": ("https://analogdevicesinc.github.io/doctools/", None),
        "myst": ("https://myst-parser.readthedocs.io/en/latest/", None),
    }
    assert standalone["rst_epilog"] == defaults.rst_epilog
    assert "https://github.com/analogdevicesinc/cim" in standalone["rst_epilog"]
