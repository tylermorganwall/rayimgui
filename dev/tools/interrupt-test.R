# Opt-in native interruption test. The child is always reaped, including on timeout.
source("dev/tools/helpers.R")
need("processx")
with_work(function(work) {
  script <- file.path(work, "interrupt.R")
  writeLines(
    c(
      'library(rayimgui)',
      'interrupted <- FALSE',
      'cat("READY\\n"); flush.console()',
      'tryCatch(demo_editor(frames=10000L), interrupt=function(e) interrupted <<- TRUE)',
      'stopifnot(interrupted)',
      'stopifnot(demo_editor(frames=2L, hidden=TRUE) == 2)',
      'api <- acquire_api()',
      'unloadNamespace("rayimgui")',
      'stopifnot(rayimgui::demo_editor(frames=2L, hidden=TRUE) == 2)',
      'cat("PASS: interrupt propagated, cleanup completed, reopen and reload succeeded\\n")'
    ),
    script
  )
  child <- processx::process$new(
    file.path(R.home("bin"), "Rscript"),
    c("--vanilla", script),
    stdout = "|",
    stderr = "2>&1",
    cleanup_tree = TRUE
  )
  on.exit(if (child$is_alive()) child$kill_tree(), add = TRUE)
  deadline <- Sys.time() + 20
  ready <- FALSE
  while (child$is_alive() && Sys.time() < deadline && !ready) {
    child$poll_io(100)
    lines <- child$read_output_lines()
    cat(lines, sep = "\n")
    ready <- "READY" %in% lines
  }
  if (!ready) {
    stop("Editor did not start before timeout")
  }
  Sys.sleep(2)
  if (!child$is_alive()) {
    stop("Editor exited before interrupt")
  }
  child$interrupt()
  child$wait(20000)
  if (child$is_alive()) {
    stop("Editor failed to exit after interrupt")
  }
  cat(child$read_all_output())
  if (child$get_exit_status() != 0L) stop("Interrupt regression failed")
})
