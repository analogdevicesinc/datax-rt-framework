<!-- doc-type: reference; audience: app-developer -->

<!--
Copyright (c) 2026 Analog Devices, Inc.
SPDX-License-Identifier: BSD-3-Clause
-->

# Component YAML Syntax

```{description}
Keys of a component descriptor: identity, parameters, signal data contract,
C++ template configuration, parameter inheritance, and build integration.
```

This page lists the keys of a {term}`component` descriptor, for developers who write
or review the descriptor of a node, port, or link. A component descriptor
declares all static metadata for a single DataX-RT node: identity, parameters,
signal data contract, C++ template configuration, parameter inheritance, and
build system integration.

All descriptor files are validated against a versioned schema. Unknown top-level keys are
rejected.

______________________________________________________________________

## Top-Level Keys

```yaml
version:
id:
type:
description:

include:
parameters:
requires-peripherals:

dataflow:
build:
template:

port:
link:
```

| Key                    | Type             | Required             | Default | Description                                                      |
| ---------------------- | ---------------- | -------------------- | ------- | ---------------------------------------------------------------- |
| `version`              | string           | No                   | `1.0.0` | Schema version identifier.                                       |
| `id`                   | string           | Yes                  | None    | Unique component identifier.                                     |
| `type`                 | string           | No                   | `node`  | Component kind discriminator.                                    |
| `description`          | string           | No                   | None    | Human-readable description of the component's purpose.           |
| `include`              | list of mappings | No                   | None    | Parameter inheritance from a base component or DTS binding file. |
| `parameters`           | mapping          | No                   | None    | Parameter definitions, groups, and mutual-exclusion constraints. |
| `requires-peripherals` | list of mappings | No                   | `[]`    | Peripherals a node enables, depending on parameter values.       |
| `dataflow`             | mapping          | No                   | None    | Signal dtype contract declaring the node's topological role.     |
| `build`                | mapping          | No                   | Derived | C++ class name, CMake module, header, and Zephyr integration.    |
| `template`             | mapping          | No                   | None    | C++ template parameter declaration for generic nodes.            |
| `port`                 | mapping          | Yes for `type: port` | None    | Transport and platform declaration of a port.                    |
| `link`                 | mapping          | Yes for `type: link` | None    | Reach, platforms, and port slots of a link.                      |

**Constraints:**

- `template` and `include` are mutually exclusive. A descriptor must not declare both.
- `port` is allowed only with `type: port`, and `link` only with `type: link`.

______________________________________________________________________

## `version`

Schema version identifier. Must match the pattern `^1(\.\d+(\.\d+)?)?$`.

```yaml
version: "1.0.0"
```

Valid values: `"1"`, `"1.0"`, `"1.0.0"`, `"1.1"`, `"1.2.3"`.

______________________________________________________________________

## `id`

Unique identifier for the component.

**Format:** Must match `^[a-z][a-z0-9-]*$`. Maximum length 128 characters.

```yaml
id: gain
```

______________________________________________________________________

## `type`

Component kind discriminator. Defaults to `node`.

```yaml
type: node
```

| Value  | Description                                                |
| ------ | ---------------------------------------------------------- |
| `node` | A signal-processing node component.                        |
| `port` | A transport port descriptor. Requires a `port:` block.     |
| `link` | An inter-target link descriptor. Requires a `link:` block. |

`port` and `link` descriptors may not declare `dataflow` or `template`. They are
used by the link resolver to wire up multi-target applications; they are never
instantiated directly in a chain's `nodes` list.

______________________________________________________________________

## `port`

Required when `type: port`. Declares the transport mechanisms and platforms this
port implementation supports. `Platform` is one of `zephyr`, `bm`, `posix`, or `noos`.

```yaml
type: port
port:
  transports: [uart, usb-cdc]
  platforms: [posix]
```

| Key          | Type               | Required | Default | Description                                                                      |
| ------------ | ------------------ | -------- | ------- | -------------------------------------------------------------------------------- |
| `transports` | list of strings    | Yes      | None    | Transport identifiers this port supports (for example `uart`, `usb-cdc`, `tcp`). |
| `platforms`  | list of `Platform` | Yes      | None    | Platforms on which this port implementation is available.                        |

______________________________________________________________________

## `link`

Required when `type: link`. Declares how two targets are connected and which port
slots each endpoint must fill.

```yaml
type: link
link:
  reach: off-chip
  platforms: [posix, noos]   # optional — omit to allow any platform
  ports: [io]
```

