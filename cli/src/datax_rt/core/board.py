# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Board directories: ``<soc_dir>/<board>/board.yaml`` declares a board and its subsystems.

A target ``board/soc/subsystem`` names a board directory below its SoC directory. The directory
is a board only if it holds a ``board.yaml``, which lists the SoC subsystems the board supports;
adding a board for an existing SoC therefore means adding one directory.
"""

from __future__ import annotations

import re
from dataclasses import dataclass
from pathlib import Path
from typing import TYPE_CHECKING, Final

from ._utils import match_subsystem
from .errors import BoardNotFoundError, InvalidBoardDescriptorError, InvalidTargetError
from .host import HOST_FAMILY
from .target_resolution import read_soc_yaml
from .yaml import load_yaml

if TYPE_CHECKING:
    from .models import DXRTTarget
    from .yaml import YAMLLoader

BOARD_DESCRIPTOR: Final = "board.yaml"

_FIELDS: Final = frozenset({"subsystems"})
_NAME: Final = re.compile(r"[^\s/]+")


@dataclass(frozen=True, slots=True)
class Board:
    """A board below a SoC directory and the subsystems it supports, in declaration order."""

    name: str
    directory: Path
    subsystems: tuple[str, ...]

    @property
    def descriptor(self) -> Path:
        """The board's ``board.yaml``."""
        return self.directory / BOARD_DESCRIPTOR

    def supports(self, subsystem: str) -> bool:
        """Return True if the board lists *subsystem*."""
        return subsystem in self.subsystems

    @staticmethod
    def names_in(soc_dir: Path) -> list[str]:
        """Return the sorted names of the directories below *soc_dir* holding a ``board.yaml``."""
        if not soc_dir.is_dir():
            return []
        return sorted(
            child.name for child in soc_dir.iterdir() if (child / BOARD_DESCRIPTOR).is_file()
        )

    @classmethod
    def from_descriptor(cls, directory: Path, *, load_yaml: YAMLLoader = load_yaml) -> Board:
        """Load the board declared by ``<directory>/board.yaml``.

        Raises:
            InvalidBoardDescriptorError: The ``board.yaml`` cannot be read or is malformed.
        """
        descriptor = directory / BOARD_DESCRIPTOR
        try:
            data = load_yaml(descriptor)
        except (OSError, UnicodeDecodeError) as exc:
            raise InvalidBoardDescriptorError(f"{descriptor}: cannot be read: {exc}") from exc
        if not isinstance(data, dict):
            raise InvalidBoardDescriptorError(f"{descriptor}: document root must be a mapping")
        unknown = sorted(str(key) for key in data if key not in _FIELDS)
        if unknown:
            raise InvalidBoardDescriptorError(
                f"{descriptor}: unknown key {unknown[0]!r}; expected 'subsystems'"
            )
        subsystems = data.get("subsystems")
        if not isinstance(subsystems, list) or not subsystems:
            raise InvalidBoardDescriptorError(
                f"{descriptor}: 'subsystems' is required and must be a non-empty list"
            )
        for item in subsystems:
            if isinstance(item, str) and "/" in item:
                raise InvalidBoardDescriptorError(
                    f"{descriptor}: subsystem {item!r} must be a bare name; use "
                    f"{item.rsplit('/', maxsplit=1)[-1]!r}"
                )
            if not (isinstance(item, str) and _NAME.fullmatch(item)):
                raise InvalidBoardDescriptorError(
                    f"{descriptor}: subsystem {item!r} must be a name without spaces"
                )
        if len(set(subsystems)) != len(subsystems):
            raise InvalidBoardDescriptorError(f"{descriptor}: 'subsystems' lists a name twice")
        return cls(name=directory.name, directory=directory, subsystems=tuple(subsystems))


def load_board(soc_dir: Path, name: str, *, load_yaml: YAMLLoader = load_yaml) -> Board:
    """Load the board *name* declared below *soc_dir*.

    Raises:
        BoardNotFoundError: ``<soc_dir>/<name>/board.yaml`` does not exist; the message lists the
            boards that do.
        InvalidBoardDescriptorError: The ``board.yaml`` cannot be read or is malformed.
    """
    directory = Path(soc_dir) / name
    descriptor = directory / BOARD_DESCRIPTOR
    if not descriptor.is_file():
        available = ", ".join(Board.names_in(Path(soc_dir)))
        hint = (
            f"create {descriptor} with 'subsystems: [...]'"
            if directory.is_dir()
            else f"available boards: {available or 'none'}"
        )
        raise BoardNotFoundError(f"Board {name!r} is not declared under {soc_dir}; {hint}")
    return Board.from_descriptor(directory, load_yaml=load_yaml)


def list_boards(soc_dir: Path, *, load_yaml: YAMLLoader = load_yaml) -> list[Board]:
    """Return every board declared below *soc_dir*, sorted by name.

    Raises:
        InvalidBoardDescriptorError: A ``board.yaml`` cannot be read or is malformed.
    """
    soc_dir = Path(soc_dir)
    return [load_board(soc_dir, name, load_yaml=load_yaml) for name in Board.names_in(soc_dir)]


def validate_board(dxrt_target: DXRTTarget, *, load_yaml: YAMLLoader = load_yaml) -> Board | None:
    """Load the board *dxrt_target* names and check that it supports the target's subsystem.

    Host targets have no board and return ``None``.

    Raises:
        BoardNotFoundError: The target's board has no ``board.yaml``.
        InvalidBoardDescriptorError: The ``board.yaml`` is malformed or lists a subsystem that
            the SoC's ``soc.yaml`` does not declare.
        InvalidTargetError: The board does not support the target's subsystem.
    """
    if dxrt_target.board == HOST_FAMILY:
        return None
    soc_dir = Path(dxrt_target.soc_dir)
    board = load_board(soc_dir, dxrt_target.board, load_yaml=load_yaml)
    data = read_soc_yaml(soc_dir / "soc.yaml", load_yaml)
    subsystems = data.get("subsystems") if isinstance(data, dict) else None
    declared = [str(key) for key in subsystems] if isinstance(subsystems, dict) else []
    for subsystem in board.subsystems:
        if not any(match_subsystem(key, subsystem) for key in declared):
            raise InvalidBoardDescriptorError(
                f"{board.descriptor}: subsystem {subsystem!r} is not declared in "
                f"{soc_dir / 'soc.yaml'}"
            )
    if not board.supports(dxrt_target.subsystem):
        raise InvalidTargetError(
            f"Target {dxrt_target.target!r}: board {board.name!r} does not support subsystem "
            f"{dxrt_target.subsystem!r}; supported: {', '.join(board.subsystems)} "
            f"({board.descriptor})"
        )
    return board
