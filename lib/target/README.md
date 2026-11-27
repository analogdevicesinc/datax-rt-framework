<!-- doc-type: landing; audience: integrator -->

<!--
Copyright (c) 2026 Analog Devices, Inc.
SPDX-License-Identifier: BSD-3-Clause
-->

# Targets

This directory holds the framework's target descriptors, for integrators who
add or change a target. A target is one subsystem of a SoC on a board,
selected with `DXRT_TARGET=<board>/<soc>/<subsystem>` (or `host`,
`host/<arch>`).

Each SoC has a directory that contains a `soc.yaml`; the directory name is the
SoC name:

```text
lib/target/
  <family>/
    compatibility.yaml    optional family rules
    <soc>/
      soc.yaml            SoC and subsystem descriptor
      compatibility.yaml  optional SoC rules
      CMakeLists.txt      optional target sources
      test_support.cmake  optional test wiring
      <board>/            board directory: board.yaml, board files
```

Packages provide targets the same way, at any depth under their `targets/`
directory. SoC names must be unique across the framework and all discovered
packages.

- [Target Directory Layout](doc/target-directory.rst): the files of a SoC
  directory and a board directory, the CMake contract, flash hooks, board
  files, and Kconfig.
- [SoC YAML Syntax](doc/soc-yaml.rst): the keys of `soc.yaml` and how a SoC
  directory is found.
- [Compatibility YAML Syntax](doc/compatibility-yaml.rst): the rules that
  remove modules from a family, SoC, or subsystem.

## Add a target

To add a target, see the guides in the *Developer Guides* section of the site:
[Add a Target](../../doc/developer-guide/targets/add-a-target.rst), which covers
the framework and the package route.
To check a SoC target after adding it, see
[Verify a SoC Target](../../doc/developer-guide/targets/verify-a-target.rst). The
toolchain variants a `soc.yaml` can name are on the
[Toolchains](../../cmake/toolchains/README.rst) page.
