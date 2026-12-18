# R CMD check can return success on warnings. Check the summary because
# individual checks can include a timing field before their result.
log <- readLines("rayimgui.Rcheck/00check.log", warn = FALSE)
status <- grep("^Status: ", log, value = TRUE)
stopifnot(length(status) == 1L)
if (grepl("^Status: (OK|[0-9]+ NOTEs?)$", status)) {
  quit(status = 0L)
}

# The development build can use glfwr before its release. Only allow the
# exact missing-dependency warning, never a second warning or an error.
incoming <- which(startsWith(log, "* checking CRAN incoming feasibility"))
if (Sys.getenv("GLFWR_PUBLISHED") == "false" &&
    grepl("^Status: 1 WARNING(, [0-9]+ NOTEs?)?$", status) &&
    length(incoming) == 1L && endsWith(log[incoming], "WARNING")) {
  end <- which(startsWith(log, "* checking ") & seq_along(log) > incoming)[1L]
  details <- trimws(log[seq.int(incoming + 1L, end - 1L)])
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
stop("Unexpected R CMD check result. See rayimgui.Rcheck/00check.log")
