# Build consumers before the provider, each command in a fresh R process.
root <- normalizePath(".")
work <- file.path(tempdir(), "rayimgui optional proof with spaces")
dir.create(work, recursive = TRUE, showWarnings = FALSE)
lib <- file.path(work, "library with spaces")
dir.create(lib, showWarnings = FALSE)
file.copy("dev/consumer", work, recursive = TRUE)
consumer <- file.path(work, "consumer")
r <- file.path(R.home("bin"), "R")
rs <- file.path(R.home("bin"), "Rscript")
run <- function(args) {
  status <- system2(r, args)
  if (status != 0L) stop("R command failed")
}
script <- function(code) {
  file <- file.path(work, "case.R")
  writeLines(c(paste0(".libPaths(c(", deparse(lib), ", .libPaths()))"), code), file)
  status <- system2(rs, c("--vanilla", shQuote(file)))
  if (status != 0L) stop("Consumer proof failed")
}
script('stopifnot(!requireNamespace("rayimgui", quietly = TRUE))')
run(c(
  "CMD",
  "INSTALL",
  "--preclean",
  paste0("--library=", shQuote(lib)),
  shQuote(consumer)
))
script(c(
  'library(rayimguiconsumer)',
  'stopifnot(!"rayimgui" %in% loadedNamespaces())',
  'stopifnot(run_editor("none")$path == "none")',
  'stopifnot(run_editor("legacy")$path == "legacy")',
  'stopifnot(run_editor("auto")$reason == "provider_absent")',
  'stopifnot(inherits(tryCatch(run_editor("imgui"), error = identity), "rayimgui_consumer_unavailable"))',
  'stopifnot(!"rayimgui" %in% loadedNamespaces())'
))
dll <- list.files(
  file.path(lib, "rayimguiconsumer", "libs"),
  recursive = TRUE,
  full.names = TRUE,
  pattern = "\\.(so|dll)$"
)
before <- tools::md5sum(dll)
# Copy source with spaces; compilation must never rely on the checkout path.
provider <- file.path(work, "provider source with spaces")
dir.create(provider, showWarnings = FALSE)
inputs <- c(
  "DESCRIPTION",
  "LICENSE",
  "NAMESPACE",
  "configure",
  "configure.win",
  "tools",
  "cleanup",
  "cleanup.win",
  "cleanup.R",
  "R",
  "src",
  "inst",
  "man"
)
file.copy(inputs, provider, recursive = TRUE)
# Prove user Makevars flags reach the actual vendored compilation. This modifies
# only the temporary fixture copy and uses the user's existing Makevars first.
makevars <- file.path(work, "user Makevars")
original_makevars <- Sys.getenv("R_MAKEVARS_USER", path.expand("~/.R/Makevars"))
settings <- if (file.exists(original_makevars)) {
  readLines(original_makevars, warn = FALSE)
} else {
  character()
}
writeLines(
  c(
    settings,
    "CPPFLAGS += -DRAYIMGUI_USER_FLAG_TEST=1",
    "CXXFLAGS += -fno-omit-frame-pointer"
  ),
  makevars
)
cat(
  "\n#ifndef RAYIMGUI_USER_FLAG_TEST\n#error User Makevars flags were lost\n#endif\n",
  file = file.path(provider, "src", "rayimgui_config.h"),
  append = TRUE
)
Sys.setenv(R_MAKEVARS_USER = makevars)
run(c(
  "CMD",
  "INSTALL",
  "--preclean",
  "--configure-args=--with-gui=none",
  paste0("--library=", shQuote(lib)),
  shQuote(provider)
))
stopifnot(identical(before, tools::md5sum(dll)))
script(c(
  'library(rayimguiconsumer)',
  'stopifnot(run_editor("none")$path == "none", run_editor("legacy")$path == "legacy")',
  'stopifnot(!"rayimgui" %in% loadedNamespaces())',
  'for (client in c("c", "cpp")) {',
  '  stopifnot(run_editor("auto", headless = TRUE, client = client)$frames == 3)',
  '  stopifnot(run_editor("imgui", headless = TRUE, client = client)$path == "imgui")',
  '  stopifnot(run_editor("auto", client = client)$path == "legacy")',
  '  error = tryCatch(run_editor("auto", headless = TRUE, fail_callback = TRUE, client = client), error = identity)',
  '  stopifnot(inherits(error, "error"), !inherits(error, "rayimgui_consumer_unavailable"))',
  '}',
  'stopifnot(validate_handle(NULL) == 2L, validate_handle(1) == 2L)',
  'api = rayimgui::acquire_api(); stopifnot(validate_handle(api) == 0L)',
  'stopifnot(.Call(rayimguiconsumer:::C_consumer_getter, api))',
  'restored = unserialize(serialize(api, NULL)); stopifnot(validate_handle(restored) == 2L)',
  'rayimgui::release_api(api); stopifnot(validate_handle(api) == 2L)',
  'api = rayimgui::acquire_api(); unloadNamespace("rayimgui"); stopifnot(validate_handle(api) == 2L)',
  'stopifnot(run_editor("auto", headless = TRUE)$frames == 3)',
  'gctorture(TRUE); api = rayimgui::acquire_api(); stopifnot(validate_handle(api) == 0L); rayimgui::release_api(api); gctorture(FALSE)'
))
if (Sys.info()[["sysname"]] == "Darwin") {
  deps <- system2("otool", c("-L", shQuote(dll)), stdout = TRUE)
  refs <- system2("nm", c("-u", shQuote(dll)), stdout = TRUE)
} else if (.Platform$OS.type != "windows") {
  deps <- system2("ldd", shQuote(dll), stdout = TRUE)
  refs <- system2("nm", c("-u", shQuote(dll)), stdout = TRUE)
} else {
  deps <- system2("objdump", c("-p", shQuote(dll)), stdout = TRUE)
  refs <- system2("nm", c("-u", shQuote(dll)), stdout = TRUE)
}
cat(deps, refs, sep = "\n")
stopifnot(
  !any(grepl(
    "(lib(rayimgui|imgui|glfw)|ImGui|ImGuizmo|_glfw|_gl[A-Z]|OpenGL)",
    c(deps, refs)
  ))
)
cat(
  "PASS: consumer built without provider; later install enabled C/C++ editor without rebuilding.\n"
)
cat("Library:", lib, "\n")
