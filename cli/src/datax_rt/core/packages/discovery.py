# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Provider-neutral discovery: which packages exist, and which provider wins on conflict."""

from __future__ import annotations

import logging
from dataclasses import dataclass
from pathlib import Path
from typing import TYPE_CHECKING

from .document import RegistryFile
from .errors import PackageError
from .locations import RegistryLocations
from .manifest import PackageManifest
from .package import PackageLoader

if TYPE_CHECKING:
    from collections.abc import Iterable

    from .identifiers import DiscoverySource
    from .package import Package


_LOG = logging.getLogger("datax_rt.packages")


def _not_a_package_root(subject: str, owner: str, *, hint: str = "") -> PackageError:
    """Return the error for a root that carries none of the markers of a package."""
    message = (
        f"{subject} is not a package root: {owner} has no "
        f"{PackageManifest.FILENAME}, targets/ or modules/CMakeLists.txt."
    )
    return PackageError(f"{message} {hint}" if hint else message)


@dataclass(frozen=True, slots=True)
class DiscoveryInputs:
    """Where to look for packages, in precedence order.

    A *package root* is one package directory. A *package parent* is a directory whose child
    directories are package roots.

    Attributes:
        explicit_package_roots: User-supplied roots; each must look like a package root.
        installed_package_parents: Parents of built-in or workspace packages (lowest tier).
            Immediate children that follow package conventions are package roots; a manifest
            is optional and defaults apply when it is absent.
        workspace_root: Workspace holding ``.dataxrt/packages.json`` and, as candidates, the
            packages in ``packages/``.
        registry_path: Overrides the user registry file.
        include_persistent: Read the workspace and user registry files.
        include_workspace_packages: Read the packages in ``<workspace_root>/packages``. A caller
            that treats them as candidates discovers them in a pass of their own and turns this
            off for the others.
    """

    explicit_package_roots: tuple[Path, ...] = ()
    installed_package_parents: tuple[Path, ...] = ()
    workspace_root: Path | None = None
    registry_path: Path | None = None
    include_persistent: bool = True
    include_workspace_packages: bool = True