| Key         | Type                    | Required | Default | Description                                                      |
| ----------- | ----------------------- | -------- | ------- | ---------------------------------------------------------------- |
| `reach`     | `on-chip` or `off-chip` | Yes      | None    | Whether the link crosses a chip boundary.                        |
| `platforms` | list of `Platform`      | No       | None    | If set, restricts the platforms on which this link is available. |
| `ports`     | list of strings         | No       | `[]`    | Names of the port slots the link provides.                       |

Link descriptors may also declare `parameters` to expose tuneable settings
(e.g. `handshake-timeout-ms`, `flow-window`) using the standard `parameters`
syntax.

______________________________________________________________________

## `description`

Human-readable text describing the component's purpose. Optional. Whitespace is stripped.

```yaml
description: >
  Linear gain scaling node multiplying input samples
  by a configurable scale factor.
```

______________________________________________________________________

## Signal DType Reference

A closed set of data types used in `dataflow` fields and `template` argument values.

| DType      | Description             |
| ---------- | ----------------------- |
| `float`    | Single precision float  |
| `double`   | Double precision float  |
| `int8_t`   | Signed 8-bit integer    |
| `int16_t`  | Signed 16-bit integer   |
| `int32_t`  | Signed 32-bit integer   |
| `int64_t`  | Signed 64-bit integer   |
| `uint8_t`  | Unsigned 8-bit integer  |
| `uint16_t` | Unsigned 16-bit integer |
| `uint32_t` | Unsigned 32-bit integer |
| `uint64_t` | Unsigned 64-bit integer |

______________________________________________________________________

## Parameter Type Reference

A closed set of data types used in `parameters.definitions[].type`.

### Scalar Types

| Type     | Description             | C++ Type      |
| -------- | ----------------------- | ------------- |
| `string` | Text                    | `std::string` |
| `float`  | Single precision        | `float`       |
| `double` | Double precision        | `double`      |
| `int`    | Signed 32-bit integer   | `int32_t`     |
| `uint`   | Unsigned 32-bit integer | `uint32_t`    |
| `bool`   | Boolean                 | `bool`        |

### Array Types

Array types are formed by appending `_array` to any scalar type.

| Type           | C++ Type                   |
| -------------- | -------------------------- |
| `string_array` | `std::vector<std::string>` |
| `float_array`  | `std::vector<float>`       |
| `double_array` | `std::vector<double>`      |
| `int_array`    | `std::vector<int32_t>`     |
| `uint_array`   | `std::vector<uint32_t>`    |
| `bool_array`   | `std::vector<bool>`        |

______________________________________________________________________

## `parameters`

The `parameters` block contains parameter definitions, optional named groups, and optional
mutual-exclusion constraints.

```yaml
parameters:
  definitions:
    - id: <name>
      type: <param_type>
      default: <default_value>
      description: <text>
      required: <bool>
      read_only: <bool>
      enum: [<val1>, <val2>, ...]
      validation:
        <validator>: <args>
  groups:
    - id: <group-id>
      description: <text>
      params: [<param1>, <param2>]
  mutual-exclusion:
    - [<group1>, <group2>]
```

### `parameters.definitions`

A list of parameter entries. Each entry is discriminated by the `type` field.

#### Common Fields (All Parameter Types)

| Key           | Type   | Required | Default | Description                                                                            |
| ------------- | ------ | -------- | ------- | -------------------------------------------------------------------------------------- |
| `id`          | string | Yes      | None    | Unique parameter name within this component. Must match `^[a-z][a-z0-9-]*$`, max 128.  |
| `type`        | string | Yes      | None    | Parameter type. Must be a scalar or array type from the Parameter Type Reference.      |
| `description` | string | No       | None    | Human-readable description of the parameter's purpose and units.                       |
| `required`    | bool   | No       | `false` | Whether the consumer must supply a value.                                              |
| `read_only`   | bool   | No       | `false` | When `true`, the value is set once at initialization and cannot be changed at runtime. |

#### Scalar Parameter Fields

| Key          | Type    | Required | Default | Description                                                                            |
| ------------ | ------- | -------- | ------- | -------------------------------------------------------------------------------------- |
| `default`    | scalar  | No       | None    | Default value, for all scalar types. Must be valid for the declared `type`.            |
| `enum`       | list    | No       | None    | Exhaustive list of allowed values, for `float`, `double`, `int`, `uint`, and `string`. |
| `validation` | mapping | No       | None    | Validator constraints, for `float`, `double`, `int`, `uint`, and `string`.             |
| `format`     | `hex`   | No       | None    | Value format, for `int` and `uint`.                                                    |

