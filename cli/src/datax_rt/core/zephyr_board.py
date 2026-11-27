# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""The Zephyr board a target builds for: its board segment and the SoC's qualifiers."""

from __future__ import annotations

import re
from dataclasses import dataclass
from typing import TYPE_CHECKING, ClassVar

from .errors import InvalidSocDescriptorError

if TYPE_CHECKING:
    from collections.abc import Mapping


@dataclass(frozen=True, slots=True)
class ZephyrBoard:
    """A Zephyr board target: a board name and its ordered qualifiers.

    Zephyr writes the combination as ``board[/qualifier...]``; :attr:`target` is that canonical
    form, built here so that no other code assembles it.
    """

    board: str
    qualifiers: tuple[str, ...] = ()

    KEY: ClassVar[str] = "zephyr"
    SEPARATOR: ClassVar[str] = "/"
    NAME: ClassVar[re.Pattern[str]] = re.compile(r"[^\s/]+")

    @property
    def target(self) -> str:
        """The canonical ``board[/qualifier...]`` form."""
        return self.SEPARATOR.join((self.board, *self.qualifiers))

    @classmethod
    def parse_qualifiers(
        cls, subsystem: Mapping[str, object], *, where: str
    ) -> tuple[str, ...] | None:
        """Parse the qualifier override of a ``soc.yaml`` subsystem entry, if it has one.

        The board is never declared here: it is the target's board segment. A subsystem without
        a ``zephyr`` mapping returns ``None`` and uses the default ``[soc, subsystem]``.

        Raises:
            InvalidSocDescriptorError: ``zephyr`` is not a mapping of ``qualifiers`` only, the
                qualifiers are not a list of names, or the removed ``zephyr.board`` key is set;
                *where* names the subsystem.
        """
        value = subsystem.get(cls.KEY)
        if value is None:
            return None
        if not isinstance(value, dict):
            raise InvalidSocDescriptorError(
                f"{where}: '{cls.KEY}' must be a mapping with 'qualifiers'"
            )
        if "board" in value:
            raise InvalidSocDescriptorError(
                f"{where}: '{cls.KEY}.board' is not supported; the Zephyr board is the target's "
                f"board segment. Declare boards in '<soc_dir>/<board>/board.yaml' and delete "
                f"'{cls.KEY}.board' (and the whole '{cls.KEY}' mapping when the qualifiers are "
                "[soc, subsystem])"
            )
        unknown = sorted(str(key) for key in value if key != "qualifiers")
        if unknown:
            raise InvalidSocDescriptorError(
                f"{where}: unknown '{cls.KEY}' key {unknown[0]!r}; expected 'qualifiers'"
            )
        qualifiers = value.get("qualifiers")
        if not isinstance(qualifiers, list) or not all(
            isinstance(item, str) and cls.NAME.fullmatch(item) for item in qualifiers
        ):
            raise InvalidSocDescriptorError(
                f"{where}: '{cls.KEY}.qualifiers' must be a list of names without '/' or spaces"
            )
        return tuple(qualifiers)