class PackageDiscovery:
    """Merges the six discovery tiers into one deterministic package list.

    Tiers are, from highest precedence: explicit, environment, workspace registry, user
    registry, workspace and installed. The workspace tier is the immediate children of
    ``<workspace_root>/packages`` that follow package conventions; nothing is searched recursively.
    A package name found in several tiers resolves to the highest tier, and the lower ones are
    logged as shadowed; two different roots for one name inside a single tier are an error.

    The environment tier and the registry file locations come from *locations*, which defaults
    to :meth:`RegistryLocations.from_environment`. Inject a different ``RegistryLocations`` to
    read other roots, ignore ``DATAX_RT_PACKAGE_PATH`` (a plain ``RegistryLocations()`` carries
    no environment roots) or relocate the registry files.
    """

    def __init__(
        self, inputs: DiscoveryInputs | None = None, locations: RegistryLocations | None = None
    ) -> None:
        self._inputs = inputs or DiscoveryInputs()
        self._locations = locations or RegistryLocations.from_environment()

    def discover(self) -> tuple[Package, ...]:
        """Return the winning package for every name, sorted by name.

        Raises:
            PackageError: A source is unreadable, malformed, or has conflicting providers.
        """
        resolved: dict[str, Package] = {}
        for tier in self._tiers():
            for name, package in tier.items():
                winner = resolved.setdefault(name, package)
                if winner.root != package.root:
                    _LOG.info(
                        "package '%s' at %s shadows the one at %s", name, winner.root, package.root
                    )
        return tuple(sorted(resolved.values(), key=lambda item: item.name))

    def _tiers(self) -> list[dict[str, Package]]:
        return [
            self._explicit_tier(),
            self._environment_tier(),
            self._registry_tier(self._workspace_file(), "workspace registry"),
            self._registry_tier(self._user_file(), "user registry"),
            self._workspace_tier(),
            self._installed_tier(),
        ]

    def _explicit_tier(self) -> dict[str, Package]:
        packages = self._from_roots(self._inputs.explicit_package_roots, "explicit")
        return self._tier(packages, "explicit")

    def _environment_tier(self) -> dict[str, Package]:
        packages = self._from_roots(self._locations.environment_package_roots, "environment")
        return self._tier(packages, "environment")

    def _registry_tier(self, path: Path | None, source: DiscoverySource) -> dict[str, Package]:
        return self._tier(self._from_registry(path, source), source)

    def _workspace_tier(self) -> dict[str, Package]:
        workspace = self._inputs.workspace_root
        if workspace is None or not self._inputs.include_workspace_packages:
            return {}
        packages = self._from_parents((workspace / "packages",), "workspace")
        return self._tier(packages, "workspace")

    def _installed_tier(self) -> dict[str, Package]:
        packages = self._from_parents(self._inputs.installed_package_parents, "installed")
        return self._tier(packages, "installed")

    def _workspace_file(self) -> Path | None:
        if not self._inputs.include_persistent:
            return None
        return self._locations.workspace_registry(self._inputs.workspace_root)

    def _user_file(self) -> Path | None:
        if not self._inputs.include_persistent:
            return None
        return self._locations.user_registry(self._inputs.registry_path)

    def _from_roots(self, paths: Iterable[Path], source: DiscoverySource) -> list[Package]:
        loader = PackageLoader(source)
        packages: list[Package] = []
        for path in paths:
            candidate = path.expanduser()
            if not candidate.is_dir():
                raise PackageError(f"Package root '{candidate}' from {source} is not a directory")
            if not self._looks_like_package(candidate):
                raise _not_a_package_root(
                    f"'{candidate}' from {source}",
                    "it",
                    hint="List each package directory, not a directory that contains packages.",
                )
            packages.append(loader.load(candidate))
        return packages

    def _from_parents(self, paths: Iterable[Path], source: DiscoverySource) -> list[Package]:
        loader = PackageLoader(source)
        packages: list[Package] = []
        for path in paths:
            candidate = path.expanduser()
            if candidate.is_dir():
                packages.extend(
                    loader.load(child)
                    for child in sorted(candidate.iterdir())
                    if child.is_dir() and self._looks_like_package(child)
                )
        return packages

    def _from_registry(self, path: Path | None, source: DiscoverySource) -> list[Package]:
        if path is None:
            return []
        loader = PackageLoader(source)
        packages: list[Package] = []
        for entry in RegistryFile(path).read().entries:
            root = Path(entry.root).expanduser()
            if not root.is_dir():
                raise PackageError(
                    f"Package '{entry.name}' from {source} has a missing checkout: {root}"
                )
            # The same marker as for an explicit root: a registry that points at a directory
            # containing packages, or at an unrelated one, would otherwise load as a package
            # with default contents and no target or module.
            if not self._looks_like_package(root):
                raise _not_a_package_root(f"Package '{entry.name}' from {source}", str(root))
            package = loader.load(root)
            # Everything else keys on the loaded name, so an entry that names another package
            # would let the registry and the build disagree on which package this is.
            if package.name != entry.name:
                raise PackageError(
                    f"Package '{entry.name}' from {source} is registered at {root}, which "
                    f"provides package '{package.name}'. Fix the entry name or the checkout."
                )
            packages.append(package)
        return packages

    def _looks_like_package(self, candidate: Path) -> bool:
        return (
            (candidate / PackageManifest.FILENAME).exists()
            or (candidate / "targets").is_dir()
            or (candidate / "modules" / "CMakeLists.txt").is_file()
        )

    @staticmethod
    def _tier(packages: list[Package], source: DiscoverySource) -> dict[str, Package]:
        result: dict[str, Package] = {}
        for package in packages:
            previous = result.get(package.name)
            if previous is not None and previous.root != package.root:
                raise PackageError(
                    f"Multiple {source} providers found for package '{package.name}': "
                    f"{previous.root} and {package.root}"
                )
            result[package.name] = package
        return result
