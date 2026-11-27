# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

from __future__ import annotations

from pathlib import Path
from typing import Any

import typer
from pydantic import ValidationError
from rich.console import Console
from rich.panel import Panel
from rich.table import Column, Table

from datax_rt.component import load_component, load_registry
from datax_rt.schemas.v1 import ComponentModel
from datax_rt.schemas.v1.component.parameters import (
    ArrayValidation,
    NumericValidation,
    ParameterDefinition,
    StringValidation,
)


def component_validate(  # noqa: C901
    files: list[Path] | None = typer.Argument(
        None,
        metavar="FILE",
        help="One or more component YAML files (*_node.yaml) to validate.",
    ),
) -> None:
    """Validate component YAML files.

    Reports OK or FAIL per file. Exits non-zero if any file fails.
    """
    if not files:
        typer.echo("No files specified. Pass FILE arguments to validate specific files.", err=True)
        raise typer.Exit(code=1)

    # Expand glob patterns (e.g. modules/**/*_node.yaml) that the shell did not
    # expand itself (globstar may be disabled). Split at the last slash before
    # the first glob character so Path.glob() handles ** at all depth levels.
    def _expand(p: Path) -> list[Path]:
        s = str(p)
        first_glob = next((i for i, c in enumerate(s) if c in "*?["), None)
        if first_glob is None:
            return [p]
        slash = s.rfind("/", 0, first_glob)
        base = Path(s[:slash]) if slash >= 0 else Path()
        pattern = s[slash + 1 :] if slash >= 0 else s
        return sorted(base.glob(pattern))

    expanded: list[Path] = []
    for p in files:
        if any(c in str(p) for c in ("*", "?", "[")):
            matches = _expand(p)
            if not matches:
                typer.echo(f"FAIL: no files matched pattern: {p}", err=True)
                raise typer.Exit(code=1)
            expanded.extend(matches)
        else:
            expanded.append(p)

    failed = 0
    for path in expanded:
        if not path.exists() or not path.is_file():
            typer.echo(f"FAIL {path}: not a valid file")
            failed += 1
            continue
        try:
            load_component(path)
            typer.echo(f"OK   {path}")
        except ValidationError as exc:
            typer.echo(f"FAIL {path}")
            typer.echo(str(exc))
            failed += 1

    if failed:
        raise typer.Exit(code=1)


def component_list() -> None:
    """List all available components.

    Searches the framework library (DATAX_RT_FRAMEWORK_ROOT/lib/modules)
    and any extra paths from DXRT_EXTRA_MODULES.
    """
    try:
        registry = load_registry(None)
    except FileNotFoundError as exc:
        typer.echo(f"Error: {exc}", err=True)
        raise typer.Exit(code=1)

    if not registry:
        typer.echo("No components found.")
        return

    console = Console()
    table = Table(Column("ID"), Column("Type"), Column("Role"), Column("Source"))
    for name, descriptor in sorted(registry.items(), key=lambda kv: kv[0]):
        table.add_row(
            name,
            str(descriptor.type),
            str(descriptor.role),
            str(registry.get_source_path(name) or ""),
        )
    console.print(table)


def _format_numeric_validation(v: NumericValidation[Any]) -> str:
    parts: list[str] = []
    if v.bounds is not None:
        parts.append(f"bounds={list(v.bounds)}")
    if v.lt is not None:
        parts.append(f"lt={v.lt}")
    if v.gt is not None:
        parts.append(f"gt={v.gt}")
    if v.lt_eq is not None:
        parts.append(f"lt-eq={v.lt_eq}")
    if v.gt_eq is not None:
        parts.append(f"gt-eq={v.gt_eq}")
    if v.ne is not None:
        parts.append(f"ne={v.ne}")
    if v.multiple_of is not None:
        parts.append(f"multiple-of={v.multiple_of}")
    if v.one_of is not None:
        parts.append(f"one-of={v.one_of}")
    return ", ".join(parts)


def _format_string_validation(v: StringValidation) -> str:
    parts: list[str] = []
    if v.not_empty:
        parts.append("not-empty")
    if v.ne is not None:
        parts.append(f"ne={v.ne!r}")
    if v.regex is not None:
        parts.append(f"regex={v.regex!r}")
    if v.min_length is not None:
        parts.append(f"min-length={v.min_length}")
    if v.max_length is not None:
        parts.append(f"max-length={v.max_length}")
    if v.one_of is not None:
        parts.append(f"one-of={v.one_of}")
    return ", ".join(parts)


def _format_array_validation(v: ArrayValidation[Any]) -> str:
    parts: list[str] = []
    if v.not_empty:
        parts.append("not-empty")
    if v.unique:
        parts.append("unique")
    if v.fixed_size is not None:
        parts.append(f"fixed-size={v.fixed_size}")
    if v.size_gt is not None:
        parts.append(f"size-gt={v.size_gt}")
    if v.size_lt is not None:
        parts.append(f"size-lt={v.size_lt}")
    if v.element_bounds is not None:
        parts.append(f"element-bounds={list(v.element_bounds)}")
    if v.element_one_of is not None:
        parts.append(f"element-one-of={v.element_one_of}")
    if v.subset_of is not None:
        parts.append(f"subset-of={v.subset_of}")
    return ", ".join(parts)


def _format_validation(param: ParameterDefinition) -> str:
    parts: list[str] = []
    if hasattr(param, "enum") and param.enum:
        parts.append(f"enum={param.enum}")
    if hasattr(param, "validation") and param.validation is not None:
        v = param.validation
        if isinstance(v, NumericValidation):
            entries = _format_numeric_validation(v)
        elif isinstance(v, StringValidation):
            entries = _format_string_validation(v)
        elif isinstance(v, ArrayValidation):
            entries = _format_array_validation(v)
        else:
            entries = ""
        parts.extend(entries.split(", ") if entries else [])
    return "\n".join(parts)


