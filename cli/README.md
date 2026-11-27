<!-- doc-type: landing -->

<!--
Copyright (c) 2026 Analog Devices, Inc.
SPDX-License-Identifier: BSD-3-Clause
-->

# datax-rt

YAML validation and C++ code generation for the DataX-RT signal processing framework.

The Codegen CLI (the `datax-rt` command) validates signal chain and component descriptors and
generates ready-to-build C++ application code. The activated workspace installs it. See the
how-to and the reference below.

## Documentation

The authoritative docs live under [`doc/`](../doc/):

- [Generate and Build an App with the Codegen CLI](../doc/user-guide/cli-guide.rst) — the end-to-end
  workflow, from YAML files to a built and running application.
- [Command-line reference](../doc/reference/cli-reference.md) — every command, flag, and environment
  variable.
- [Signal Chain YAML Syntax](../doc/reference/signal-chain-yaml-syntax.md) — the
  `signal_chain.yaml` schema.
- [Component Descriptor Syntax](../doc/reference/component-yaml-syntax.md) — the component
  (`*_node.yaml`) schema.

## Development

```bash
cd cli             # enter the CLI package
uv sync            # set up the environment
uv run task check  # run lint, type-check, and tests
```

See [`pyproject.toml`](pyproject.toml) (`[tool.taskipy.tasks]`) for the full task list.

Default `pytest`, `uv run task test`, and `uv run task coverage` runs also discover
optional `../packages/*/tests/python` suites in a framework checkout. Standalone CLI
checkouts run only their public tests. Explicit paths or node IDs select only those
tests; for example, `uv run pytest tests/schemas` does not add package tests.
Package tests own hardware-specific fixtures beside their test modules and resolve
them relative to `__file__`. Settings-cache isolation applies to both suites.
