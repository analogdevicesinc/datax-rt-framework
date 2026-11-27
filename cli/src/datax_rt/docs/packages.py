# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Prepare package-owned documentation as a Sphinx source tree.

A package contributes documentation through its ``layout.docs`` directory
(default ``doc/``), its README, or both. :func:`prepare_package_docs` mirrors
that content into a destination directory, renders a landing page when the
package has none, generates the package component catalog, and runs Doxygen
for the package headers. The same prepared tree is used standalone and when
the package is nested under the framework docs.
"""

from __future__ import annotations

__all__ = [
    "COMPONENTS_DOC",
    "GENERATED_MARKER",
    "README_STEM",
    "DocsError",
    "PreparedPackageDocs",
    "display_title",
    "docs_packages",
    "find_readme",
    "has_docs",
    "prepare_package_docs",
    "render_packages_index",
    "render_standalone_conf",
    "resolve_package",
]

import hashlib
import logging
import os
import re
import shutil
import subprocess
from collections import defaultdict
from collections.abc import Iterable
from dataclasses import dataclass
from pathlib import Path

from datax_rt.codegen.renderer import Renderer
from datax_rt.core.packages import Package, PackageError, load_package

logger = logging.getLogger(__name__)

COMPONENTS_DOC = "autogen/components/index"
README_STEM = "_readme"
# Proves a directory was created by this module, so pruning it cannot delete user files.
GENERATED_MARKER = ".dxrt-generated"

_README_NAMES = ("README.md", "README.rst")
_INDEX_NAMES = ("index.rst", "index.md")
# Directory words this short are treated as acronyms (api, iio) in section titles.
_ACRONYM_MAX_LEN = 3
_SOURCE_SUFFIXES = frozenset({".rst", ".md"})
_HEADER_SUFFIXES = frozenset({".h", ".hpp"})
# Build outputs and per-build configuration never belong in the prepared source tree.
_SKIP_NAMES = frozenset({"_build", "_doxygen", ".venv", "__pycache__", "conf.py"})
_STAMP_NAME = ".dxrt-doxygen-stamp"


class DocsError(RuntimeError):
    """Raised when package documentation cannot be prepared."""


@dataclass(frozen=True, slots=True)
class PreparedPackageDocs:
    """Result of preparing one package's documentation."""

    name: str
    xml_dir: Path | None
    has_components: bool
    warnings: tuple[str, ...] = ()


def resolve_package(root: Path) -> Package:
    """Resolve the package whose root directory is *root*."""
    resolved = Path(root).expanduser().resolve()
    if not resolved.is_dir():
        raise DocsError(f"Package root is not a directory: {resolved}")
    try:
        return load_package(resolved)
    except PackageError as exc:
        raise DocsError(str(exc)) from exc


def find_readme(package: Package) -> Path | None:
    """Return the package README used as fallback landing content."""
    for name in _README_NAMES:
        candidate = package.root / name
        if candidate.is_file():
            return candidate
    return None


def has_docs(package: Package) -> bool:
    """Return whether *package* has any documentation to publish."""
    return package.docs_dir is not None or find_readme(package) is not None


def docs_packages(roots: Iterable[Path]) -> list[Package]:
    """Resolve package roots and keep the packages that provide documentation."""
    packages: dict[str, Package] = {}
    for root in roots:
        package = resolve_package(root)
        if not has_docs(package):
            continue
        previous = packages.get(package.name)
        if previous is not None and previous.root != package.root:
            raise DocsError(
                f"Package id '{package.name}' is provided by both "
                f"{previous.root} and {package.root}"
            )
        packages[package.name] = package
    return sorted(packages.values(), key=lambda package: package.name)


def prepare_package_docs(
    package: Package,
    dest: Path,
    *,
    doxygen_dir: Path,
    run_doxygen: bool = True,
) -> PreparedPackageDocs:
    """Mirror *package* documentation into *dest*, which this function owns entirely.

    Raises:
        DocsError: *dest* overlaps the package sources, or is a non-empty directory that a
            previous run did not create (it would be pruned), or Doxygen fails.
    """
    dest = dest.resolve()
    _reject_overlap(package, dest)
    marker = _claim_destination(dest)

    docs_dir = package.docs_dir
    synced = _sync_tree(docs_dir, dest) if docs_dir is not None else set()
    expected = {marker, *synced}

    components = _generate_components(package, dest / COMPONENTS_DOC.rsplit("/", 1)[0])
    expected.update(components)

    if docs_dir is None or not any((docs_dir / name).is_file() for name in _INDEX_NAMES):
        expected.update(_write_landing(package, dest, synced, has_components=bool(components)))

    _prune(dest, expected)

    warnings: list[str] = []
    xml_dir = _run_doxygen(package, doxygen_dir, warnings) if run_doxygen else None
    return PreparedPackageDocs(
        name=package.name,
        xml_dir=xml_dir,
        has_components=bool(components),
        warnings=tuple(warnings),
    )


