# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Resolve build configuration from a target string, platform, and framework root."""

from __future__ import annotations

from dataclasses import replace
from pathlib import Path

from .board import validate_board
from .board_resolution import resolve_zephyr_board
from .compatibility_resolution import resolve_compatibility
from .enums import VALID_PLATFORMS
from .errors import (
    AmbiguousProviderError,
    FrameworkRootNotFoundError,
    InvalidPlatformError,
    UnknownPackageError,
)
from .host import build_arch
from .models import ResolvedBuildConfiguration
from .packages import (
    DiscoveryInputs,
    Package,
    Registry,
    RegistryLocations,
    discover_registry,
    resolve_package_dependencies,
)
from .paths import dedupe_paths
from .target_resolution import (
    resolve_target,
    resolve_toolchain,
    resolve_toolchain_prefix,
    validate_soc_descriptor,
)


def _select_packages(
    available: list[Package],
    target_soc_dir: Path,
    selected_package_ids: list[str] | None,
    framework_package_root: Path,
    workspace_candidates: frozenset[Path],
) -> list[Package]:
    """Select requested package IDs, target provider, and their dependency closure.

    Without requested IDs every package is selected except the candidates: those under the
    framework's ``packages`` directory and the *workspace_candidates* found only through the
    workspace's ``packages`` directory. A candidate takes part when it provides the target or a
    selected package depends on it.
    """
    by_id: dict[str, Package] = {package.name: package for package in available}
    if selected_package_ids is None:
        roots = [
            package
            for package in available
            if not package.root.is_relative_to(framework_package_root)
            and package.root.resolve() not in workspace_candidates
        ]
    else:
        roots = []
        for package_id in sorted(set(selected_package_ids)):
            package = by_id.get(package_id)
            if package is None:
                raise UnknownPackageError(
                    f"Selected package '{package_id}' was not found in the discovered registry."
                )
            roots.append(package)

    owners = [package for package in available if package.provides_target_dir(target_soc_dir)]
    if len(owners) > 1:
        names = ", ".join(package.name for package in owners)
        raise AmbiguousProviderError(f"Selected target is provided by multiple packages: {names}")
    if owners:
        roots.append(owners[0])
    return list(resolve_package_dependencies(roots, available))


def _write_cmake_registry(
    packages: list[Package],
    fingerprint: str,
    target_soc_dir: Path,
    output: Path,
    variables: dict[str, str],
    defaults: dict[str, str],
) -> None:
    """Serialize the resolved packages and build variables for the current target."""
    integrations: dict[Path, dict[str, list[Path]]] = {
        package.root: {"modules": [], "targets": []} for package in packages
    }
    for package in packages:
        if package.modules_dir is not None:
            integrations[package.root.resolve()]["modules"].append(package.modules_dir)
        if (
            package.provides_target_dir(target_soc_dir)
            and (target_soc_dir / "CMakeLists.txt").is_file()
        ):
            integrations[package.root.resolve()]["targets"].append(target_soc_dir)

    Registry(
        tuple(packages),
        fingerprint,
        cmake_integrations=integrations,
        variables=variables,
        defaults=defaults,
    ).write(output)


def _discover_registry(
    framework_root: Path,
    *,
    explicit_package_roots: list[Path] | None,
    environment_package_roots: list[Path] | None,
    installed_package_roots: list[Path] | None,
    workspace_root: Path | None,
    package_registry_path: Path | None,
) -> tuple[Registry, frozenset[Path]]:
    """Discover external, workspace and built-in packages, lowest precedence last.

    Returns the merged registry and the roots of the workspace candidates: packages found only
    through ``<workspace_root>/packages``, not also listed by a higher tier.

    ``environment_package_roots`` keeps the command-line contract: ``None`` (flag omitted) reads
    ``DATAX_RT_PACKAGE_PATH``, an empty list disables the environment tier, and explicit roots
    are used as given. Each state becomes a ``RegistryLocations``; the CMake caller always
    supplies the list (possibly empty), so ``None`` only occurs for direct use. The built-in pass
    carries no environment roots, so it sees only the framework packages, and the workspace pass
    only the packages under ``<workspace_root>/packages``. Both are candidates: they are not
    selected unless they provide the target or another package depends on them.
    """
    # Absent means "not supplied": discovery then reads DATAX_RT_PACKAGE_PATH.
    locations = RegistryLocations.from_environment()
    if environment_package_roots is not None:
        locations = replace(locations, environment_package_roots=tuple(environment_package_roots))
    external = discover_registry(
        DiscoveryInputs(
            explicit_package_roots=tuple(explicit_package_roots or ()),
            installed_package_parents=tuple(installed_package_roots or ()),
            workspace_root=workspace_root,
            registry_path=package_registry_path,
            include_workspace_packages=False,
        ),
        locations=locations,
    )
    built_in = discover_registry(
        DiscoveryInputs(
            installed_package_parents=(framework_root / "packages",),
            include_persistent=False,
        ),
        locations=RegistryLocations(),
    )
    registry = built_in
    candidates: frozenset[Path] = frozenset()
    if workspace_root is not None:
        in_workspace = discover_registry(
            DiscoveryInputs(workspace_root=workspace_root, include_persistent=False),
            locations=RegistryLocations(),
        )
        registry = registry.overridden_by(in_workspace)
        listed = {package.root.resolve() for package in external.packages}
        candidates = frozenset(
            package.root.resolve()
            for package in in_workspace.packages
            if package.root.resolve() not in listed
        )
    return registry.overridden_by(external), candidates


