<!-- doc-type: reference; audience: app-developer -->

<!--
Copyright (c) 2026 Analog Devices, Inc.
SPDX-License-Identifier: BSD-3-Clause
-->

# Codegen CLI Reference

```{description}
Commands, arguments, options, exit status, and examples of the datax-rt command
line tool.
```

This page lists the commands of the {term}`Codegen CLI` (`datax-rt`), for application
developers and package authors. The tool validates {term}`signal chain` and component YAML
files, generates C++ source files, exports JSON Schema for IDE autocompletion, and renders
the component catalog documentation. For a walkthrough, see {ref}`cli-guide`. For how it
works, see {ref}`about-codegen`.

Commands that read component descriptors search the places named in
{ref}`package-discovery-cli`.

______________________________________________________________________

## Command Tree

```text
datax-rt [GLOBAL OPTIONS]
  chain
    init        --app-name NAME [--platform PLATFORM]
    validate    FILE
    generate    CHAIN [-o DIR]
    show        CHAIN
  component
    list
    show        ID
    validate    [FILE]...
    docs        [PATH]... [-o DIR] [-t TEMPLATE_DIR]
  schema
    export      [-o DIR]
  package
    docs        --source DIR [-o DIR] [-b BUILDER] [-W]
```

______________________________________________________________________

## Global Options

| Option                 | Type | Default | Description                                                              |
| ---------------------- | ---- | ------- | ------------------------------------------------------------------------ |
| `--version`            | flag | off     | Print the tool version and exit.                                         |
| `-v`, `--verbose`      | flag | off     | Enable debug logging to stderr. Overrides {envvar}`DXRT_LOG_LEVEL`.      |
| `--install-completion` | flag | off     | Install shell tab-completion for the current shell.                      |
| `--show-completion`    | flag | off     | Print the completion script for the current shell without installing it. |
| `--help`               | flag | off     | Show help and exit. Available on every command and sub-command.          |

Running `datax-rt` (or any command group) with no arguments prints its help.

______________________________________________________________________

## Exit Status

Every command follows these exit codes. The command entries below list what is specific to
each command.

| Code | Meaning                                                                                             |
| ---- | --------------------------------------------------------------------------------------------------- |
| `0`  | The command succeeded.                                                                              |
| `1`  | The command ran and reported a failure, such as a validation error or an existing output directory. |
| `2`  | The command line is invalid: an unknown option, a missing argument, or a path that does not exist.  |

______________________________________________________________________

## Commands

Every command entry has the same blocks: synopsis, purpose, arguments, options, exit
status, and an example. A block that does not apply says so.

### `chain init`

**Synopsis:** `datax-rt chain init --app-name NAME [--platform PLATFORM]`

**Purpose:** Creates a new signal chain project. Writes a `signal_chain.yaml` pre-filled with
the given name and platform into a directory named after `--app-name`. The directory is placed
under `DATAX_RT_FRAMEWORK_WORKSPACE/apps` when that environment variable is set, otherwise
under the current working directory. The written file is a skeleton: replace its `<id>`,
`<role>`, and `<target>` placeholders and add nodes before validating it.

**Arguments:** None.

**Options:**

| Option                | Type   | Default    | Description                                                                               |
| --------------------- | ------ | ---------- | ----------------------------------------------------------------------------------------- |
| `--app-name NAME`     | string | (required) | Application name. Used as the output directory name and as `name` in `signal_chain.yaml`. |
| `--platform PLATFORM` | enum   | `zephyr`   | Target platform. One of: `zephyr`, `bm`, `posix`, `noos`.                                 |

**Exit status:** `0` when the file is written. `1` when the output directory already exists.

**Example:**

```bash
datax-rt chain init --app-name my-app --platform posix
```

______________________________________________________________________

### `chain validate`

**Synopsis:** `datax-rt chain validate FILE`

**Purpose:** Validates a single signal chain YAML file. Checks the file against the schema and
then runs semantic validation (component references, parameter constraints, target assignment,
platform/architecture compatibility, topology ordering, and dataflow dtype compatibility).
Prints
`OK   FILE` on success. On failure, prints `FAIL FILE` with detailed error messages to stderr.

**Arguments:**

| Argument | Type | Required | Description                         |
| -------- | ---- | -------- | ----------------------------------- |
| `FILE`   | path | Yes      | Path to a `signal_chain.yaml` file. |

**Options:** None.

**Exit status:** `0` when the file is valid. `1` when the file is missing, is not a file, or fails
validation.

**Example:**

```bash
datax-rt chain validate my-app/signal_chain.yaml
```

```text
OK   my-app/signal_chain.yaml
```