def _render_component(  # noqa: C901, PLR0912, PLR0915
    descriptor: ComponentModel,
    source_path: Path | None,
    console: Console,
    *,
    display_id: str | None = None,
) -> None:
    name = display_id or descriptor.id
    header_lines: list[str] = []
    header_lines.append(f"ID:   {name}")
    header_lines.append(f"Type: {descriptor.type}    Role: {descriptor.role}")
    if descriptor.description:
        header_lines.append(descriptor.description)
    if source_path:
        header_lines.append(f"Source: {source_path}")
    console.print(Panel("\n".join(header_lines), title=name))

    if descriptor.dataflow:
        console.print()
        console.print("[bold]Dataflow[/bold]")
        if descriptor.dataflow.input:
            console.print(f"  Input:  {', '.join(descriptor.dataflow.input)}")
        if descriptor.dataflow.output:
            console.print(f"  Output: {descriptor.dataflow.output}")

    if descriptor.parameters and descriptor.parameters.definitions:
        console.print()
        table = Table(
            Column("ID"),
            Column("Type"),
            Column("Default"),
            Column("Required"),
            Column("Description"),
            Column("Validation"),
            title="Parameters",
        )
        for param in descriptor.parameters.definitions:
            default_str = str(param.default) if param.default is not None else ""
            table.add_row(
                param.id,
                param.type,
                default_str,
                "yes" if param.required else "no",
                param.description or "",
                _format_validation(param),
            )
        console.print(table)

    if descriptor.parameters and descriptor.parameters.groups:
        console.print()
        console.print("[bold]Groups[/bold]")
        for group in descriptor.parameters.groups:
            desc = f": {group.description}" if group.description else ""
            params = ", ".join(group.params)
            console.print(f"  {group.id}{desc} \\[{params}]")

    if descriptor.parameters and descriptor.parameters.mutual_exclusion:
        console.print()
        console.print("[bold]Mutual Exclusion[/bold]")
        for entry in descriptor.parameters.mutual_exclusion:
            groups = ", ".join(entry)
            console.print(f"  \\[{groups}]")

    if descriptor.template:
        console.print()
        table = Table(
            Column("Argument"),
            title="Template",
        )
        for name in descriptor.template.arguments:
            table.add_row(name)
        console.print(table)

        if descriptor.template.aliases:
            console.print()
            alias_table = Table(
                Column("Alias"),
                Column("Bindings"),
                title="Aliases",
            )
            for alias_id, binding in descriptor.template.aliases.items():
                bindings_str = ", ".join(f"{k}={v}" for k, v in binding.items())
                alias_table.add_row(alias_id, bindings_str)
            console.print(alias_table)

    if descriptor.build:
        console.print()
        console.print("[bold]Build[/bold]")
        console.print(f"  Class:     {descriptor.build.class_name}")
        if descriptor.build.cmake_module:
            console.print(f"  Module:    {descriptor.build.cmake_module}")
        console.print(f"  Header:    {descriptor.build.header}")


def component_show(
    component_id: str = typer.Argument(
        ...,
        metavar="ID",
        help="Component ID to look up (as shown by 'component list').",
    ),
) -> None:
    """Show full details for a component.

    Displays parameters (types, defaults, constraints), signal dataflow,
    platform and architecture requirements, and template aliases.
    """
    try:
        registry = load_registry(None)
    except FileNotFoundError as exc:
        typer.echo(f"Error: {exc}", err=True)
        raise typer.Exit(code=1)

    descriptor = registry.get(component_id)
    if descriptor is None:
        suggestions = registry.suggest(component_id)
        msg = f"Error: component '{component_id}' not found."
        if suggestions:
            msg += f" Did you mean: {', '.join(suggestions)}?"
        typer.echo(msg, err=True)
        raise typer.Exit(code=1)

    console = Console()
    source_path = registry.get_source_path(component_id)
    _render_component(descriptor, source_path, console, display_id=component_id)


def component_docs(
    output: Path = typer.Option(
        "doc/autogen/components",
        "--output",
        "-o",
        help="Output directory for generated markdown files.",
    ),
    paths: list[Path] | None = typer.Argument(
        None,
        metavar="PATH",
        help="Directories to search for component YAML files. Defaults to framework lib/modules.",
    ),
    template_dir: Path | None = typer.Option(
        None,
        "--template-dir",
        "-t",
        help="Custom Jinja2 template directory (overlays built-in templates).",
    ),
) -> None:
    """Generate component catalog documentation as Markdown.

    Discovers component YAML descriptors and renders a per-component reference
    page plus an index, using Jinja2 templates.
    """
    from datax_rt.codegen.docs import generate_component_docs
    from datax_rt.settings import get_settings

    if paths:
        search_paths = paths
    else:
        settings = get_settings()
        search_paths = settings.module_descriptor_paths or []

    if not search_paths:
        typer.echo("Error: no search paths provided and no framework root configured.", err=True)
        raise typer.Exit(code=1)

    generated = generate_component_docs(
        search_paths=search_paths,
        output_dir=output,
        template_dir=template_dir,
    )
    typer.echo(f"Generated {len(generated)} files in {output}")


component_app = typer.Typer(
    name="component",
    help="Explore the available component library.",
    no_args_is_help=True,
)

component_app.command("list")(component_list)
component_app.command("show")(component_show)
component_app.command("validate")(component_validate)

component_app.command("docs")(component_docs)
