# Test a second native client's context across an editor session.
stopifnot(rayimgui::build_info()$native)
work <- tempfile("rayimgui lifecycle ")
dir.create(work)
stopifnot(file.copy("dev/tools/lifecycle-spike.c", file.path(work, "spike.c")))
includes <- vapply(
  c("glfwr", "rayimgui"),
  function(pkg) {
    system.file("include", package = pkg, mustWork = TRUE)
  },
  ""
)
writeLines(
  paste("PKG_CPPFLAGS =", paste0("-I", shQuote(includes), collapse = " ")),
  file.path(work, "Makevars")
)
setwd(work)
status <- system2(file.path(R.home("bin"), "R"), c("CMD", "SHLIB", "spike.c"))
if (status != 0L) {
  stop("Lifecycle spike compilation failed")
}
dll <- dyn.load(paste0("spike", .Platform$dynlib.ext))
stopifnot(isTRUE(.Call(getNativeSymbolInfo("spike", dll))))
dyn.unload(dll[["path"]])
cat(
  "PASS: a second GLFW client retained its window and current context across editor sessions.\n"
)