def render_packages_index(landings: list[str]) -> str:
    """Render the framework ``Packages`` page linking each package landing page."""
    return Renderer().render("docs/package/packages_index.rst.j2", {"landings": landings})


def render_standalone_conf(package: Package) -> str:
    """Render the default ``conf.py`` for a package without its own."""
    return Renderer().render("docs/package/conf.py.j2", {"project": repr(display_title(package))})


def display_title(package: Package) -> str:
    """Return the manifest ``title``, falling back to the package ID."""
    title = package.title
    return title if title is not None and title.strip() else package.name


def _reject_overlap(package: Package, dest: Path) -> None:
    docs_dir = package.docs_dir
    inside_docs = (
        docs_dir is not None
        and dest.is_relative_to(docs_dir)
        and (dest == docs_dir or dest.relative_to(docs_dir).parts[0] not in _SKIP_NAMES)
    )
    if inside_docs or package.root.is_relative_to(dest):
        raise DocsError(
            f"Cannot prepare docs for '{package.name}' into {dest}: it overlaps the package "
            "sources. Use a separate build directory, e.g. `datax-rt package docs --output`."
        )


def _claim_destination(dest: Path) -> Path:
    """Create *dest* and mark it generated; refuse a directory with content we do not own."""
    marker = dest / GENERATED_MARKER
    foreign = dest.exists() and not (
        dest.is_dir() and (marker.is_file() or not any(dest.iterdir()))
    )
    if foreign:
        raise DocsError(
            f"Cannot prepare docs into {dest}: it is not empty and was not generated by "
            "datax-rt, so its contents would be deleted. Use a new or empty directory."
        )
    dest.mkdir(parents=True, exist_ok=True)
    marker.touch()
    return marker


def _copy_if_changed(source: Path, target: Path) -> None:
    # copy2 keeps mtimes so Sphinx only re-reads pages that actually changed.
    if target.is_file():
        source_stat = source.stat()
        target_stat = target.stat()
        if (
            source_stat.st_size == target_stat.st_size
            and source_stat.st_mtime_ns == target_stat.st_mtime_ns
        ):
            return
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(source, target)


def _write_if_changed(path: Path, content: str) -> None:
    if path.is_file() and path.read_text(encoding="utf-8") == content:
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")


def _relocate_rst_includes(original: Path, target: Path, docs_root: Path) -> str:
    """Keep README includes outside the docs tree pointing at their original sources."""
    content = original.read_text(encoding="utf-8")

    def relocate_include(match: re.Match[str]) -> str:
        included = Path(match.group(2).strip())
        if included.is_absolute():
            return match.group(0)
        resolved = (original.parent / included).resolve()
        if resolved.is_relative_to(docs_root.resolve()):
            return match.group(0)
        return match.group(1) + Path(os.path.relpath(resolved, target.parent)).as_posix()

    return re.sub(
        r"^([ \t]*\.\. include::[ \t]+)([^\r\n]+)",
        relocate_include,
        content,
        flags=re.MULTILINE,
    )


def _sync_tree(source: Path, dest: Path) -> set[Path]:
    synced: set[Path] = set()
    for dirpath, dirnames, filenames in os.walk(source):
        dirnames[:] = sorted(
            name for name in dirnames if name not in _SKIP_NAMES and not name.startswith(".")
        )
        relative = Path(dirpath).relative_to(source)
        for name in sorted(filenames):
            if name in _SKIP_NAMES or name.startswith("."):
                continue
            target = dest / relative / name
            original = Path(dirpath) / name
            if original.suffix == ".rst":
                target.parent.mkdir(parents=True, exist_ok=True)
                _write_if_changed(target, _relocate_rst_includes(original, target, source))
            else:
                _copy_if_changed(original, target)
            synced.add(target)
    return synced


