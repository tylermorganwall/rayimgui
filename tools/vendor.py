#!/usr/bin/env python3
"""Maintainer-only: verify pinned archives and copy the reviewed source subset.

Download the manifest archive URLs into the supplied directory first. No network
is used here or by package installation. Run from the package root.
"""
import hashlib
import json
import pathlib
import sys
import tarfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
SPECS = [
    ("imgui", "ocornut/imgui", "v1.91.9b-docking",
     "4806a1924ff6181180bf5e4b8b79ab4394118875",
     "cc35a88df717dff3c488e43b4b148dcfe968bd3ff6798f60751b106eb9bcee48"),
    ("imguizmo", "CedricGuillemet/ImGuizmo", "post-1.83, 2025-04-04",
     "2310acda820d7383d4c4884b7945ada92cd16a47",
     "98d0c7250448c81ce380a2995c01c5175692ab9598cdd58d4585c399b61ba178"),
    ("glfw", "glfw/glfw", "3.4",
     "7b6aead9fb88b3623e3b3725ebb42670cbe4c579",
     "169d49096e339caabbc12e1762273c5cb9130a535a282ba46cf5c14ab6e55694"),
]


def wanted(name, rel):
    if name == "imgui":
        return rel in {
            "imgui.cpp", "imgui_draw.cpp", "imgui_tables.cpp", "imgui_widgets.cpp",
            "imgui.h", "imgui_internal.h", "imconfig.h", "imstb_rectpack.h",
            "imstb_textedit.h", "imstb_truetype.h", "LICENSE.txt",
            "backends/imgui_impl_glfw.cpp", "backends/imgui_impl_glfw.h",
            "backends/imgui_impl_opengl3.cpp", "backends/imgui_impl_opengl3.h",
            "backends/imgui_impl_opengl3_loader.h",
            "misc/fonts/binary_to_compressed_c.cpp", "misc/fonts/ProggyClean.ttf", "docs/FONTS.md",
        }
    if name == "imguizmo":
        return rel in {"ImGuizmo.cpp", "ImGuizmo.h", "LICENSE"}
    return (rel.startswith("include/") or
            (rel.startswith("src/") and not rel.startswith("src/wl_")) or
            rel in {"LICENSE.md", "CMakeLists.txt", "CMake/GenerateMappings.cmake"})


manifest = []
for name, repo, tag, commit, sha in SPECS:
    archive = pathlib.Path(sys.argv[1]) / (name + ".tar.gz")
    if hashlib.sha256(archive.read_bytes()).hexdigest() != sha:
        raise SystemExit("Archive checksum mismatch: " + name)
    files = {}
    with tarfile.open(archive) as bundle:
        for member in bundle.getmembers():
            rel = member.name.split("/", 1)[-1]
            if not member.isfile() or not wanted(name, rel):
                continue
            data = bundle.extractfile(member).read()
            target = ROOT / "src" / "vendor" / name / rel
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
            files[rel] = hashlib.sha256(data).hexdigest()
    manifest.append(dict(name=name, repository="https://github.com/" + repo,
                         tag=tag, commit=commit, archive_sha256=sha,
                         archive_url="https://codeload.github.com/" + repo +
                         "/tar.gz/" + commit, files=files, patches=[]))
(ROOT / "inst" / "vendor").mkdir(parents=True, exist_ok=True)
(ROOT / "inst" / "vendor" / "manifest.json").write_text(
    json.dumps(manifest, indent=2) + "\n", encoding="ascii")
