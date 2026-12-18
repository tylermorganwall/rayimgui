# R_LIBS selects the installed native provider used by this macOS-only test.
source("dev/tools/helpers.R")
if (Sys.info()[["sysname"]] != "Darwin") {
  stop("This test requires Cocoa")
}
with_work(function(work) {
  stopifnot(file.copy(
    "dev/tools/cocoa-input-test.mm",
    file.path(work, "input.mm")
  ))
  # Use R's configured C++ flags for Objective-C++, whose rule can omit them.
  r <- file.path(R.home("bin"), "R")
  flags <- run(r, c("CMD", "config", "CXXFLAGS"), echo = FALSE)$stdout
  compiler <- run(r, c("CMD", "config", "CXX"), echo = FALSE)$stdout
  standard <- regmatches(compiler, gregexpr("-std=[^[:space:]]+", compiler))[[
    1
  ]]
  env <- c(
    PKG_CPPFLAGS = paste(
      paste(standard, collapse = " "),
      trimws(flags),
      paste0("-I", shQuote(file.path(root, "inst/include")))
    ),
    PKG_LIBS = "-framework Cocoa"
  )
  run(r, c("CMD", "SHLIB", "input.mm"), wd = work, env = env)
  # A build-only runner may have no Aqua session. Compile the harness even
  # there, but never report its interactive checks as having passed.
  strict <- identical(Sys.getenv("RAYIMGUI_REQUIRE_COCOA_INPUT"), "true")
  uid <- run("/usr/bin/id", "-u", echo = FALSE)$stdout
  desktop <- run(
    "/bin/launchctl",
    c("print", paste0("gui/", trimws(uid))),
    echo = FALSE,
    error_on_status = FALSE
  )
  if (desktop$status != 0L) {
    if (strict) stop("Cocoa input requires an Aqua session")
    message("SKIP: no Aqua session for the Cocoa input test")
    return(invisible(NULL))
  }
  writeLines(
    c(
      'library(rayimgui)',
      'dyn.load("input.so")',
      'interactive_checked <- .Call("cocoa_input_test")',
      'if (identical(Sys.getenv("RAYIMGUI_REQUIRE_COCOA_INPUT"), "true")) {',
      '  stopifnot(isTRUE(interactive_checked))',
      '}'
    ),
    file.path(work, "test.R")
  )
  run(
    file.path(R.home("bin"), "Rscript"),
    c("--vanilla", "test.R"),
    wd = work,
    timeout = 60
  )
})