______________________________________________________________________

### `chain generate`

**Synopsis:** `datax-rt chain generate [OPTIONS] CHAIN`

**Purpose:** Validates the signal chain, resolves all component references, and writes
generated output files. No files are written if validation fails. Prints the number of
generated files and their paths.

Output is written under the root output directory, which is resolved as follows:

1. `--output DIR` if provided.
2. `DATAX_RT_FRAMEWORK_WORKSPACE/apps` if the environment variable is set.
3. The grandparent directory of the chain file (`CHAIN/../..`).

Below the root, the application directory is named after the chain's `name`
(`<root>/<chain-name>/`). It holds application-level files and one subdirectory per target
(`<chain-name>_<target-id>/`).

**Arguments:**

| Argument | Type | Required | Description                                                     |
| -------- | ---- | -------- | --------------------------------------------------------------- |
| `CHAIN`  | path | Yes      | Path to the `signal_chain.yaml` file. Must exist and be a file. |

**Options:**

| Option               | Type | Default             | Description                                |
| -------------------- | ---- | ------------------- | ------------------------------------------ |
| `-o`, `--output DIR` | path | (resolved as above) | Root output directory for generated files. |

**Exit status:** `0` when the files are written. `1` when validation or generation fails. `2` when
`CHAIN` does not exist or is a directory.

**Example:**

```bash
datax-rt chain generate my-app/signal_chain.yaml -o build/apps
```

______________________________________________________________________

### `chain show`

**Synopsis:** `datax-rt chain show CHAIN`

**Purpose:** Loads and validates the chain, runs every pipeline pass (reference resolution,
parameter injection, target defaulting, IIO resolution, compatibility checks), then
pretty-prints the fully resolved model to the console. It shows how chain- and
component-level defaults, target assignment, and IIO configuration are resolved before
code is generated.

**Arguments:**

| Argument | Type | Required | Description                                                     |
| -------- | ---- | -------- | --------------------------------------------------------------- |
| `CHAIN`  | path | Yes      | Path to the `signal_chain.yaml` file. Must exist and be a file. |

**Options:** None.

**Exit status:** `0` when the chain is valid and printed. `1` when validation fails. `2` when
`CHAIN` does not exist or is a directory.

**Example:**

```bash
datax-rt chain show my-app/signal_chain.yaml
```

______________________________________________________________________

### `component list`

**Synopsis:** `datax-rt component list`

**Purpose:** Lists all available components. Displays a table
with the columns ID, Type, Role, and Source. Role is inferred from each component's `dataflow`
block (`source`, `process`, `sink`, or `any`). Prints `No components found.` when the
registry is empty.

**Arguments:** None.

**Options:** None.

**Exit status:** `0` on success, including an empty registry. `1` when a search path cannot be read.

**Example:**

```bash
datax-rt component list
```

______________________________________________________________________

### `component show`

**Synopsis:** `datax-rt component show ID`

**Purpose:** Displays full details for a single component: identity and source path, signal
dataflow (input/output dtypes), parameter definitions (types, defaults, required flag,
validation constraints), parameter groups, mutual-exclusion sets, template arguments and
aliases, and build metadata (class name, CMake module, header). If the ID is not found,
prints similar component names.

**Arguments:**

| Argument | Type   | Required | Description                                             |
| -------- | ------ | -------- | ------------------------------------------------------- |
| `ID`     | string | Yes      | Component ID to look up (as shown by `component list`). |

**Options:** None.

**Exit status:** `0` when the component is found. `1` when the ID is not found.

**Example:**

```bash
datax-rt component show gain
```

______________________________________________________________________

### `component validate`

**Synopsis:** `datax-rt component validate [FILE]...`

**Purpose:** Validates one or more component YAML files against the component schema. Prints
`OK   FILE` or `FAIL FILE` per file. Glob patterns (for example `lib/modules/**/*_node.yaml`)
are expanded by the CLI itself when the shell does not expand them, so a quoted pattern works
at any directory depth.

**Arguments:**

| Argument | Type      | Required | Description                                   |
| -------- | --------- | -------- | --------------------------------------------- |
| `FILE`   | path list | Yes      | One or more component YAML files to validate. |

**Options:** None.

**Exit status:** `0` when every file is valid. `1` when any file fails, when a pattern matches no
file, or when no file is given.

**Example:**

```bash
datax-rt component validate "lib/modules/**/*_node.yaml"
```

______________________________________________________________________

### `component docs`

**Synopsis:** `datax-rt component docs [OPTIONS] [PATH]...`

