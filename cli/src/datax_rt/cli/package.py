# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Commands for DataX-RT extension packages."""

from __future__ import annotations

from pathlib import Path

import typer

package_app = typer.Typer(help="Work with DataX-RT extension packages.", no_args_is_help=True)


@package_app.command("docs")
def docs(
    source: Path = typer.Option(..., "--source", help="Package root to document."),
    output: Path | None = typer.Option(
        None,
        "--output",
        "-o",
        help="Build directory. Defaults to build/docs/<package>.",
    ),
    builder: str = typer.Option("html", "--builder", "-b", help="Sphinx builder name."),
    warnings_as_errors: bool = typer.Option(
        False, "--warnings-as-errors", "-W", help="Fail the build on Sphinx warnings."
    ),
) -> None:
    """Build standalone documentation for one package."""
    # Imported lazily so the CLI works without the optional docs extra.
    from datax_rt.docs.build import build_package_docs
    from datax_rt.docs.packages import DocsError, resolve_package

    try:
        package = resolve_package(source)
    except DocsError as exc:
        raise typer.BadParameter(str(exc), param_hint="--source") from exc

    try:
        status = build_package_docs(
            package,
            output or Path("build") / "docs" / package.name,
            builder=builder,
            warnings_as_errors=warnings_as_errors,
        )
    except DocsError as exc:
        typer.echo(f"error: {exc}", err=True)
        raise typer.Exit(code=1) from exc
    raise typer.Exit(code=status)
