<!-- doc-type: reference; audience: app-developer -->

<!--
Copyright (c) 2026 Analog Devices, Inc.
SPDX-License-Identifier: BSD-3-Clause
-->

# Signal Chain YAML Syntax

```{description}
Keys of a signal chain file: targets, chains, nodes, links, and the rules by
which link profiles are selected.
```

This page lists the keys of a {term}`signal chain` file, for application developers who
write one. A signal chain file declares an application's processing topology: which hardware
targets are involved, which signal chains run on them, and how component nodes are
ordered within each chain.

All signal chain files are validated against a versioned schema (`StrictModel` base)
which rejects unknown keys at every level.

______________________________________________________________________

## Top-Level Structure

```yaml
version:
name:
platform:
description:
settings:
targets:
chains:
links:
```

| Key           | Type                         | Required | Default   | Description                                                    |
| ------------- | ---------------------------- | -------- | --------- | -------------------------------------------------------------- |
| `version`     | string                       | No       | `"1.0.0"` | Schema version. Must match `^1(\.\d+(\.\d+)?)?$`.              |
| `name`        | string                       | Yes      | None      | Application name. Used as the generated app directory name.    |
| `platform`    | Platform                     | Yes      | None      | Target platform.                                               |
| `description` | string                       | No       | None      | Human-readable description.                                    |
| `settings`    | [Settings](#settings)        | No       | None      | Application-level settings.                                    |
| `targets`     | list\[[Target](#targets)\]   | Yes      | None      | Execution targets (min 1).                                     |
| `chains`      | list\[[Chain](#chains)\]     | Yes      | None      | Signal processing chains (min 1).                              |
| `links`       | list\[[Link entry](#links)\] | No       | `[]`      | Inter-target link overrides. Omit to use SoC profile defaults. |

### Validation Rules

- Exactly one target must have `role: parent`.
- All target `id` values must be unique.
- All chain `id` values must be unique.
- Any `target` reference in a chain or node must match a declared target `id`.

______________________________________________________________________

## Shared Types

### ID

All identifier fields (target `id`, chain `id`, node `id`, parameter keys)
share the same constraints:

- Pattern: `^[a-z][a-z0-9-]*$`
- Max length: 128 characters

The top-level `name` field is a free-form string and is **not** constrained by
this pattern.

### Platform

| Value    | Description      |
| -------- | ---------------- |
| `zephyr` | Zephyr RTOS      |
| `noos`   | No-OS bare-metal |
| `bm`     | Bare-metal       |
| `posix`  | POSIX / Linux    |

______________________________________________________________________

## `version`

Schema version identifier. Selects the parser and validation rules.

Accepted forms: `"1"`, `"1.0"`, `"1.0.0"` (any string matching `^1(\.\d+(\.\d+)?)?$`).

Defaults to `"1.0.0"` if omitted.

______________________________________________________________________

## `settings`

Optional application-level settings block.

```yaml
settings:
  log-level: INF
```

| Key         | Type     | Required | Default | Description                  |
| ----------- | -------- | -------- | ------- | ---------------------------- |
| `log-level` | LogLevel | No       | `INF`   | Runtime log verbosity level. |

### LogLevel Values

| Name   | Value | Description        |
| ------ | ----- | ------------------ |
| `NONE` | 0     | No logging         |
| `ERR`  | 1     | Errors only        |
| `WRN`  | 2     | Warnings and above |
| `INF`  | 3     | Informational      |
| `DBG`  | 4     | Debug              |

The field accepts either the name (string) or integer value. `null` is rejected.

______________________________________________________________________

## `targets`

An ordered list of execution targets. Each entry declares a hardware cluster
participating in this application.

```yaml
targets:
  - id: cpu
    role: parent
    target: acme_evk/acme100/cpu
    iio: true
  - id: dsp
    role: child
    target: acme_evk/acme100/dsp
```

The `acme_evk/acme100/...` identifiers are placeholders. Use a target
identifier provided by the framework or by a discovered package (see {ref}`package-discovery`).

| Key        | Type       | Required | Default | Description                                                                  |
| ---------- | ---------- | -------- | ------- | ---------------------------------------------------------------------------- |
| `id`       | ID         | Yes      | None    | Cluster identifier. Referenced by chains and nodes.                          |
| `role`     | TargetRole | Yes      | None    | `parent` or `child`.                                                         |
| `target`   | string     | Yes      | None    | Hardware target identifier string (for example `acme_evk/acme100/m0`).       |
| `platform` | Platform   | No       | None    | Platform of this target. Overrides the top-level `platform` for this target. |
| `iio`      | bool       | No       | None    | Set to `true` to enable an IIO tap on this target. See [IIO](#iio) below.    |

### TargetRole Values

| Value    | Description                            |
| -------- | -------------------------------------- |
| `parent` | Primary execution target.              |
| `child`  | Secondary/peripheral execution target. |

Exactly one target in the list must have `role: parent`.

### IIO

Setting `iio: true` on a target enables an IIO tap, attaching an IIO sink so the
chain's data can be streamed out over the IIO subsystem. Users only write the
boolean form:

```yaml
targets:
  - id: mcu
    role: parent
    target: acme_evk/acme100/m0
    iio: true
```

The remaining IIO configuration (sink class, header, CMake module, and sink
parameters) is resolved automatically from the component registry by the
`resolve_iio_config` pass during validation and generation. `iio: false` (or
omitting the field) does not disable IIO when a node on that target uses the
CMake module `iio`, `iio_core`, `iio_source`, or `iio_sink`: the pass then
enables IIO for the target with the default settings.

______________________________________________________________________

## `chains`

An ordered list of signal processing chains. Each chain owns an ordered sequence of
nodes whose data flows from source through processing nodes to sink.

```yaml
chains:
  - id: main-chain
    target: dsp
    parameters:
      sample-rate: 48000.0
    nodes:
      - ...
```

| Key          | Type                         | Required | Default | Description                                                         |
| ------------ | ---------------------------- | -------- | ------- | ------------------------------------------------------------------- |
| `id`         | ID                           | Yes      | None    | Unique chain identifier.                                            |
| `target`     | ID                           | No       | None    | Default target for all nodes in this chain.                         |
| `parameters` | dict[string, any]            | No       | None    | Chain-level parameter defaults; node-level parameters override.     |
| `nodes`      | list\[[Node](#chainsnodes)\] | Yes      | None    | Ordered node list (min 1). Signal flows source to sink by position. |

### Chain Validation Rules

- Node `id` values must be unique within a chain.
- Chain-level `parameters` are merged into each node that declares matching parameter
  IDs in its component specification. Node-level values take precedence.

______________________________________________________________________

## `chains[].nodes`

An ordered list of component instances. Signal flow is determined by position --
sources first, sinks last. There is no explicit connections block.

```yaml
nodes:
  - id: adc-source
    parameters:
      channels: 2
  - id: gain-stage
    target: cpu
    parameters:
      gain-db: 6.0
  - id: dac-sink
```

| Key          | Type                | Required | Default | Description                                                     |
| ------------ | ------------------- | -------- | ------- | --------------------------------------------------------------- |
| `id`         | ID                  | Yes      | None    | Component identifier. Must resolve to a registered component.   |
| `target`     | ID                  | No       | None    | Per-node target override. Takes precedence over chain `target`. |
| `parameters` | dict[ParamKey, any] | No       | None    | Parameter key-value pairs passed to the component.              |

### Node `id` Resolution

The node `id` is resolved against the component registry. It identifies which
component type to instantiate -- there is no separate `type` field. If the `id`
does not match any registered component, validation fails with suggestions for
similar identifiers.

### Parameter Keys

Node parameter keys must match `^[a-z][a-z0-9_-]*$` (the ID pattern, which also allows
underscores), max 128 characters.

______________________________________________________________________

## Target Resolution

A node's effective target is resolved in this order:

1. **Node-level `target`** -- if set, used directly.
2. **Chain-level `target`** -- applies to all nodes that do not set their own.
3. If neither is set, validation fails with an error.

______________________________________________________________________

## `links`

An optional list of inter-target link overrides. When omitted, the link resolver
selects a link profile from the SoC's `soc.yaml` for each parent-child target
pair. Selection is automatic only when the two targets share exactly one link
profile; if they share several, generation stops and you must name one with
`use:` (see [Link Profile Auto-Selection](#link-profile-auto-selection)).

Use `links:` to pin a profile when the choice is ambiguous, or to tune per-link /
per-endpoint settings.

```yaml
links:
  - between: [cpu, dsp]
    use: uart                       # optional: pin a specific link profile id
    settings:
      handshake-timeout-ms: 30000   # override link-level settings
    endpoints:
      cpu:
        settings:
          device: iio_uart
      dsp:
        ports:
          io:
            baud: 921600
```

| Key         | Type                              | Required | Default | Description                                                                   |
| ----------- | --------------------------------- | -------- | ------- | ----------------------------------------------------------------------------- |
| `between`   | [target-id, target-id]            | Yes      | None    | The two target IDs connected by this link. Order does not matter.             |
| `use`       | string                            | No       | None    | Pin a link profile by its `id` in `soc.yaml`. Required if several are shared. |
| `settings`  | dict[string, any]                 | No       | `{}`    | Link-level setting overrides merged over descriptor defaults and SoC profile. |
| `endpoints` | dict[target-id, EndpointOverride] | No       | `{}`    | Per-endpoint overrides. Keys must be one of the `between` target IDs.         |

### `links[].endpoints`

Each entry overrides settings for one side of the link.

| Key        | Type                           | Required | Default | Description                                                                       |
| ---------- | ------------------------------ | -------- | ------- | --------------------------------------------------------------------------------- |
| `settings` | dict[string, any]              | No       | `{}`    | Endpoint-level setting overrides.                                                 |
| `use`      | string                         | No       | None    | Pin a link profile for this endpoint. Takes precedence over the link-level `use`. |
| `ports`    | dict\[slot-id, dict[str,any]\] | No       | `{}`    | Per-port-slot setting overrides. Keyed by slot name.                              |

### Link Profile Auto-Selection

For each parent-child pair (or each `between` pair, when `links:` is given), the
resolver intersects the link profiles declared in `soc.yaml` under each target's
subsystem `links:` list. Two profiles match when they have the same `id` and link
descriptor and their port transports agree.

- **One match:** it is used.
- **Several matches:** generation stops with
  `ambiguous link profiles [...] — specify 'use:' to select one`. Add a `links:`
  entry with `use:` naming one of them. For example, two `host` targets share
  `usb-cdc`, `uart`, `tcp` and `in-process`, so a `links:` entry with
  `use: in-process` is required.
- **No match:** generation stops with `no common link profile`. Automatic
  selection skips on-chip link profiles between targets on different SoCs.
- **No profiles at all:** a single-target chain, or a chain with no `links:`
  block where no target declares any profile, uses a local in-process link and
  needs none.

Profile settings are layered in this order (last wins):

1. Link descriptor defaults (`parameters.definitions[].default`)
2. SoC profile `settings:` block
3. App `links[].settings`
4. App `links[].endpoints.<id>.settings`

______________________________________________________________________

## Minimal Example

The target identifiers are placeholders; replace them with targets available in
your build.

```yaml
version: "1.0"
name: my-dsp-app
platform: zephyr
description: "Simple DSP signal chain."

settings:
  log-level: INF

targets:
  - id: cpu
    role: parent
    target: acme_evk/acme100/cpu
    iio: true
  - id: dsp
    role: child
    target: acme_evk/acme100/dsp

chains:
  - id: main-chain
    target: dsp
    parameters:
      sample-rate: 8000.0
    nodes:
      - id: sinewave
        parameters:
          frequency: 100.0
      - id: biquad
        parameters:
          filter-type: lowpass
          frequency: 200.0
      - id: gain
        target: cpu
        parameters:
          scale-linear: 2.0
```

______________________________________________________________________

## Related

- [Component YAML Syntax](component-yaml-syntax.md): the descriptors that node ids resolve to.
- [`datax-rt` Command Line](cli-reference.md): `chain validate` and `chain generate`.
- [Target Resolution](target-descriptors/target-resolution.rst): how the build resolves a target identifier.
