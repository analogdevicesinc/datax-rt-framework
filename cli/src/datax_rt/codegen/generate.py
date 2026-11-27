# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Code generation pipeline: select templates → build context → render → write files."""

from __future__ import annotations

from datax_rt.core.enums import Platform, TargetRole
from datax_rt.core.errors import InvalidSocDescriptorError

from .constants import BOARD_FILE_EXTENSIONS, DXRT_CPP_NAMESPACE

__all__ = ["generate_chain"]

import logging
import shutil
from datetime import UTC, datetime
from pathlib import Path
from typing import Any

from datax_rt.codegen.link_resolution import LinkPlan, resolve_links
from datax_rt.codegen.renderer import TEMPLATES_DIR, Renderer
from datax_rt.component.registry import ComponentRegistry
from datax_rt.schemas.v1.chain import SignalChainModel
from datax_rt.schemas.v1.target.soc import SocCatalog
from datax_rt.settings import get_settings

from .constants import EXTERNAL_COMPONENT_ID
from .utils import _algo_dest_relpath, _enrich_nodes

logger = logging.getLogger(__name__)


RenderedFile = tuple[Path, str]


def get_app_template_dir() -> Path:
    """Resolve the template directory."""
    app_target_dir = TEMPLATES_DIR / "app" / "target"
    if not app_target_dir.is_dir():
        raise FileNotFoundError(f"No app target templates found under {app_target_dir}")
    return app_target_dir


_ZEPHYR_ONLY_TEMPLATES: set[str] = {"prj.conf.j2", "app.overlay.j2"}


def _discover_application_templates(
    template_dir: Path,
    platform: Platform,
) -> list[tuple[str, str]]:
    """All .j2 files under template_dir → (template_name, output_relpath) pairs."""
    templates: list[tuple[str, str]] = []
    for jinja_file in sorted(template_dir.rglob("*.j2")):
        if platform != Platform.ZEPHYR and jinja_file.name in _ZEPHYR_ONLY_TEMPLATES:
            continue
        rel = jinja_file.relative_to(template_dir)
        templates.append((str(rel), str(rel.with_suffix(""))))
    return templates


def _discover_app_root_templates(template_dir: Path) -> list[tuple[str, str]]:
    """Root-level .j2 files in the app template directory (parent of target dir).

    These are rendered once for the whole app (not per-target).
    Returns (template_name_relative_to_TEMPLATES_DIR, output_filename) pairs.
    """
    app_dir = template_dir.parent
    if app_dir == template_dir or not app_dir.is_dir():
        return []
    templates: list[tuple[str, str]] = []
    for jinja_file in sorted(app_dir.glob("*.j2")):
        rel = jinja_file.relative_to(TEMPLATES_DIR)
        templates.append((str(rel), jinja_file.stem))
    return templates


def _discover_cim_templates() -> list[tuple[str, str]]:
    """All .j2 files in templates/cim/ → (template_name, output_filename_template) pairs.

    Each filename stem is itself a Jinja expression (e.g. ``{{app_name}}.mk``)
    rendered against the chain context to produce the final output filename.
    """
    cim_dir = TEMPLATES_DIR / "cim"
    if not cim_dir.is_dir():
        return []
    return [
        (str(jinja_file.relative_to(TEMPLATES_DIR)), jinja_file.stem)
        for jinja_file in sorted(cim_dir.glob("*.j2"))
    ]


