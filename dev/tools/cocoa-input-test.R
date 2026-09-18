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
  run(
    file.path(R.home("bin"), "Rscript"),
    c(
      "--vanilla",
      "-e",
      'library(rayimgui); dyn.load("input.so"); invisible(.Call("cocoa_input_test"))'
    ),
    wd = work
  )
})
