# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Errors raised while reading package manifests, descriptors and registries."""

from __future__ import annotations


class PackageError(ValueError):
    """Invalid package registry, manifest, descriptor or conflicting package source."""


class MissingPackageDependencyError(PackageError):
    """A selected source package requires an undiscovered package."""


class PackageDependencyCycleError(PackageError):
    """Selected source packages contain a dependency cycle."""
