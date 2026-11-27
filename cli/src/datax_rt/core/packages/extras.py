# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Read-only capture of document keys this tool version does not interpret."""

from __future__ import annotations

from collections.abc import Iterator, Mapping
from types import MappingProxyType


class Extras(Mapping[str, object]):
    """Deeply read-only mapping of uninterpreted keys that round-trips unchanged.

    Keys written by other tool versions must survive a read-modify-write cycle but must never
    influence discovery, so they are kept as inert data: mappings become read-only proxies and
    lists become tuples. :meth:`to_json` restores JSON-serializable containers.
    """

    __slots__ = ("_data",)

    def __init__(self, data: Mapping[str, object] | None = None) -> None:
        self._data: Mapping[str, object] = MappingProxyType(
            {key: self._freeze(value) for key, value in (data or {}).items()}
        )

    @classmethod
    def capture(cls, raw: Mapping[str, object], known: frozenset[str]) -> Extras:
        """Return the entries of *raw* whose keys are not in *known*."""
        return cls({key: value for key, value in raw.items() if key not in known})

    def to_json(self) -> dict[str, object]:
        """Return the captured keys as plain, JSON-serializable containers."""
        return {key: self._thaw(value) for key, value in self._data.items()}

    def __getitem__(self, key: str) -> object:
        return self._data[key]

    def __iter__(self) -> Iterator[str]:
        return iter(self._data)

    def __len__(self) -> int:
        return len(self._data)

    @staticmethod
    def _freeze(value: object) -> object:
        if isinstance(value, Mapping):
            return MappingProxyType({key: Extras._freeze(item) for key, item in value.items()})
        if isinstance(value, list | tuple):
            return tuple(Extras._freeze(item) for item in value)
        return value

    @staticmethod
    def _thaw(value: object) -> object:
        if isinstance(value, Mapping):
            return {key: Extras._thaw(item) for key, item in value.items()}
        if isinstance(value, tuple):
            return [Extras._thaw(item) for item in value]
        return value
