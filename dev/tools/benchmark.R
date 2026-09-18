# Developer benchmark driver. Timings are workload-specific, not a 60 Hz promise.
# Supply callbacks for expensive renderer/sky work through a local R script.
library(rayimgui)
args <- commandArgs(TRUE)
workload <- new.env(parent = globalenv())
if (length(args)) {
  sys.source(args[[1L]], envir = workload)
}
measure <- function(name, fun, n = 31L, batch = 1L) {
  if (is.null(fun)) {
    return(data.frame(
      stage = name,
      median_ms = NA_real_,
      p95_ms = NA_real_,
      samples = 0L
    ))
  }
  fun()
  elapsed <- vapply(
    seq_len(n),
    function(i) {
      start <- proc.time()[["elapsed"]]
      for (j in seq_len(batch)) {
        fun()
      }
      (proc.time()[["elapsed"]] - start) * 1000 / batch
    },
    numeric(1)
  )
  data.frame(
    stage = name,
    median_ms = median(elapsed),
    p95_ms = unname(quantile(elapsed, 0.95)),
    samples = n
  )
}
existing <- new.env(parent = emptyenv())
dispatch_only <- function() existing
rows <- list(measure(
  "R dispatch: return existing handle-like object",
  dispatch_only,
  batch = 100000L
))
stages <- c(
  "model_construction",
  "image_allocation_copy",
  "native_upload",
  "input_to_visible"
)
for (stage in stages) {
  fn <- if (exists(stage, envir = workload, inherits = FALSE)) {
    workload[[stage]]
  } else {
    NULL
  }
  rows[[length(rows) + 1L]] <- measure(stage, fn)
}
rows[[length(rows) + 1L]] <- measure(
  "headless editor open, 3 frames, close",
  function() demo_editor(frames = 3L, headless = TRUE)
)
print(do.call(rbind, rows), row.names = FALSE)
cat(
  "Missing stages are NA, not zero. Headless timings include lifecycle overhead.\n"
)
print(Sys.info()[c("sysname", "release", "machine")])
print(R.version.string)
print(build_info())
