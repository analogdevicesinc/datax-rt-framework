# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Jinja2 template renderer."""

from __future__ import annotations

__all__ = ["TEMPLATES_DIR", "Renderer"]

from pathlib import Path

from jinja2 import (
    ChoiceLoader,
    Environment,
    FileSystemLoader,
    StrictUndefined,
    select_autoescape,
)

from datax_rt.codegen.filters import register_filters

TEMPLATES_DIR = Path(__file__).parent / "templates"


class Renderer:
    """Jinja2 renderer."""

    def __init__(
        self,
        template_dir: Path = TEMPLATES_DIR,
        custom_template_dir: Path | None = None,
    ) -> None:
        loaders: list[FileSystemLoader] = []
        if custom_template_dir is not None:
            loaders.append(FileSystemLoader(str(custom_template_dir)))
        loaders.append(FileSystemLoader(str(template_dir)))
        if template_dir != TEMPLATES_DIR:
            loaders.append(FileSystemLoader(str(TEMPLATES_DIR)))

        self._env = Environment(
            # This is a source-code generator (C/C++/CMake/YAML output), not an
            # HTML renderer, so HTML escaping must stay off for generated sources.
            # select_autoescape still enables escaping for html/xml extensions
            autoescape=select_autoescape(default=False),
            loader=ChoiceLoader(loaders) if len(loaders) > 1 else loaders[0],
            undefined=StrictUndefined,
            trim_blocks=True,
            lstrip_blocks=True,
            keep_trailing_newline=True,
        )
        register_filters(self._env)

    def add_globals(self, **kwargs: object) -> None:
        """Register additional global functions/values available in all templates."""
        self._env.globals.update(kwargs)

    def render(self, template_name: str, context: dict[str, object]) -> str:
        """Render *template_name* with *context* and return the result string."""
        return self._env.get_template(template_name).render(**context)

    def render_string(self, source: str, context: dict[str, object]) -> str:
        """Render an inline template *source* string with *context*."""
        return self._env.from_string(source).render(**context)
