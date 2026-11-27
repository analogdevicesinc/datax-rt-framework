# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""schema sub-commands — export JSON Schema for IDE autocompletion."""

from __future__ import annotations

import json
from pathlib import Path

import typer

from datax_rt.schemas.v1.chain import enriched_json_schema
from datax_rt.schemas.v1.chain import json_schema as signal_chain_json_schema
from datax_rt.schemas.v1.component import json_schema as component_json_schema

schema_app = typer.Typer(
    name="schema",
    help="Export JSON Schema files for IDE autocompletion.",
    no_args_is_help=True,
)

_COMPONENT_SCHEMA_FILENAME = "datax-rt-component.schema.json"
_SIGNAL_CHAIN_SCHEMA_FILENAME = "datax-rt-signal-chain.schema.json"


@schema_app.command("export")
def export(
    output: Path = typer.Option(
        Path("schemas"),
        "--output",
        "-o",
        metavar="DIR",
        help="Directory to write schema files into. Created if it does not exist.",
    ),
) -> None:
    """Export JSON Schema files for IDE YAML autocompletion.

    Writes two files to DIR:
      datax-rt-component.schema.json   — for component descriptor files (*_node.yaml)
      datax-rt-signal-chain.schema.json — for signal_chain.yaml, enriched with known component IDs
    """
    from datax_rt.component import load_registry

    output.mkdir(parents=True, exist_ok=True)
    component_schema_file = output / _COMPONENT_SCHEMA_FILENAME
    component_schema_file.write_text(json.dumps(component_json_schema(), indent=2))

    registry = load_registry(None)
    chain_schema = enriched_json_schema(registry) if registry else signal_chain_json_schema()
    signal_chain_schema_file = output / _SIGNAL_CHAIN_SCHEMA_FILENAME
    signal_chain_schema_file.write_text(json.dumps(chain_schema, indent=2))

    typer.echo(component_schema_file)
    typer.echo(signal_chain_schema_file)
