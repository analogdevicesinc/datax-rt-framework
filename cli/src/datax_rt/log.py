# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Package-level logging."""

from __future__ import annotations

__all__ = ["configure_logging"]

import logging

from .core.enums import LogLevel

_LEVEL_MAP: dict[LogLevel, int] = {
    LogLevel.NONE: logging.CRITICAL + 1,
    LogLevel.ERR: logging.ERROR,
    LogLevel.WRN: logging.WARNING,
    LogLevel.INF: logging.INFO,
    LogLevel.DBG: logging.DEBUG,
}

logging.getLogger("datax_rt").addHandler(logging.NullHandler())


def configure_logging(level: LogLevel) -> None:
    """Attach a stderr handler to the ``datax_rt`` root logger."""
    logger = logging.getLogger("datax_rt")
    logger.setLevel(_LEVEL_MAP[level])
    if not any(
        isinstance(h, logging.StreamHandler) and not isinstance(h, logging.NullHandler)
        for h in logger.handlers
    ):
        from rich.logging import RichHandler

        logger.addHandler(RichHandler(rich_tracebacks=True, show_path=False))
