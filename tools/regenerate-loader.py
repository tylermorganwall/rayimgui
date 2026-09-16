#!/usr/bin/env python3
"""Verify local generator inputs and reproduce the upstream loader offline."""
import hashlib
import json
import pathlib
import subprocess
import sys
import tempfile

root = pathlib.Path(__file__).resolve().parent.parent
directory = root / "inst/vendor/generator"
manifest = json.loads((root / "inst/vendor/generator.json").read_text())
for name, digest in manifest["files"].items():
    if hashlib.sha256((directory / name).read_bytes()).hexdigest() != digest:
        raise SystemExit("Generator input checksum mismatch: " + name)
with tempfile.TemporaryDirectory() as work:
    output = pathlib.Path(work) / "loader.h"
    subprocess.run([sys.executable, str(directory / "gl3w_gen.py"),
                    "--root", str(directory), "--output", str(output), "--ref",
                    str(root / "src/vendor/imgui/backends/imgui_impl_opengl3.cpp"),
                    str(directory / "extra_symbols.txt")], check=True)
    if output.read_bytes() != (root / "src/vendor/imgui/backends/imgui_impl_opengl3_loader.h").read_bytes():
        raise SystemExit("Regenerated loader differs")
print("PASS: pinned generator and Khronos inputs reproduce the loader byte for byte")
