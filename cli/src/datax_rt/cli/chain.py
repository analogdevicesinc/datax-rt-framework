# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""chain sub-commands — work with signal chain YAML files."""

from __future__ import annotations

from pathlib import Path

import typer
from pydantic import ValidationError
from rich.console import Console
from rich.pretty import Pretty

from datax_rt.chain import (
    ChainValidationError,
    load_signal_chain,
)
from datax_rt.codegen import chain_init
from datax_rt.component import load_registry
from datax_rt.component.registry import ComponentRegistry
from datax_rt.core.enums import Platform
from datax_rt.schemas.v1.chain import SignalChainModel


def _load_validated_chain(
    chain: Path,
    *,
    error_label: str | None = None,
) -> tuple[SignalChainModel, ComponentRegistry]:
    """Load a chain and normalize user-facing validation errors."""
    registry = load_registry(None)
    try:
        model = load_signal_chain(chain, registry)
    except ValidationError as exc:
        if error_label is None:
            typer.echo("Schema validation failed:", err=True)
        else:
            typer.echo(f"FAIL {error_label}: schema validation", err=True)
        typer.echo(str(exc), err=True)
        raise typer.Exit(code=1) from exc
    except ChainValidationError as exc:
        if error_label is None:
            typer.echo("Chain validation failed:", err=True)
        else:
            typer.echo(f"FAIL {error_label}: chain validation", err=True)
        for err in exc.errors:
            typer.echo(f"  {err}", err=True)
        raise typer.Exit(code=1) from exc

    return model, registry


def _is_apps_dir(path: Path) -> bool:
    """Return True when *path* is the workspace apps directory."""
    from datax_rt.settings import get_settings

    apps_dir = get_settings().workspace_apps_dir
    return apps_dir is not None and path.resolve() == apps_dir.resolve()


def _check_example_collision(name: str, *, in_apps_dir: bool) -> None:
    """Fail (in the workspace apps dir) or warn when *name* collides with an example.

    Looks under ``DATAX_RT_FRAMEWORK_ROOT/examples`` and ``<package>/examples`` for each root on
    ``DATAX_RT_PACKAGE_PATH``. Names compare as Make variable prefixes (upper case, ``-`` as
    ``_``), so ``host-posix`` clashes with ``host_posix``.
    """
    from datax_rt.core.packages.locations import RegistryLocations
    from datax_rt.settings import get_settings

    root = get_settings().DATAX_RT_FRAMEWORK_ROOT
    roots = [root] if root is not None else []
    roots += RegistryLocations.from_environment().environment_package_roots
    prefix = name.upper().replace("-", "_")
    clash = next(
        (
            example
            for base in roots
            if (base / "examples").is_dir()
            for example in sorted((base / "examples").iterdir())
            if example.is_dir() and example.name.upper().replace("-", "_") == prefix
        ),
        None,
    )
    if clash is None:
        return
    kind = "framework" if root is not None and clash.parent.parent == root else "package"
    if in_apps_dir:
        typer.echo(
            f"error: name '{name}' collides with {kind} example examples/{clash.name} "
            f"({clash}); rename the application",
            err=True,
        )
        raise typer.Exit(code=1)
    typer.echo(
        f"warning: name '{name}' matches {kind} example examples/{clash.name} ({clash}); "
        "its make targets would override the example's if built from the workspace",
        err=True,
    )


def validate(
    file: Path = typer.Argument(
        metavar="FILE",
        help="Path to a signal_chain.yaml file.",
    ),
) -> None:
    """Validate a signal chain YAML file.

    Checks the file against the schema and then runs semantic validation
    (component references, signal compatibility, parameter constraints).
    Exits non-zero if any error is found.
    """
    if not file.exists() or not file.is_file():
        typer.echo(f"FAIL {file}: not a valid file", err=True)
        raise typer.Exit(code=1)

    _load_validated_chain(file, error_label=str(file))
    typer.echo(f"OK   {file}")


