# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Generate component reference documentation from YAML descriptors."""

from __future__ import annotations

__all__ = ["generate_component_docs"]

from pathlib import Path

from datax_rt.component.loader import load_registry
from datax_rt.component.registry import registration_key
from datax_rt.schemas.v1.component.parameters import (
    ArrayValidation,
    NumericValidation,
    ParameterDefinition,
    StringValidation,
)

from .renderer import Renderer

# ---------------------------------------------------------------------------
# Jinja globals — called from templates
# ---------------------------------------------------------------------------


def _format_default(param: ParameterDefinition) -> str:
    if param.default is None:
        return "—"
    return f"`{param.default}`"


def _format_constraints(param: ParameterDefinition) -> str:
    parts: list[str] = []
    enum_values = getattr(param, "enum", None)
    if enum_values:
        parts.append(f"one of: {', '.join(str(v) for v in enum_values)}")
    validation = getattr(param, "validation", None)
    if validation is not None:
        _collect_validation(validation, parts)
    if param.required:
        parts.append("required")
    if param.read_only:
        parts.append("read-only")
    return "; ".join(parts) if parts else "—"


# ---------------------------------------------------------------------------
# Validation constraint formatters
# ---------------------------------------------------------------------------


def _collect_validation(
    v: NumericValidation | StringValidation | ArrayValidation,
    parts: list[str],
) -> None:
    if isinstance(v, NumericValidation):
        _collect_numeric(v, parts)
    elif isinstance(v, StringValidation):
        _collect_string(v, parts)
    elif isinstance(v, ArrayValidation):
        _collect_array(v, parts)


def _collect_numeric(v: NumericValidation, parts: list[str]) -> None:
    if v.bounds is not None:
        parts.append(f"[{v.bounds[0]}, {v.bounds[1]}]")
    if v.gt is not None:
        parts.append(f"> {v.gt}")
    if v.lt is not None:
        parts.append(f"< {v.lt}")
    if v.gt_eq is not None:
        parts.append(f">= {v.gt_eq}")
    if v.lt_eq is not None:
        parts.append(f"<= {v.lt_eq}")
    if v.ne is not None:
        parts.append(f"!= {v.ne}")
    if v.multiple_of is not None:
        parts.append(f"multiple of {v.multiple_of}")
    if v.one_of is not None:
        parts.append(f"one of: {', '.join(str(x) for x in v.one_of)}")


def _collect_string(v: StringValidation, parts: list[str]) -> None:
    if v.not_empty:
        parts.append("not empty")
    if v.ne is not None:
        parts.append(f"!= {v.ne!r}")
    if v.regex is not None:
        parts.append(f"regex: `{v.regex}`")
    if v.one_of is not None:
        parts.append(f"one of: {', '.join(v.one_of)}")


def _collect_array(v: ArrayValidation, parts: list[str]) -> None:
    if v.not_empty:
        parts.append("not empty")
    if v.unique:
        parts.append("unique")
    if v.fixed_size is not None:
        parts.append(f"size={v.fixed_size}")
    if v.element_bounds is not None:
        parts.append(f"elements in [{v.element_bounds[0]}, {v.element_bounds[1]}]")


# ---------------------------------------------------------------------------
# Public API
# ---------------------------------------------------------------------------


def generate_component_docs(
    search_paths: list[Path],
    output_dir: Path,
    *,
    template_dir: Path | None = None,
    title: str = "Framework Component Catalog",
    descriptor_reference: str | None = "../../reference/component-yaml-syntax.md",
) -> list[Path]:
    """Generate component catalog documentation.

    Discovers YAML descriptors under *search_paths*, runs the full component
    pipeline (include resolution + alias expansion), and renders one Markdown
    page per resolved component plus a catalog index.

    *descriptor_reference* is the link from every generated page to the
    descriptor syntax reference, relative to *output_dir*. The default suits
    the framework catalog in ``doc/autogen/components``. Pass ``None`` when no
    such page exists beside the output, as for package catalogs, to omit the
    link.

    Stale pages from previous runs are removed automatically.
    """
    output_dir.mkdir(parents=True, exist_ok=True)
    existing = set(output_dir.glob("*.md"))

    renderer = Renderer(custom_template_dir=template_dir)
    renderer.add_globals(
        doc_id=registration_key,
        format_default=_format_default,
        format_constraints=_format_constraints,
    )

    registry = load_registry(search_paths, with_framework_modules=False)
    entries = sorted(registry.items(), key=lambda kv: kv[0])
    generated: list[Path] = []

    for comp_id, comp in entries:
        content = renderer.render(
            "docs/component.md.j2",
            {"component": comp, "comp_id": comp_id, "descriptor_reference": descriptor_reference},
        )
        out_path = output_dir / f"{comp_id}.md"
        out_path.write_text(content, encoding="utf-8")
        generated.append(out_path)

    components = [comp for _, comp in entries]
    index_content = renderer.render(
        "docs/index.md.j2",
        {
            "components": components,
            "title": title,
            "descriptor_reference": descriptor_reference,
        },
    )
    index_path = output_dir / "index.md"
    index_path.write_text(index_content, encoding="utf-8")
    generated.append(index_path)

    for stale in existing - set(generated):
        stale.unlink()

    return generated
