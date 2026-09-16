#!/usr/bin/env python3
"""Maintainer-time protocol sync/check. Never called during installation."""
import hashlib
import pathlib
import sys

root = pathlib.Path(__file__).resolve().parent.parent
pairs = [(root / "inst/include/rimgui" / name,
          root / "inst/consumer/src/rimgui" / name)
         for name in ("rimgui_api.h", "rimgui_r.h", "LICENSE.protocol")]
pairs.append((root / "inst/examples/editor_client.h", root / "inst/consumer/src/editor_client.h"))
check = "--check" in sys.argv
for source, target in pairs:
    data = source.read_bytes()
    if check:
        if not target.exists() or data != target.read_bytes():
            raise SystemExit("Outdated consumer copy: " + str(target))
    else:
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
    print(hashlib.sha256(data).hexdigest(), str(target.relative_to(root)))
