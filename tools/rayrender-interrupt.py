#!/usr/bin/env python3
"""Explicit native integration test with interrupt and a hard process timeout."""
import os
import pathlib
import signal
import subprocess
import sys
import tempfile
import time

if len(sys.argv) != 3:
    raise SystemExit("Usage: rayrender-interrupt.py RAYRENDER_LIBRARY PROVIDER_LIBRARY")
with tempfile.TemporaryDirectory(prefix="rayrender-native-interrupt-") as directory:
    script = pathlib.Path(directory) / "test.R"
    script.write_text('''args <- commandArgs(TRUE)
.libPaths(c(args, .libPaths()))
library(rayrender)
scene <- sphere(material=diffuse(color="orange"))
render <- function(samples) render_scene(scene, width=64, height=64,
    samples=samples, sample_method="random", ambient_light=TRUE,
    lookfrom=c(0,0,5), lookat=c(0,0,0), parallel=TRUE,
    progress=FALSE, plot_scene=FALSE, denoise=FALSE,
    preview=TRUE, interactive=FALSE, gui="imgui")
options(cores=2)
interrupted <- FALSE
tryCatch(render(1000000), interrupt=function(e) interrupted <<- TRUE)
stopifnot(interrupted)
render(2)
unloadNamespace("rimgui")
render(2)
cat("PASS: rayrender worker interrupt propagated; native cleanup, reopen and reload succeeded\\n")
''')
    process = subprocess.Popen(["Rscript", "--vanilla", str(script), *sys.argv[1:]],
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                               text=True, start_new_session=True)
    try:
        time.sleep(4)
        if process.poll() is not None:
            raise RuntimeError("Render exited before interrupt: " + process.communicate()[0])
        os.kill(process.pid, signal.SIGINT)
        output, _ = process.communicate(timeout=30)
        print(output)
        if process.returncode:
            raise SystemExit(process.returncode)
    finally:
        if process.poll() is None:
            os.killpg(process.pid, signal.SIGKILL)
            process.wait()