#### Array Parameter Fields

| Key          | Type    | Required | Default | Description                                                             |
| ------------ | ------- | -------- | ------- | ----------------------------------------------------------------------- |
| `default`    | list    | No       | None    | Default value, for all array types. Must be a list of the element type. |
| `validation` | mapping | No       | None    | Validator constraints, for all array types.                             |

**Notes:**

- `bool` parameters support only `default` — no `enum` or `validation`.
- A `default` value on a numeric or string parameter with `enum` must be a member of `enum`.
- Boolean values are rejected as defaults for numeric types.

```yaml
parameters:
  definitions:
    - id: mode
      type: string
      enum: [low, medium, high]
      default: low
    - id: channel
      type: uint
      enum: [0, 1, 2, 3]
      default: 0
```

### `validation`

Validators constrain a parameter's value at instantiation time. The `validation` field is an
object with named constraint fields -- multiple constraints compose with AND logic (all must pass).

```yaml
parameters:
  definitions:
    - id: gain
      type: double
      default: 1.0
      validation:
        bounds: [0.0, 10.0]
        ne: 0.0
    - id: mode
      type: string
      validation:
        one-of: [low, medium, high]
```

#### Numeric Validators

Applicable to `float`, `double`, `int`, `uint`:

| Key           | Type         | Required | Default | Description                                      |
| ------------- | ------------ | -------- | ------- | ------------------------------------------------ |
| `bounds`      | `[min, max]` | No       | None    | Inclusive bounds check -- `[lower, upper]` list. |
| `lt`          | scalar       | No       | None    | Value must be strictly less than this.           |
| `gt`          | scalar       | No       | None    | Value must be strictly greater than this.        |
| `lt-eq`       | scalar       | No       | None    | Value must be less than or equal to this.        |
| `gt-eq`       | scalar       | No       | None    | Value must be greater than or equal to this.     |
| `ne`          | scalar       | No       | None    | Value must not equal this.                       |
| `one-of`      | list         | No       | None    | Value must be one of the listed values.          |
| `multiple-of` | scalar       | No       | None    | Value must be divisible by this.                 |

#### String Validators

Applicable to `string`:

| Key          | Type   | Required | Default | Description                                     |
| ------------ | ------ | -------- | ------- | ----------------------------------------------- |
| `one-of`     | list   | No       | None    | Value must be one of the listed strings.        |
| `ne`         | string | No       | None    | Value must not equal the specified string.      |
| `not-empty`  | `true` | No       | None    | String must not be empty.                       |
| `min-length` | int    | No       | None    | String length must be at least this.            |
| `max-length` | int    | No       | None    | String length must be at most this.             |
| `regex`      | string | No       | None    | String must match the given regular expression. |

#### Array Validators

Applicable to all `*_array` types:

| Key              | Type         | Required | Default | Description                                                                    |
| ---------------- | ------------ | -------- | ------- | ------------------------------------------------------------------------------ |
| `not-empty`      | `true`       | No       | None    | Array must have at least one element.                                          |
| `unique`         | `true`       | No       | None    | All array elements must be unique.                                             |
| `fixed-size`     | int          | No       | None    | Array must have exactly this many elements.                                    |
| `size-gt`        | int          | No       | None    | Array length must be greater than this.                                        |
| `size-lt`        | int          | No       | None    | Array length must be less than this.                                           |
| `element-bounds` | `[min, max]` | No       | None    | Every element must satisfy an inclusive bounds check -- `[lower, upper]` list. |
| `element-one-of` | list         | No       | None    | Every element must be one of the listed values.                                |
| `subset-of`      | list         | No       | None    | Every element must be one of the listed values. Alias for `element-one-of`.    |

### `parameters.groups`

An optional list of named parameter groups. Each group associates a set of parameter names
under a shared logical identity.

| Key           | Type            | Required | Default | Description                                                               |
| ------------- | --------------- | -------- | ------- | ------------------------------------------------------------------------- |
| `id`          | string          | Yes      | None    | Unique group identifier. Must match `^[a-z][a-z0-9-]*$`, max 128.         |
| `description` | string          | No       | None    | Human-readable purpose of the group.                                      |
| `params`      | list of strings | Yes      | None    | Parameter names belonging to this group. Must contain at least one entry. |