def _prune(dest: Path, expected: set[Path]) -> None:
    for dirpath, _dirnames, filenames in os.walk(dest, topdown=False):
        directory = Path(dirpath)
        for name in filenames:
            path = directory / name
            if path not in expected:
                path.unlink()
        if directory != dest and not any(directory.iterdir()):
            directory.rmdir()


def _generate_components(package: Package, output_dir: Path) -> list[Path]:
    modules_dir = package.modules_dir
    if modules_dir is None:
        return []

    from datax_rt.codegen.docs import generate_component_docs

    generated = generate_component_docs(
        [modules_dir],
        output_dir,
        title="Component Catalog",
        descriptor_reference=None,
    )
    # Only the catalog index means the package has no component descriptors.
    return generated if len(generated) > 1 else []


def _section_title(directory: Path) -> str:
    if directory.name == "api":
        return "API Reference"
    words = re.split(r"[-_\s]+", directory.name)
    return " ".join(
        word.upper() if len(word) <= _ACRONYM_MAX_LEN else word.capitalize() for word in words
    )


def _section_entries(dest: Path, synced: set[Path]) -> tuple[list[str], dict[Path, list[str]]]:
    """Return the landing toctree entries and the entries of each generated section page.

    Every directory becomes a section page listing its pages and sub-sections; a
    directory with its own ``index`` page keeps it and owns everything beneath it.
    """
    root = Path()
    sources = sorted(
        path.relative_to(dest)
        for path in synced
        if path.suffix in _SOURCE_SUFFIXES and not path.name.startswith("_")
    )
    owned = {path.parent for path in sources if path.stem == "index" and path.parent != root}
    pages: dict[Path, list[str]] = defaultdict(list)
    children: dict[Path, set[Path]] = defaultdict(set)
    for relative in sources:
        if any(parent in owned for parent in relative.parents if parent != relative.parent):
            continue
        if relative.parent in owned:
            if relative.stem != "index":
                continue
        else:
            pages[relative.parent].append(relative.stem)
        node = relative.parent
        while node != root:
            children[node.parent].add(node)
            node = node.parent

    def entries(directory: Path) -> list[str]:
        order = {"getting-started": 0, "examples": 1, "architecture": 2, "developer-guide": 3}
        subsections = sorted(
            children.get(directory, ()),
            key=lambda path: (path.name == "api", order.get(path.name, 4), path.name),
        )
        return [*pages.get(directory, []), *(f"{child.name}/index" for child in subsections)]

    directories = set(pages) | {child for group in children.values() for child in group}
    sections = {
        directory: entries(directory)
        for directory in directories
        if directory != root and directory not in owned
    }
    return entries(root), sections


def _readme_for_docs(package: Package, readme: Path) -> str:
    """Return README text prepared for inclusion under the generated package title."""
    text = readme.read_text(encoding="utf-8")
    # README links are relative to the package root; the landing page sits at the docs root.
    if readme.suffix == ".rst":
        if package.docs_dir is None:
            return text
        prefix = package.docs_dir.relative_to(package.root).as_posix()
        return re.sub(
            rf"^(\.\. _[^:\n]+: )(\./)?{re.escape(prefix)}/([^\s#]+)\.(?:rst|md)(#[^\s]+)?$",
            r"\1\3.html\4",
            text,
            flags=re.MULTILINE,
        )
    if package.docs_dir is None:
        return _drop_leading_h1(text)
    prefix = package.docs_dir.relative_to(package.root).as_posix()
    text = re.sub(rf"\]\((?:\./)?{re.escape(prefix)}/", "](", text)
    return _drop_leading_h1(text)


def _drop_leading_h1(text: str) -> str:
    """Remove the README's own top-level title; the landing page supplies it."""
    lines = text.splitlines(keepends=True)
    in_comment = False
    for index, line in enumerate(lines):
        stripped = line.strip()
        if in_comment:
            in_comment = "-->" not in stripped
            continue
        if not stripped:
            continue
        if stripped.startswith("<!--"):
            in_comment = "-->" not in stripped
            continue
        if re.match(r"#\s", stripped):
            del lines[index]
        break
    return "".join(lines)