def render_target(
    model: SignalChainModel,
    target_id: str,
    registry: ComponentRegistry,
    template_dir: Path,
    renderer: Renderer,
    link_plan: LinkPlan,
    extra_ctx: dict[str, Any] | None = None,
) -> list[RenderedFile]:
    """Render all application templates for a single target."""
    target_subdir = Path(f"{model.name}_{target_id}")

    ctx = model.model_dump()

    effective_target_platform = None
    for target in model.targets:
        if target.id == target_id:
            effective_target_platform = target.platform
            break

    if effective_target_platform is None:
        effective_target_platform = model.platform

    _enrich_nodes(ctx["chains"], registry, str(model.platform), ctx["targets"])
    ctx["view"] = next(t for t in ctx["targets"] if t["id"] == target_id)
    ctx["platform"] = str(effective_target_platform)

    ctx["view"]["endpoints"] = [ep.as_dict() for ep in link_plan.endpoints_for(target_id)]
    ctx["view"]["link_headers"] = list(link_plan.headers_for(target_id))
    ctx["view"]["link_modules"] = list(link_plan.cmake_modules_for(target_id))

    # In-process peers: other targets folded into this binary (parent only).
    in_process_peer_ids = [
        ep.peer_id
        for ep in link_plan.endpoints_for(target_id)
        if ep.link_descriptor_id == "in-process"
    ]
    if in_process_peer_ids:
        peer_views = []
        for peer_id in in_process_peer_ids:
            peer_view = dict(next(t for t in ctx["targets"] if t["id"] == peer_id))
            peer_view["endpoints"] = [ep.as_dict() for ep in link_plan.endpoints_for(peer_id)]
            peer_view["link_headers"] = list(link_plan.headers_for(peer_id))
            peer_view["link_modules"] = list(link_plan.cmake_modules_for(peer_id))
            peer_views.append(peer_view)
        ctx["view"]["in_process_peers"] = peer_views
    else:
        ctx["view"]["in_process_peers"] = []

    if extra_ctx is not None:
        ctx.update(extra_ctx)

    rendered: list[RenderedFile] = []
    app_templates = _discover_application_templates(template_dir, effective_target_platform)
    for template_name, output_relpath in app_templates:
        content = renderer.render(template_name, ctx)
        rendered.append((target_subdir / output_relpath, content))
    return rendered


def render_app_root(
    model: SignalChainModel,
    registry: ComponentRegistry,
    template_dir: Path,
    link_plan: LinkPlan,
    extra_ctx: dict[str, Any] | None = None,
) -> list[RenderedFile]:
    """Render app-root templates (once for the entire chain)."""
    app_root_templates = _discover_app_root_templates(template_dir)
    if not app_root_templates:
        return []

    root_renderer = Renderer(template_dir=TEMPLATES_DIR)
    ctx = model.model_dump()
    _enrich_nodes(ctx["chains"], registry)
    ctx["topology"] = list(link_plan.topology)
    if extra_ctx is not None:
        ctx.update(extra_ctx)

    rendered: list[RenderedFile] = []
    for template_name, output_filename in app_root_templates:
        content = root_renderer.render(template_name, ctx)
        if not content.strip():
            continue
        rendered.append((Path(output_filename), content))
    return rendered


def render_cim(
    model: SignalChainModel,
    registry: ComponentRegistry,
    extra_ctx: dict[str, Any] | None = None,
    skip_target_ids: frozenset[str] = frozenset(),
) -> list[RenderedFile]:
    """Render CIM integration templates once for the whole chain.

    Targets in *skip_target_ids* have no project of their own, so they get no build rules.
    """
    cim_templates = _discover_cim_templates()
    if not cim_templates:
        return []

    renderer = Renderer(template_dir=TEMPLATES_DIR)
    ctx = model.model_dump()
    _enrich_nodes(ctx["chains"], registry)
    if extra_ctx is not None:
        ctx.update(extra_ctx)
    ctx["targets"] = [t for t in ctx["targets"] if t["id"] not in skip_target_ids]

    rendered: list[RenderedFile] = []
    for template_name, output_filename_tmpl in cim_templates:
        output_filename = renderer.render_string(output_filename_tmpl, ctx)
        content = renderer.render(template_name, ctx)
        if not content.strip():
            continue
        rendered.append((Path(output_filename), content))
    return rendered


def write_files(rendered: list[RenderedFile], output_dir: Path) -> list[Path]:
    """Write rendered content to disk under output_dir. Returns written paths."""
    written: list[Path] = []
    for relpath, content in rendered:
        out_file = output_dir / relpath
        out_file.parent.mkdir(parents=True, exist_ok=True)
        out_file.write_text(content)
        written.append(out_file)
    return written


