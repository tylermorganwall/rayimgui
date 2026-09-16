#!/usr/bin/env python3
"""Offline reconstruction of GLFW's pinned mapping source from normalized rows.

Rows are losslessly extracted from the pinned generated source. They carry the
SDL mapping notice in mappings.h.in; no live gamecontroller database is fetched.
"""
import json
import pathlib

root = pathlib.Path(__file__).resolve().parent.parent
source = root / "src/vendor/glfw/src"
text = (source / "mappings.h.in").read_text()
data = json.loads((root / "inst/vendor/glfw-mapping-inputs.json").read_text())
for key, value in data.items():
    text = text.replace("@" + key + "@", value)
if text != (source / "mappings.h").read_text():
    raise SystemExit("Regenerated mapping header differs")
print("PASS: normalized pinned mapping records reproduce mappings.h")