def resolve_build_configuration(
    target: str,
    platform: str,
    framework_root: Path,
    *,
    explicit_package_roots: list[Path] | None = None,
    environment_package_roots: list[Path] | None = None,
    installed_package_roots: list[Path] | None = None,
    workspace_root: Path | None = None,
    package_registry_path: Path | None = None,
    selected_package_ids: list[str] | None = None,
    registry_output: Path | None = None,
    build_machine: str | None = None,
    extra_target_roots: list[Path] | None = None,
) -> ResolvedBuildConfiguration:
    """Resolve build configuration and return a structured build result.

    Pipeline:
      1. Discover packages (explicit, environment, registries, installed, built-in)
      2. Resolve target geometry (board/soc/subsystem → filesystem paths + arch)
      3. Resolve compatibility rules (family exclusions/restrictions)
      4. Resolve toolchain (platform-specific variant + env vars, cross-compiler prefix)

    Args:
        target: ``board/soc/subsystem``, ``host`` or ``host/<arch>``.
        platform: One of the :class:`~datax_rt.core.enums.Platform` values.
        framework_root: Root directory of the DataX-RT framework.
        explicit_package_roots: Explicit package roots (each one a package), above environment.
        environment_package_roots: Ephemeral package roots (each one a package) from the
            environment.
        installed_package_roots: Directories whose children are installed packages.
        workspace_root: Workspace root, if the caller resolved one. Otherwise
            ``DATAX_RT_FRAMEWORK_WORKSPACE`` and then the nearest ``datax-rt-workspace.yaml`` above
            *framework_root* decide; without any of them there is no workspace. It locates the
            workspace registry and the candidate packages in ``<workspace>/packages``.
        package_registry_path: Optional override for the user registry file.
        selected_package_ids: Package IDs whose dependency closure is selected, in addition to
            the package that provides the target. ``None`` selects every package outside
            ``<framework_root>/packages``; an empty list selects none beyond the target provider.
        registry_output: Optional path for the JSON result (packages and CMake variables) that
            CMake reads.
        build_machine: Build machine name, deciding bare ``host`` and whether to cross-build;
            defaults to the running machine.
        extra_target_roots: Additional directories searched for SoC descriptors, after the
            framework's ``lib/target`` and the package target roots. Duplicates, compared by
            resolved path, are dropped; a SoC name found in two different directories is
            ambiguous.

    Raises:
        BuildResolutionError: If *framework_root* does not exist, *platform* or *target* is
            invalid, a selected package is unknown, a SoC descriptor is invalid, the SoC is
            provided more than once (see :mod:`datax_rt.core.errors` for the subclasses).
        PackageError: If package discovery or dependency resolution fails.
    """
    framework_root = Path(framework_root)
    if not framework_root.is_dir():
        raise FrameworkRootNotFoundError(f"framework root not found: {framework_root}")

    platform = platform.strip().lower()
    if platform not in VALID_PLATFORMS:
        raise InvalidPlatformError(
            f"DXRT_PLATFORM must be one of {VALID_PLATFORMS}, got: {platform!r}"
        )

    workspace_root = RegistryLocations.from_environment().workspace_root(
        workspace_root, framework_root
    )
    discovered_registry, workspace_candidates = _discover_registry(
        framework_root,
        explicit_package_roots=explicit_package_roots,
        environment_package_roots=environment_package_roots,
        installed_package_roots=installed_package_roots,
        workspace_root=workspace_root,
        package_registry_path=package_registry_path,
    )
    available_packages = list(discovered_registry.packages)
    machine_arch = build_arch(build_machine)
    dxrt_target = resolve_target(
        target,
        dedupe_paths(
            [
                framework_root / "lib" / "target",
                *discovered_registry.target_roots,
                *(extra_target_roots or ()),
            ]
        ),
        build_machine=machine_arch,
    )
    validate_soc_descriptor(Path(dxrt_target.soc_dir) / "soc.yaml", dxrt_target.subsystem)
    validate_board(dxrt_target)

    selected_soc_dir = Path(dxrt_target.soc_dir).resolve()
    framework_package_root = (framework_root / "packages").resolve()
    packages = _select_packages(
        available_packages,
        selected_soc_dir,
        selected_package_ids,
        framework_package_root,
        workspace_candidates,
    )
    package_module_roots = [package.modules_dir for package in packages if package.modules_dir]
    package_paths: list[Path] = [
        package.root
        for package in packages
        if not package.root.is_relative_to(framework_package_root)
    ]

    compat = resolve_compatibility(
        dxrt_target, framework_target_root=framework_root / "lib" / "target"
    )
    toolchain = resolve_toolchain(dxrt_target, platform)
    zephyr_board = resolve_zephyr_board(dxrt_target)

    configuration = ResolvedBuildConfiguration(
        target=dxrt_target,
        compat=compat,
        toolchain=toolchain,
        build_arch=machine_arch,
        toolchain_prefix=resolve_toolchain_prefix(
            dxrt_target, toolchain, build_machine=machine_arch
        ),
        package_paths=package_paths,
        package_module_roots=package_module_roots,
        resolved_package_ids=[package.name for package in packages],
        zephyr_module_roots=[
            package.root
            for package in packages
            if (package.root / "zephyr" / "module.yml").is_file()
        ],
        zephyr_board=zephyr_board,
    )

    if registry_output is not None:
        _write_cmake_registry(
            packages,
            discovered_registry.input_fingerprint,
            selected_soc_dir,
            registry_output,
            configuration.as_cmake_vars(),
            configuration.as_cmake_defaults(),
        )
    return configuration