def copy_board_files(
    target_ref: str,
    target_output: Path,
) -> list[Path]:
    """Copy board .conf/.overlay files from the target descriptor roots into boards/.

    Roots are searched in order; the first root providing a file name wins.
    ``.dtsi`` files next to a copied board file are copied too, because overlays
    include them by relative path.
    """
    target_roots = [root for root in get_settings().target_descriptor_roots if root.is_dir()]
    board_name = target_ref.replace("/", "_")
    boards_dir = target_output / "boards"

    copied: list[Path] = []

    def _copy(src: Path) -> None:
        dst = boards_dir / src.name
        if dst in copied:
            return
        boards_dir.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dst)
        copied.append(dst)

    source_dirs: list[Path] = []
    for suffix in BOARD_FILE_EXTENSIONS:
        for root in target_roots:
            for src in sorted(root.rglob(f"{board_name}{suffix}")):
                _copy(src)
                if src.parent not in source_dirs:
                    source_dirs.append(src.parent)

    for source_dir in source_dirs:
        for src in sorted(source_dir.glob("*.dtsi")):
            _copy(src)

    if copied:
        logger.info("Copied %d board file(s) for target '%s'.", len(copied), target_ref)
    else:
        logger.debug("No board files found for target '%s' in %s.", target_ref, target_roots)

    return copied


def copy_external_sources(
    chain: SignalChainModel, app_dir: Path, binary_owner: dict[str, str] | None = None
) -> list[Path]:
    """Copy each external node's algorithm sources/headers into its target subdir.

    *binary_owner* maps a target folded into another target's binary to that target, so its
    files land in the directory that is actually built.
    """
    owner = binary_owner or {}
    copied: list[Path] = []
    for chain_def in chain.chains:
        for node in chain_def.nodes:
            if node.id != EXTERNAL_COMPONENT_ID or node.parameters is None:
                continue
            target_id = node.target or chain_def.target
            if target_id is not None:
                target_id = owner.get(target_id, target_id)
            target_output = app_dir / f"{chain.name}_{target_id}"
            files = [
                *(node.parameters.get("sources") or []),
                *(node.parameters.get("headers") or []),
            ]
            for entry in files:
                src = Path(entry)
                if not src.is_file():
                    logger.warning("External algorithm source not found: %s", src)
                    continue
                dst = target_output / _algo_dest_relpath(entry)
                dst.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(src, dst)
                copied.append(dst)

    if copied:
        logger.info("Copied %d external algorithm file(s).", len(copied))
    return copied


def generate_chain(
    chain: SignalChainModel,
    registry: ComponentRegistry,
    output_dir: Path,
    extra_ctx: dict[str, Any] | None = None,
) -> list[Path]:
    """Generate framework application files from a signal chain model."""
    template_dir = get_app_template_dir()
    renderer = Renderer(template_dir=template_dir)

    app_dir = output_dir / chain.name

    ctx: dict[str, Any] = {
        "namespace": DXRT_CPP_NAMESPACE,
        "year": datetime.now(tz=UTC).year,
    }
    if extra_ctx is not None:
        ctx.update(extra_ctx)

    soc_catalog = SocCatalog()
    for targets_dir in get_settings().target_descriptor_roots:
        for soc_yaml in targets_dir.rglob("soc.yaml"):
            try:
                soc_catalog.load(soc_yaml)
            except Exception as exc:
                raise InvalidSocDescriptorError(f"{soc_yaml}: {exc}") from exc
    link_plan = resolve_links(chain, registry, soc_catalog)

    # Targets folded into the parent's in-process binary don't get their own directory.
    in_process_child_ids: set[str] = (
        {
            ep.target_id
            for link in link_plan.links
            if link.a.link_descriptor_id == "in-process"
            for ep in (link.a, link.b)
            if ep.target_id != next(t.id for t in chain.targets if t.role == TargetRole.PARENT)
        }
        if link_plan.links
        else set()
    )

    rendered: list[RenderedFile] = []
    for target in chain.targets:
        if target.id in in_process_child_ids:
            continue
        rendered += render_target(
            chain, target.id, registry, template_dir, renderer, link_plan, ctx
        )
    rendered += render_app_root(chain, registry, template_dir, link_plan, ctx)
    rendered += render_cim(chain, registry, ctx, frozenset(in_process_child_ids))

    written = write_files(rendered, app_dir)

    for target in chain.targets:
        if target.id in in_process_child_ids:
            continue
        platform = target.platform or chain.platform
        if platform == Platform.ZEPHYR:
            target_output = app_dir / f"{chain.name}_{target.id}"
            written += copy_board_files(target.target, target_output)

    parent_id = next((t.id for t in chain.targets if t.role == TargetRole.PARENT), None)
    written += copy_external_sources(
        chain, app_dir, {child: parent_id for child in in_process_child_ids if parent_id}
    )

    return written
