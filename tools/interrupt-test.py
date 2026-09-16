#!/usr/bin/env python3
"""Opt-in R-loaded native interrupt/cleanup test, with a hard timeout."""
import os
import pathlib
import signal
import subprocess
import tempfile
import time

with tempfile.TemporaryDirectory(prefix="rimgui interrupt ") as directory:
    script = pathlib.Path(directory) / "interrupt.R"
    script.write_text('''library(rimgui)
interrupted <- FALSE
tryCatch(demo_editor(frames=10000L), interrupt=function(e) interrupted <<- TRUE)
stopifnot(interrupted)
stopifnot(demo_editor(frames=2L, hidden=TRUE) == 2)
api <- acquire_api()
unloadNamespace("rimgui")
stopifnot(rimgui::demo_editor(frames=2L, hidden=TRUE) == 2)
cat("PASS: interrupt propagated, cleanup completed, reopen and reload succeeded\\n")
''')
    process = subprocess.Popen(["Rscript", "--vanilla", str(script)],
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                               text=True, start_new_session=True)
    try:
        time.sleep(2)
        if process.poll() is not None:
            raise RuntimeError("Editor exited before interrupt")
        os.kill(process.pid, signal.SIGINT)
        output, _ = process.communicate(timeout=20)
        print(output)
        if process.returncode:
            raise SystemExit(process.returncode)
    finally:
        if process.poll() is None:
            os.killpg(process.pid, signal.SIGKILL)
            process.wait()