**Purpose:** Discovers component YAML descriptors and renders Markdown documentation: one
reference page per component plus a catalog index, using Jinja2 templates. This command
produces the auto-generated component catalog under `doc/autogen/components`. Prints the
number of generated files.

**Arguments:**

| Argument | Type      | Required | Description                                                                                                              |
| -------- | --------- | -------- | ------------------------------------------------------------------------------------------------------------------------ |
| `PATH`   | path list | No       | Directories to search for component YAML files. Defaults to the descriptor search order in {ref}`package-discovery-cli`. |

**Options:**

| Option                     | Type | Default                  | Description                                                                          |
| -------------------------- | ---- | ------------------------ | ------------------------------------------------------------------------------------ |
| `-o`, `--output DIR`       | path | `doc/autogen/components` | Output directory for the generated Markdown files.                                   |
| `-t`, `--template-dir DIR` | path | (built-in templates)     | Custom Jinja2 template directory that overlays the built-in documentation templates. |

**Exit status:** `0` when the files are written. `1` when no `PATH` is given and no framework root is
configured.

**Example:**

```bash
datax-rt component docs -o doc/autogen/components
```

______________________________________________________________________

### `schema export`

**Synopsis:** `datax-rt schema export [OPTIONS]`

**Purpose:** Exports JSON Schema files for IDE YAML autocompletion. Writes two files to the
output directory and prints their paths:

- `datax-rt-component.schema.json` for component descriptor files (`*_node.yaml`).
- `datax-rt-signal-chain.schema.json` for `signal_chain.yaml`, enriched with known component
  IDs from the registry when the registry is available.

**Arguments:** None.

**Options:**

| Option               | Type | Default    | Description                                                         |
| -------------------- | ---- | ---------- | ------------------------------------------------------------------- |
| `-o`, `--output DIR` | path | `schemas/` | Directory to write schema files into. Created if it does not exist. |

**Exit status:** `0` when both files are written.

**Example:**

```bash
datax-rt schema export -o schemas
```

```text
schemas/datax-rt-component.schema.json
schemas/datax-rt-signal-chain.schema.json
```

To use the schemas in VS Code, install the Red Hat YAML extension and map the files in
`.vscode/settings.json`. The paths are relative to the workspace folder:

```json
{
  "yaml.schemas": {
    "./schemas/datax-rt-component.schema.json": ["**/*_node.yaml"],
    "./schemas/datax-rt-signal-chain.schema.json": ["**/signal_chain.yaml"]
  },
  "yaml.validate": true,
  "yaml.completion": true,
  "yaml.hover": true
}
```

______________________________________________________________________

### `package docs`

**Synopsis:** `datax-rt package docs --source DIR [OPTIONS]`

**Purpose:** Builds the standalone documentation of one extension package. Requires the
optional `docs` extra (`datax-rt[docs]`) and ADI doctools, which `doc/requirements-doc.txt`
installs; the command stops with an error when doctools is missing.

**Arguments:** None.

**Options:**

| Option                       | Type   | Default                | Description                        |
| ---------------------------- | ------ | ---------------------- | ---------------------------------- |
| `--source DIR`               | path   | (required)             | Package root to document.          |
| `-o`, `--output DIR`         | path   | `build/docs/<package>` | Build directory.                   |
| `-b`, `--builder NAME`       | string | `html`                 | Sphinx builder name.               |
| `-W`, `--warnings-as-errors` | flag   | off                    | Fail the build on Sphinx warnings. |

**Exit status:** The exit status of the Sphinx build. `1` when the documentation cannot be set up,
for example when doctools is missing, or when the package has no README and no docs directory.
`2` when `--source` is not a directory or its manifest or layout is invalid.

**Example:**

```bash
datax-rt package docs --source packages/acme -W
```

______________________________________________________________________

## Environment Variables

The Codegen CLI reads the variables listed in {doc}`environment-variables`. The ones that
matter most are {envvar}`DATAX_RT_FRAMEWORK_ROOT`, {envvar}`DATAX_RT_FRAMEWORK_WORKSPACE`,
{envvar}`DXRT_EXTRA_MODULES`, {envvar}`DXRT_EXTRA_TARGETS`, and {envvar}`DXRT_LOG_LEVEL`.

The package also installs `dxrt-resolve-build`, the internal resolver that CMake calls during
configuration. It is not meant for direct use.

______________________________________________________________________

## Related

- [Signal Chain YAML Syntax](signal-chain-yaml-syntax.md): the format that `chain` commands read.
- [Component YAML Syntax](component-yaml-syntax.md): the format that `component` commands read.
- {doc}`package-descriptors/package-discovery`: where the Codegen CLI reads package descriptors.
