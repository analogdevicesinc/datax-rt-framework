# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Failures of build resolution, derived from one base so callers can handle them together."""

from __future__ import annotations


class BuildResolutionError(ValueError):
    """The requested build cannot be resolved from the given target, platform or packages."""


class InvalidTargetError(BuildResolutionError):
    """A target string is not ``host``, ``host/<arch>`` or ``board/soc/subsystem``."""


class InvalidPlatformError(BuildResolutionError):
    """The platform is not one the framework supports."""


class InvalidSocDescriptorError(BuildResolutionError):
    """A ``soc.yaml`` cannot be read or does not have the required shape."""


class InvalidBoardDescriptorError(BuildResolutionError):
    """A ``board.yaml`` cannot be read or does not have the required shape."""


class AmbiguousProviderError(BuildResolutionError):
    """More than one directory or package provides the selected SoC."""


class UnknownPackageError(BuildResolutionError):
    """A selected package ID is not among the discovered packages."""


class FrameworkRootNotFoundError(BuildResolutionError, FileNotFoundError):
    """The framework root directory does not exist."""


class TargetNotFoundError(BuildResolutionError, FileNotFoundError):
    """No SoC directory of the requested name exists under the target roots."""


class SocDescriptorNotFoundError(BuildResolutionError, FileNotFoundError):
    """A SoC directory has no ``soc.yaml``."""


class BoardNotFoundError(BuildResolutionError, FileNotFoundError):
    """The target's board has no ``<soc_dir>/<board>/board.yaml``."""
