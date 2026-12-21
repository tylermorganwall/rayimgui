# Compile the actual provider core and C client with address/undefined sanitizers.
source("dev/tools/helpers.R")
with_work(function(work) {
  dir.create(file.path(work, "src"))
  dir.create(file.path(work, "inst"))
  stopifnot(file.copy(
    "inst/include",
    file.path(work, "inst"),
    recursive = TRUE
  ))
  stopifnot(file.copy("src/vendor", file.path(work, "src"), recursive = TRUE))
  unlink(list.files(
    file.path(work, "src/vendor"),
    pattern = "\\.(o|so|dll)$",
    recursive = TRUE,
    full.names = TRUE
  ))
  files <- c(
    "provider.cpp",
    "angle_widget.h",
    "file_picker.h",
    "backend_none.cpp",
    "core_tests.cpp",
    "internal.h",
    "editor_client.h",
    "rayimgui_config.h"
  )
  stopifnot(all(file.copy(file.path("src", files), file.path(work, "src"))))
  writeLines(
    c('#define RAYIMGUI_NATIVE 0', '#define RAYIMGUI_BACKEND "none"'),
    file.path(work, "src/build_config.h")
  )
  writeLines(
    c(
      '#include "internal.h"',
      '#include <cstdio>',
      'int main() {',
      '  rayimgui::initialize(); char message[512] = {};',
      '  int checks = rayimgui::core_tests(message, sizeof(message), "picker fixture");',
      '  rayimgui::teardown();',
      '  if (checks < 0) { std::fprintf(stderr, "%s\\n", message); return 1; }',
      '  std::printf("PASS: %d core checks under ASan/UBSan\\n", checks); return 0;',
      '}'
    ),
    file.path(work, "src/main.cpp")
  )
  # Let make interpret R's compiler command and flags, including compiler wrappers.
  r <- file.path(R.home("bin"), "R")
  compiler <- trimws(run(r, c("CMD", "config", "CXX"))$stdout)
  flags <- trimws(run(r, c("CMD", "config", "CXXFLAGS"))$stdout)
  sources <- c(
    "main.cpp",
    "provider.cpp",
    "backend_none.cpp",
    "core_tests.cpp",
    paste0(
      "vendor/imgui/",
      c("imgui", "imgui_draw", "imgui_tables", "imgui_widgets"),
      ".cpp"
    ),
    "vendor/imguizmo/ImGuizmo.cpp"
  )
  writeLines(
    c(
      paste0("CXX = ", compiler),
      paste0("FLAGS = ", flags),
      "all:",
      paste(
        "\t$(CXX) $(FLAGS) -fsanitize=address,undefined -fno-omit-frame-pointer -I. -I../inst/include -Ivendor/imgui -Ivendor/imguizmo -DIMGUI_USER_CONFIG='\"rayimgui_config.h\"'",
        paste(sources, collapse = " "),
        "-o test-core"
      )
    ),
    file.path(work, "src/Makefile")
  )
  run(Sys.getenv("MAKE", "make"), wd = file.path(work, "src"))
  env <- c(UBSAN_OPTIONS = "halt_on_error=1:print_stacktrace=1")
  if (Sys.info()[["sysname"]] == "Darwin") {
    env <- c(env, ASAN_OPTIONS = "detect_leaks=0")
  }
  run(file.path(work, "src/test-core"), wd = work, env = env)
})
