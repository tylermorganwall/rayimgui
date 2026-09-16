#!/usr/bin/env python3
"""Verify every vendored source/license and its recorded local patch output."""
import hashlib
import json
import pathlib

root = pathlib.Path(__file__).resolve().parent.parent
for library in json.loads((root / "inst/vendor/manifest.json").read_text()):
    files = dict(library["files"])
    files.update(library.get("patched_files", {}))
    for name, digest in files.items():
        path = root / "src/vendor" / library["name"] / name
        if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise SystemExit("Vendor mismatch: " + str(path))
print("PASS: source and patch checksums")