**Rules:**

- A parameter may belong to at most one group (enforced by model validation).
- Parameters not assigned to any group are *ungrouped*.
- Nested groups are not supported.

### `parameters.mutual-exclusion`

An optional list of sets, where each set is a list of group IDs. Groups within the same set
are mutually exclusive.

```yaml
parameters:
  mutual-exclusion:
    - [ch-pair, peripheral]
```

**Rules:**

- `mutual-exclusion` requires `groups` to be defined.
- `mutual-exclusion` must not be an empty list (if present, must contain at least one entry).
- A group may appear in at most one mutual-exclusion entry.
- All group names referenced must exist in `groups` (unless `include` is present, in which case
  this check is deferred).
- Each entry is a list of group IDs (must match the `ID` pattern).

______________________________________________________________________

## `template`

Declares C++ template parameters for a generic node.

```yaml
template:
  arguments: [T, U]
  aliases:
    fixed-point:
      T: int32_t
      U: uint32_t
```

| Key         | Type            | Required | Default | Description                                                               |
| ----------- | --------------- | -------- | ------- | ------------------------------------------------------------------------- |
| `arguments` | list of strings | Yes      | None    | Ordered list of template argument names. Must contain at least one entry. |
| `aliases`   | mapping         | No       | None    | Map of alias IDs to argument bindings.                                    |

### `template.arguments`

Each entry is a template argument name. Argument names must match the pattern
`^[A-Z][A-Za-z0-9_]*$` — the same uppercase identifier style accepted by `dataflow` template
references, such as `T` or `SampleType`. Argument names must be unique within the list.

### `template.aliases`

Each key is an alias ID (must match `^[a-z][a-z0-9-]*$`, max 128). Each value is a map of
argument names to DType values.

**Rules:**

- An alias must provide bindings for **all** declared template arguments (no partial bindings).
- Every argument name in a binding must be one of the declared `arguments`.
- Each binding value must be a valid `DType` member (see the Signal DType Reference).
- The `aliases` map, if present, must contain at least one entry.

______________________________________________________________________

## `include`

Imports parameters from an external file and merges them into this component's `parameters`
block.

```yaml
include:
  - path: <relative_path_to_file>
    format: <format_name>
    allow_list: [param1, param2]
  - path: <relative_path_to_other_component.yaml>
```

| Key          | Type            | Required | Default     | Description                                             |
| ------------ | --------------- | -------- | ----------- | ------------------------------------------------------- |
| `path`       | string          | Yes      | None        | Relative path to the source file. Must be non-empty.    |
| `format`     | string          | No       | `component` | Source format. See the source formats table below.      |
| `allow_list` | list of strings | No       | None        | Allowlist -- only these parameters are imported.        |
| `block_list` | list of strings | No       | None        | Blocklist -- these parameters are excluded from import. |

**Source formats:**

| Value                | Description                                |
| -------------------- | ------------------------------------------ |
| `component`          | A DataX-RT component descriptor YAML file. |
| `dts-binding-zephyr` | A Zephyr DTS binding YAML file.            |

**Rules:**

- `allow_list` and `block_list` are mutually exclusive -- at most one may be specified.
- `include` and `template` are mutually exclusive at the top level.

______________________________________________________________________

## `requires-peripherals`

Lists peripherals that the generated devicetree overlay enables, depending on parameter
values. Each entry enables its peripheral when every parameter named in `when` has the given
value.

```yaml
requires-peripherals:
  - when: {i2c-bus: i2c0}
    enable: i2c0
```

| Key      | Type    | Required | Default | Description                                    |
| -------- | ------- | -------- | ------- | ---------------------------------------------- |
| `when`   | mapping | No       | `{}`    | Parameter names and the values they must have. |
| `enable` | string  | Yes      | None    | Peripheral to enable.                          |

______________________________________________________________________

## `dataflow`

Declares the signal dtype contract for the node and determines its topological role in a
signal chain. Values may reference a template argument by name (uppercase-starting identifier
matching `^[A-Z][A-Za-z0-9_]*$`) -- the actual dtype is resolved at instantiation time.

```yaml
dataflow:
  input: [float, int32_t, int16_t]
  output: [float]
```

For a template node:

```yaml
dataflow:
  input: [T]
  output: [T]
```

