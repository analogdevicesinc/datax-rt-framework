<!-- doc-type: explanation; audience: contributor -->

<!--
Copyright (c) 2026 Analog Devices, Inc.
SPDX-License-Identifier: BSD-3-Clause
-->

# IIO Components Module

This is a platform agnostic component up until a certain point.
You can enable the IIO Components module (which contains several
components such as: IIOSource, IIOSink - both making use of
an internal IIOExecutor component) on different
platforms (no-OS and bare-metal `bm`, Zephyr, Posix). The `bm` and no-OS
platforms share the same sources.

It's structured to be a subfolder, due to the fact that it is a
module composed of multiple components.

This module has a zephyr wrapper only enabled when the target
platform is Zephyr.
