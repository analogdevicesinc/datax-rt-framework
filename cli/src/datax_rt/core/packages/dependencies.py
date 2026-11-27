# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Expansion of selected packages through their declared package dependencies."""

from __future__ import annotations

from typing import TYPE_CHECKING

from .errors import MissingPackageDependencyError, PackageDependencyCycleError

if TYPE_CHECKING:
    from collections.abc import Iterable

    from .identifiers import PackageName
    from .package import Package


class DependencyResolver:
    """Walks the dependency graph of selected packages over a fixed set of available ones."""

    def __init__(self, available_packages: Iterable[Package]) -> None:
        self._available: dict[PackageName, Package] = {}
        for package in available_packages:
            previous = self._available.get(package.name)
            if previous is not None and previous.root != package.root:
                raise MissingPackageDependencyError(
                    f"Multiple available providers found for package '{package.name}'."
                )
            self._available[package.name] = package
        self._selected: dict[PackageName, Package] = {}
        self._visiting: list[PackageName] = []

    def resolve(self, roots: Iterable[Package]) -> tuple[Package, ...]:
        """Return *roots* and their transitive dependencies, dependencies first.

        Raises:
            MissingPackageDependencyError: A selected package or dependency is not available.
            PackageDependencyCycleError: The dependency graph contains a cycle.
        """
        self._selected = {}
        self._visiting = []
        selected_roots: dict[PackageName, Package] = {}
        for root in roots:
            previous = selected_roots.get(root.name)
            if previous is not None and previous.root != root.root:
                raise MissingPackageDependencyError(
                    f"Multiple selected providers found for package '{root.name}'."
                )
            selected_roots[root.name] = root
        for root in sorted(selected_roots.values(), key=lambda package: package.name):
            self._visit(root)
        return tuple(self._selected.values())

    def _visit(self, package: Package) -> None:
        selected = self._selected.get(package.name)
        if selected is not None:
            if selected.root != package.root:
                raise MissingPackageDependencyError(
                    f"Multiple selected providers found for package '{package.name}'."
                )
            return
        self._reject_cycle(package)
        self._require_available(package)
        self._visiting.append(package.name)
        for name in sorted(package.dependencies):
            dependency = self._available.get(name)
            if dependency is None:
                raise MissingPackageDependencyError(
                    f"Package '{package.name}' requires undiscovered package '{name}'."
                )
            self._visit(dependency)
        self._visiting.pop()
        self._selected[package.name] = package

    def _reject_cycle(self, package: Package) -> None:
        if package.name in self._visiting:
            start = self._visiting.index(package.name)
            cycle = [*self._visiting[start:], package.name]
            raise PackageDependencyCycleError("Package dependency cycle: " + " -> ".join(cycle))

    def _require_available(self, package: Package) -> None:
        indexed = self._available.get(package.name)
        if indexed is None or indexed.root != package.root:
            raise MissingPackageDependencyError(
                f"Selected package '{package.name}' is not in the resolved registry."
            )