def _write_landing(
    package: Package,
    dest: Path,
    synced: set[Path],
    *,
    has_components: bool,
) -> set[Path]:
    written: set[Path] = set()
    readme_name: str | None = None
    readme = find_readme(package)
    if readme is not None:
        target = dest / f"{README_STEM}{readme.suffix}"
        _write_if_changed(target, _readme_for_docs(package, readme))
        written.add(target)
        readme_name = target.name

    renderer = Renderer()
    landing_entries, sections = _section_entries(dest, synced)
    if has_components:
        api = Path("api")
        if api not in sections and not any(
            dest / f"api/index{suffix}" in synced for suffix in _SOURCE_SUFFIXES
        ):
            sections[api] = []
        if api in sections:
            sections[api].append(f"../{COMPONENTS_DOC}")
        if "api/index" not in landing_entries:
            landing_entries.append("api/index")
    for directory, entries in sections.items():
        section = dest / directory / "index.md"
        _write_if_changed(
            section,
            renderer.render(
                "docs/package/section_index.md.j2",
                {"title": _section_title(directory), "entries": entries},
            ),
        )
        written.add(section)

    description = package.description
    suffix = ".rst" if readme_name and readme_name.endswith(".rst") else ".md"
    content = renderer.render(
        f"docs/package/index{suffix}.j2",
        {
            "title": display_title(package),
            "description": description,
            "readme": readme_name,
            "entries": landing_entries,
        },
    )
    index = dest / f"index{suffix}"
    _write_if_changed(index, content)
    written.add(index)
    return written


def _doxygen_inputs(package: Package) -> list[Path]:
    candidates = [package.targets_dir, package.modules_dir]
    existing = [path for path in dict.fromkeys(candidates) if path is not None]
    # Nested inputs would make Doxygen parse the same headers twice.
    return [
        path
        for path in existing
        if not any(other != path and path.is_relative_to(other) for other in existing)
    ]


def _headers(roots: list[Path]) -> list[Path]:
    return sorted(
        path
        for root in roots
        for path in root.rglob("*")
        if path.suffix in _HEADER_SUFFIXES and path.is_file()
    )


def _doxygen_config(package: Package) -> tuple[str, list[Path]] | None:
    inputs = _doxygen_inputs(package)
    headers = _headers(inputs)
    if not headers:
        return None
    config = Renderer().render(
        "docs/package/Doxyfile.j2",
        {"project": package.name, "inputs": [path.as_posix() for path in inputs]},
    )
    return config, headers


def _run_doxygen(package: Package, output_dir: Path, warnings: list[str]) -> Path | None:
    resolved = _doxygen_config(package)
    if resolved is None:
        return None
    config, headers = resolved

    output_dir = output_dir.resolve()
    xml_dir = output_dir / "xml"
    config += (
        f'\nOUTPUT_DIRECTORY = "{output_dir.as_posix()}"\nGENERATE_XML = YES\nXML_OUTPUT = xml\n'
    )

    digest = hashlib.sha256(config.encode("utf-8"))
    for header in headers:
        stat = header.stat()
        digest.update(f"{header}\0{stat.st_mtime_ns}\0{stat.st_size}\n".encode())
    stamp = digest.hexdigest()
    stamp_file = output_dir / _STAMP_NAME
    if (
        (xml_dir / "index.xml").is_file()
        and stamp_file.is_file()
        and stamp_file.read_text(encoding="utf-8") == stamp
    ):
        return xml_dir

    doxygen = shutil.which("doxygen")
    if doxygen is None:
        warnings.append(
            f"doxygen not found; skipping API reference generation for package '{package.name}'"
        )
        return None

    output_dir.mkdir(parents=True, exist_ok=True)
    try:
        result = subprocess.run(  # noqa: S603 - fixed executable, config passed on stdin
            [doxygen, "-"],
            input=config,
            text=True,
            cwd=package.root,
            capture_output=True,
            check=False,
        )
    except OSError as exc:
        raise DocsError(f"Could not run doxygen for package '{package.name}': {exc}") from exc
    if result.returncode != 0:
        raise DocsError(f"Doxygen failed for package '{package.name}':\n{result.stderr}")
    if result.stderr.strip():
        logger.info("doxygen output for package '%s':\n%s", package.name, result.stderr.strip())
    if not (xml_dir / "index.xml").is_file():
        warnings.append(
            f"doxygen exited successfully but wrote no XML for package '{package.name}'; "
            "the API reference is skipped"
        )
        return None
    stamp_file.write_text(stamp, encoding="utf-8")
    return xml_dir
