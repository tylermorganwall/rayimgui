# Developer-time compilation, not needed by installed binary-package users.
root <- normalizePath(".")
work <- tempfile("rayimgui benchmark ")
dir.create(work)
file.copy("dev/tools/benchmark-client.cpp", file.path(work, "benchmark.cpp"))
file.copy("inst/include/rayimgui", work, recursive = TRUE)
setwd(work)
status <- system2(
  file.path(R.home("bin"), "R"),
  c("CMD", "SHLIB", "benchmark.cpp")
)
if (status != 0L) {
  stop("Benchmark client compilation failed")
}
dll <- dyn.load(paste0("benchmark", .Platform$dynlib.ext))
entry <- getNativeSymbolInfo("run_benchmark", dll)
api <- rayimgui::acquire_api()
native <- identical(Sys.getenv("RAYIMGUI_BENCH_NATIVE"), "true")
samples <- .Call(entry, api, native)
rayimgui::release_api(api)
dyn.unload(dll[["path"]])
setwd(root)
labels <- c(
  "native function-pointer dispatch",
  "1 MiB allocation and copy",
  if (native) {
    "1 MiB provider copy and GL upload submission"
  } else {
    "1 MiB provider copy (headless)"
  }
)
print(
  data.frame(
    stage = labels,
    median_ms = apply(samples, 2L, median),
    p95_ms = apply(samples, 2L, quantile, probs = 0.95),
    samples = nrow(samples)
  ),
  row.names = FALSE
)
print(Sys.info()[c("sysname", "release", "machine")])
print(R.version.string)
print(rayimgui::build_info())
cat(
  "Upload includes provider copy and CPU driver submission, not isolated GPU time or scanout.\n"
)