def init(
    app_name: str = typer.Option(
        ...,
        "--app-name",
        metavar="NAME",
        help=(
            "Application name — used as the output directory name "
            "and as application.name in signal_chain.yaml."
        ),
    ),
    platform: Platform = typer.Option(
        Platform.ZEPHYR,
        "--platform",
        help="Target platform (e.g. zephyr).",
    ),
) -> None:
    """Create a new signal chain project.

    Writes a signal_chain.yaml pre-filled with the given name and platform,
    The output directory is placed under DATAX_RT_FRAMEWORK_WORKSPACE/apps
    when that env var is set, otherwise under the current directory.
    """
    from datax_rt.settings import get_settings

    settings = get_settings()

    output_dir = (
        settings.workspace_apps_dir if settings.workspace_apps_dir is not None else Path.cwd()
    ) / app_name
    _check_example_collision(app_name, in_apps_dir=_is_apps_dir(output_dir.parent))
    typer.echo(f"Using output directory: {output_dir}")

    try:
        chain_init(output_dir, app_name, platform)
    except FileExistsError as exc:
        typer.echo(f"error: {exc}", err=True)
        raise typer.Exit(code=1) from exc

    typer.echo(f"Created {output_dir}/signal_chain.yaml")


def generate(
    chain: Path = typer.Argument(
        ...,
        metavar="CHAIN",
        help="Path to the signal_chain.yaml file.",
        exists=True,
        dir_okay=False,
    ),
    output: Path | None = typer.Option(
        None,
        "--output",
        "-o",
        metavar="DIR",
        help=(
            "Root output directory for generated files. One subdirectory is created per target. "
            "Defaults to DATAX_RT_FRAMEWORK_WORKSPACE/apps, or the parent of CHAIN's directory."
        ),
    ),
) -> None:
    """Generate application files from a signal chain YAML.

    Validates the chain, resolves all component references, and writes
    per-target output files to the output directory.
    """
    from jinja2 import TemplateError

    from datax_rt.codegen.generate import generate_chain
    from datax_rt.settings import get_settings

    registry = load_registry()

    try:
        model = load_signal_chain(chain, registry)
    except ValidationError as exc:
        typer.echo("Schema validation failed:", err=True)
        typer.echo(str(exc), err=True)
        raise typer.Exit(code=1) from exc
    except ChainValidationError as exc:
        typer.echo("Chain validation failed:", err=True)
        for err in exc.errors:
            typer.echo(f"  {err}", err=True)
        raise typer.Exit(code=1) from exc

    env_settings = get_settings()
    output_dir: Path
    if output is not None:
        output_dir = output
    elif env_settings.workspace_apps_dir is not None:
        output_dir = env_settings.workspace_apps_dir
    else:
        output_dir = chain.resolve().parent.parent

    _check_example_collision(model.name, in_apps_dir=_is_apps_dir(output_dir))

    try:
        generated = generate_chain(
            model,
            registry,
            output_dir,
        )
    except (FileNotFoundError, ValueError, TemplateError) as exc:
        typer.echo(f"Generation failed: {exc}", err=True)
        raise typer.Exit(code=1) from exc

    typer.echo(f"Generated {len(generated)} file(s) in {output_dir}/")
    for path in generated:
        typer.echo(f"  {path}")


def show(
    chain: Path = typer.Argument(
        ...,
        metavar="CHAIN",
        help="Path to the signal_chain.yaml file.",
        exists=True,
        dir_okay=False,
    ),
) -> None:
    """Show the resolved state of a signal chain after validation and passes.

    Loads and validates the chain, runs all pipeline passes, then prints
    every field and its value to the console.
    """
    model, _ = _load_validated_chain(chain)

    console = Console()
    output = Pretty(model.model_dump(), expand_all=True)
    console.print(output)


chain_app = typer.Typer(
    name="chain",
    help="Create, validate, and generate signal chain projects.",
    no_args_is_help=True,
)

chain_app.command("init")(init)
chain_app.command("validate")(validate)
chain_app.command("generate")(generate)
chain_app.command("show")(show)