| Key      | Type                   | Required | Default | Description                             |
| -------- | ---------------------- | -------- | ------- | --------------------------------------- |
| `input`  | list of DType or names | No       | None    | Upstream dtype(s) this node accepts.    |
| `output` | list of DType or names | No       | None    | Dtype(s) this node provides downstream. |

**Role inference:**

| `input`        | `output` | Role        |
| -------------- | -------- | ----------- |
| absent or `[]` | present  | **source**  |
| present        | absent   | **sink**    |
| present        | present  | **process** |
| absent         | absent   | **any**     |

**Rules:**

- Both `input` and `output` are lists.
- Values must be members of the Signal DType set or declared template argument names
  (uppercase-starting identifiers).
- Both fields are optional and may be omitted or set to `null`.

______________________________________________________________________

## `build`

Codegen integration metadata for the component: the C++ class to instantiate, the CMake
module that provides it, the header to include, and optional Zephyr-specific artifacts. The
whole block is optional — every field is derived from the component `id` and source filename
when omitted.

```yaml
build:
  class-name: GainNode
  cmake-module: gain
  header: gain_node.hpp
  zephyr:
    kconfig: ["CONFIG_MY_FEATURE=y"]
    conf: [my.conf]
    overlay: [my.overlay]
```

### `build` Fields

| Key                | Type                                    | Required | Default                       | Description                                                                                                                                                                                                                                                                     |
| ------------------ | --------------------------------------- | -------- | ----------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `class-name`       | string                                  | No       | Derived from `id`             | C++ class name for the node implementation. May be templated, for example `SineWaveNode<SampleType>`.                                                                                                                                                                           |
| `cmake-module`     | string                                  | No       | `id` with `-` replaced by `_` | CMake module providing this component; `<namespace>::<name>` for non-`dxrt` modules.                                                                                                                                                                                            |
| `header`           | string or mapping of platform to string | No       | `<source-stem>.hpp`           | Public header to include for the node, as written in the `#include`. A package node writes `<package-directory>/<path-from-package-root>`; see {ref}`package-layout-include-prefix`. A mapping gives one header per platform; generation fails for a platform without an entry. |
| `factory`          | string                                  | No       | `create`                      | Static factory method name on the class used by the link resolver for port descriptors.                                                                                                                                                                                         |
| `needs-host-id`    | bool                                    | No       | `false`                       | When `true`, the codegen passes the host's `HostId` as the third constructor argument.                                                                                                                                                                                          |
| `needs-iio-server` | bool                                    | No       | `false`                       | When `true`, the codegen passes the target's `IioServer*` as the third constructor argument.                                                                                                                                                                                    |
| `zephyr`           | mapping                                 | No       | None                          | Zephyr-specific integration artifacts. See below.                                                                                                                                                                                                                               |

### Default Derivation

When a field is omitted, the loader fills it in from the descriptor:

- **`class-name`** — `PascalCase(id) + PascalCase(type)`. For `id: gain`, `type: node` this
  yields `GainNode`.
- **`cmake-module`** — the `id` with hyphens replaced by underscores. For `id: iio-sink`
  this yields `iio_sink`. A bare name is linked as `dxrt::<name>`. Modules registered with a
  `NAMESPACE` must be named in full, e.g. `cmake-module: my_package::my_node`.
- **`header`** — the source YAML file's stem with a `.hpp` extension. For
  `gain_node.yaml` this yields `gain_node.hpp`.

### `build.zephyr`

Zephyr-specific integration artifacts, merged in only when generating for the `zephyr`
platform. All file paths are relative to the directory containing the component YAML.

| Key       | Type            | Required | Default | Description                                                        |
| --------- | --------------- | -------- | ------- | ------------------------------------------------------------------ |
| `kconfig` | list of strings | No       | `[]`    | Kconfig entries. Each must match `^CONFIG_[A-Z0-9_]+=.+$`.         |
| `conf`    | list of strings | No       | `[]`    | Zephyr `.conf` configuration files, relative to the component dir. |
| `overlay` | list of strings | No       | `[]`    | Zephyr DTS overlay files, relative to the component dir.           |

______________________________________________________________________

## Related

- [Signal Chain YAML Syntax](signal-chain-yaml-syntax.md): chains that instantiate components.
- [`datax-rt` Command Line](cli-reference.md): `component list`, `component show`, and `schema`.
- [Package Layout](package-descriptors/package-layout.rst): where a package keeps its descriptors.
