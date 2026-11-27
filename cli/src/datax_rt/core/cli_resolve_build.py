#!/usr/bin/env python3
# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""dxrt-resolve-build — resolve a full build configuration to a JSON file."""

from __future__ import annotations

import argparse
import logging
import sys
from pathlib import Path
from typing import TYPE_CHECKING

if TYPE_CHECKING:
    from collections.abc import Sequence

_is_script_mode = __package__ in {None, ""}
if _is_script_mode:
    _src_root = Path(__file__).resolve().parents[2]
    if str(_src_root) not in sys.path:
        sys.path.insert(0, str(_src_root))

    from datax_rt.core.build_resolution import resolve_build_configuration
    from datax_rt.core.errors import BuildResolutionError
    from datax_rt.core.packages import PackageError
else:
    from .build_resolution import resolve_build_configuration
    from .errors import BuildResolutionError
    from .packages import PackageError


def main(argv: Sequence[str] | None = None) -> None:
    """Resolve the full build configuration and emit it as JSON.

    Expected resolution failures print ``[dxrt-resolve-build] <message>`` and exit with status 1;
    anything else is a defect and propagates with its traceback.
    """
    parser = argparse.ArgumentParser(
        description="Resolve the full build configuration and emit it as JSON."
    )
    parser.add_argument(
        "--target", required=True, metavar="TARGET", help="host, host/<arch> or board/soc/subsystem"
    )
    parser.add_argument("--platform", required=True, metavar="PLATFORM")
    parser.add_argument("--framework-root", required=True, type=Path, metavar="DIR")
    parser.add_argument("--out", required=True, type=Path, metavar="FILE")
    parser.add_argument("--workspace-root", type=Path, default=None, metavar="DIR")
    parser.add_argument(
        "--explicit-package-roots", nargs="*", type=Path, default=None, metavar="DIR"
    )
    parser.add_argument(
        "--environment-package-roots",
        nargs="*",
        type=Path,
        default=None,
        metavar="DIR",
        help=(
            "Environment-tier package roots. Omit to read DATAX_RT_PACKAGE_PATH; pass with no "
            "values to disable the tier; pass directories to use them and ignore the variable."
        ),
    )
    parser.add_argument(
        "--installed-package-roots", nargs="*", type=Path, default=None, metavar="DIR"
    )
    parser.add_argument(
        "--extra-target-roots",
        nargs="*",
        type=Path,
        default=None,
        metavar="DIR",
        help="Additional SoC descriptor directories (DXRT_EXTRA_TARGETS).",
    )
    parser.add_argument(
        "--selected-package-ids",
        nargs="*",
        default=None,
        metavar="PACKAGE_ID",
        help=(
            "Packages to build, with their dependencies. Omit to select every package outside "
            "the framework's own packages directory; pass with no values to select only the "
            "package that provides the target."
        ),
    )
    args = parser.parse_args(argv)

    # Shadowed packages are reported on stdout, one "[dxrt-resolve-build] ..." line each, which
    # the CMake caller shows as status messages.
    handler = logging.StreamHandler(sys.stdout)
    handler.setFormatter(logging.Formatter("[dxrt-resolve-build] %(message)s"))
    package_log = logging.getLogger("datax_rt.packages")
    package_log.addHandler(handler)
    package_log.setLevel(logging.INFO)

    try:
        resolve_build_configuration(
            target=args.target,
            platform=args.platform,
            framework_root=args.framework_root,
            explicit_package_roots=args.explicit_package_roots,
            environment_package_roots=args.environment_package_roots,
            installed_package_roots=args.installed_package_roots,
            workspace_root=args.workspace_root,
            selected_package_ids=args.selected_package_ids,
            registry_output=args.out,
            extra_target_roots=args.extra_target_roots,
        )
    except (BuildResolutionError, PackageError) as exc:
        print(f"[dxrt-resolve-build] {exc}", file=sys.stderr)
        sys.exit(1)


if __name__ == "__main__":
    main()
