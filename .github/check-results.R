# R CMD check may return success even when it reports a warning.
log <- readLines("rayimgui.Rcheck/00check.log", warn = FALSE)
warnings <- grep("\\.\\.\\. WARNING$", log)
if (!length(warnings)) {
  quit(status = 0L)
}

# This one incoming warning is expected only while testing an unpublished
# glfwr checkout. Never allow it in a CRAN-only release check.
if (Sys.getenv("GLFWR_PUBLISHED") == "false" && length(warnings) == 1L &&
    startsWith(log[warnings], "* checking CRAN incoming feasibility")) {
  end <- which(startsWith(log, "* checking ") & seq_along(log) > warnings)[1L]
  details <- trimws(log[seq.int(warnings + 1L, end - 1L)])
  details <- details[nzchar(details) & !startsWith(details, "Maintainer:")]
  expected <- c(
    "New submission",
    "Strong dependencies not in the CRAN or BioC software repositories:",
    "glfwr"
  )
  if (identical(details, expected)) {
    message("Development check only. A release requires glfwr on CRAN.")
    quit(status = 0L)
  }
}
stop("Unexpected R CMD check warning. See rayimgui.Rcheck/00check.log")
