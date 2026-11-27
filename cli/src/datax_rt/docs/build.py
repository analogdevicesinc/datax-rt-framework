# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Build one package's documentation without the framework docs tree."""

from __future__ import annotations

__all__ = ["build_package_docs"]

from importlib.util import find_spec
from pathlib import Path

from datax_rt.core.packages import Package

from .packages import DocsError, has_docs, render_standalone_conf

_DOCTOOLS_URL = (
    "https://github.com/analogdevicesinc/doctools/releases/download/v0.5.5/adi-doctools.tar.gz"
)


def _confdir(package: Package, generated_dir: Path) -> Path:
    docs_dir = package.docs_dir
    if docs_dir is not None and (docs_dir / "conf.py").is_file():
        return docs_dir
    conf = generated_dir / "conf.py"
    content = render_standalone_conf(package)
    if not conf.is_file() or conf.read_text(encoding="utf-8") != content:
        generated_dir.mkdir(parents=True, exist_ok=True)
        conf.write_text(content, encoding="utf-8")
    return generated_dir


def build_package_docs(
    package: Package,
    output_dir: Path,
    *,
    builder: str = "html",
    warnings_as_errors: bool = False,
) -> int:
    """Run Sphinx for *package* into *output_dir* and return the Sphinx exit status."""
    if not has_docs(package):
        raise DocsError(
            f"Package '{package.name}' has no documentation: add a README or a docs directory"
        )

    try:
        from sphinx.cmd.build import build_main
    except ImportError as exc:
        raise DocsError(
            "Sphinx is not installed; install the docs extra: pip install 'datax-rt[docs]'"
        ) from exc
    if find_spec("adi_doctools") is None:
        raise DocsError(
            f"ADI doctools is not installed; install it with: pip install {_DOCTOOLS_URL}"
        )

    output_dir = output_dir.resolve()
    srcdir = output_dir / "_src"
    srcdir.mkdir(parents=True, exist_ok=True)
    args = [
        "-b",
        builder,
        "-c",
        str(_confdir(package, output_dir / "_conf")),
        "-d",
        str(output_dir / "doctrees"),
        "-D",
        f"dxrt_docs_standalone_package={package.root}",
        str(srcdir),
        str(output_dir / builder),
    ]
    if warnings_as_errors:
        args[:0] = ["-W", "--keep-going"]
    return build_main(args)
