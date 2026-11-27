# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Package manifests, registries, registry documents and provider-neutral discovery.

The public surface has three tiers, all importable from this package:

- Consumer API: ``load_package``, ``discover_packages``, ``discover_registry``,
  ``resolve_package_dependencies``, ``read_registry`` and ``write_registry``, with the
  ``Package``, ``DiscoveryInputs``, ``Registry`` and ``PackageError`` they use.
- Extension API: ``PackageLoader``, ``PackageDiscovery``, ``DependencyResolver``,
  ``RegistryFile`` and ``RegistryLocations``. Each function above is a one-line wrapper over one
  of these; embedders construct them directly. ``RegistryLocations`` carries the environment
  package roots and registry file paths: ``RegistryLocations.from_environment()`` (the default)
  reads ``DATAX_RT_PACKAGE_PATH``, a plain ``RegistryLocations()`` has no environment roots, and
  ``dataclasses.replace`` supplies explicit ones; pass it as ``locations=`` to the discover
  functions.
- Data model and errors: the remaining names describe values and failures that appear in the
  signatures above. ``Registry`` also holds optional build integrations, variables and defaults;
  its ``to_json`` and ``write`` methods encode the resolved result for configure-time consumers.
  ``RegistryDocument`` and ``RegistryFile`` instead persist package registration inputs.

Helpers such as ``Extras``, ``DescriptorInventory`` and ``ManifestReader`` are implementation
details of their modules and are not part of the supported surface.
"""

from __future__ import annotations

from typing import TYPE_CHECKING

from .dependencies import DependencyResolver
from .discovery import DiscoveryInputs, PackageDiscovery
from .document import RegistryDocument, RegistryEntry, RegistryFile
from .errors import (
    MissingPackageDependencyError,
    PackageDependencyCycleError,
    PackageError,
)
from .identifiers import DiscoverySource, PackageName, PackageRoot
from .layout import PackageLayout
from .locations import RegistryLocations
from .manifest import PackageManifest, PackageProvides
from .package import Package, PackageLoader
from .registry import Registry

if TYPE_CHECKING:
    from collections.abc import Iterable
    from pathlib import Path

__all__ = [
    "DependencyResolver",
    "DiscoveryInputs",
    "DiscoverySource",
    "MissingPackageDependencyError",
    "Package",
    "PackageDependencyCycleError",
    "PackageDiscovery",
    "PackageError",
    "PackageLayout",
    "PackageLoader",
    "PackageManifest",
    "PackageName",
    "PackageProvides",
    "PackageRoot",
    "Registry",
    "RegistryDocument",
    "RegistryEntry",
    "RegistryFile",
    "RegistryLocations",
    "discover_packages",
    "discover_registry",
    "load_package",
    "read_registry",
    "resolve_package_dependencies",
    "write_registry",
]


def read_registry(path: Path) -> RegistryDocument:
    """Read a registry file, returning an empty document when it does not exist."""
    return RegistryFile(path).read()


def write_registry(document: RegistryDocument, path: Path) -> Path:
    """Atomically write *document* to *path*, replacing any existing file."""
    return RegistryFile(path).write(document)


def load_package(root: Path, source: DiscoverySource = "explicit") -> Package:
    """Resolve one package root, reading its manifest and layout conventions.

    Raises:
        PackageError: The manifest, a layout path or a package descriptor is invalid.
    """
    return PackageLoader(source).load(root)


def discover_packages(
    inputs: DiscoveryInputs | None = None, *, locations: RegistryLocations | None = None
) -> tuple[Package, ...]:
    """Merge discovery sources by precedence into one deterministic package registry.

    *locations* supplies the environment tier and registry file paths; see
    :class:`PackageDiscovery`.

    Raises:
        PackageError: A source is unreadable, malformed, or has conflicting providers.
    """
    return PackageDiscovery(inputs, locations).discover()


def discover_registry(
    inputs: DiscoveryInputs | None = None, *, locations: RegistryLocations | None = None
) -> Registry:
    """Build the resolved package registry from the same discovery implementation."""
    return Registry.from_packages(discover_packages(inputs, locations=locations))


def resolve_package_dependencies(
    roots: Iterable[Package],
    available_packages: Iterable[Package],
) -> tuple[Package, ...]:
    """Expand selected packages through manifest-declared package dependencies.

    Raises:
        MissingPackageDependencyError: A selected package or dependency is not available.
        PackageDependencyCycleError: The dependency graph contains a cycle.
    """
    return DependencyResolver(available_packages).resolve(roots)
