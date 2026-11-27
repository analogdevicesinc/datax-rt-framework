# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""CLI entry point for datax-rt."""

from __future__ import annotations

from pathlib import Path

import typer

from datax_rt import __version__
from datax_rt.cli.chain import chain_app
from datax_rt.cli.component import component_app
from datax_rt.cli.package import package_app
from datax_rt.cli.schema import schema_app
from datax_rt.core.enums import LogLevel
from datax_rt.core.packages import PackageError
from datax_rt.log import configure_logging
from datax_rt.settings import get_settings

app = typer.Typer(
    name="datax-rt",
    help="Validate and generate DataX-RT signal processing chain projects.",
    no_args_is_help=True,
)

app.add_typer(component_app, name="component")
app.add_typer(chain_app, name="chain")
app.add_typer(schema_app, name="schema")
app.add_typer(package_app, name="package")


def _version_callback(value: bool) -> None:
    if value:
        typer.echo(f"datax-rt {__version__}")
        raise typer.Exit


@app.callback()
def _global_options(
    _version: bool = typer.Option(
        False,
        "--version",
        callback=_version_callback,
        is_eager=True,
        help="Print the tool version and exit.",
    ),
    _verbose: bool = typer.Option(
        False,
        "--verbose",
        "-v",
        help="Enable debug logging to stderr. Overrides DXRT_LOG_LEVEL.",
    ),
) -> None:
    """Validate and generate DataX-RT signal processing chain projects."""
    level = LogLevel.DBG if _verbose else get_settings().DXRT_LOG_LEVEL
    configure_logging(level)


def main() -> None:
    """Entry point for the datax-rt CLI."""
    try:
        app()
    except PackageError as exc:
        typer.echo(f"Error: {exc}", err=True)
        raise SystemExit(1) from exc
