#!/usr/bin/env python3
"""Developer-only ASan/UBSan run of the actual provider core and native client."""
import os
import pathlib
import shlex
import shutil
import subprocess
import tempfile

root = pathlib.Path(__file__).resolve().parent.parent
with tempfile.TemporaryDirectory(prefix="rimgui sanitizer ") as directory:
    work = pathlib.Path(directory)
    (work / "src").mkdir()
    shutil.copytree(root / "inst/include", work / "inst/include")
    shutil.copytree(root / "inst/examples", work / "inst/examples")
    shutil.copytree(root / "src/vendor", work / "src/vendor",
                    ignore=shutil.ignore_patterns("*.o", "*.so", "*.dll"))
    for name in ["provider.cpp", "backend_none.cpp", "core_tests.cpp", "internal.h", "rimgui_config.h"]:
        shutil.copyfile(root / "src" / name, work / "src" / name)
    (work / "src/build_config.h").write_text('#define RIMGUI_NATIVE 0\n#define RIMGUI_BACKEND "none"\n')
    (work / "src/main.cpp").write_text('''#include "internal.h"
#include <cstdio>
int main() {
    rimgui::initialize(); char message[512] = {};
    int checks = rimgui::core_tests(message, sizeof(message));
    rimgui::teardown();
    if (checks < 0) { std::fprintf(stderr, "%s\\n", message); return 1; }
    std::printf("PASS: %d core checks under ASan/UBSan\\n", checks); return 0;
}
''')
    compiler = shlex.split(subprocess.check_output(["R", "CMD", "config", "CXX"], text=True).strip())
    flags = shlex.split(subprocess.check_output(["R", "CMD", "config", "CXXFLAGS"], text=True).strip())
    sources = ["main.cpp", "provider.cpp", "backend_none.cpp", "core_tests.cpp",
               "vendor/imgui/imgui.cpp", "vendor/imgui/imgui_draw.cpp",
               "vendor/imgui/imgui_tables.cpp", "vendor/imgui/imgui_widgets.cpp",
               "vendor/imguizmo/ImGuizmo.cpp"]
    command = compiler + flags + ["-fsanitize=address,undefined", "-fno-omit-frame-pointer",
        "-I.", "-I../inst/include", "-Ivendor/imgui", "-Ivendor/imguizmo",
        '-DIMGUI_USER_CONFIG="rimgui_config.h"'] + sources + ["-o", str(work / "test-core")]
    subprocess.run(command, cwd=work / "src", check=True)
    env = os.environ.copy()
    env["UBSAN_OPTIONS"] = "halt_on_error=1:print_stacktrace=1"
    if os.uname().sysname == "Darwin":
        env["ASAN_OPTIONS"] = "detect_leaks=0"
    subprocess.run([str(work / "test-core")], cwd=work, env=env, check=True)
