# Explicit developer opt-in. Opens two windows with a bounded lifetime.
root <- normalizePath(".")
source("configure.R")
if (!native) {
  stop("The lifecycle spike requires --with-gui=glfw")
}
work <- tempfile("rayimgui lifecycle ")
dir.create(work)
dir.create(file.path(work, "vendor"))
file.copy("src/vendor/glfw", file.path(work, "vendor"), recursive = TRUE)
file.copy("dev/tools/lifecycle-spike.c", file.path(work, "spike.c"))
writeLines(
  c(
    "PKG_CPPFLAGS = -Ivendor/glfw/include",
    paste("PKG_CPPFLAGS +=", defines),
    paste("PKG_LIBS =", libs),
    paste("OBJECTS = spike.o", paste(glfw, collapse = " ")),
    "all: $(SHLIB)",
    "vendor/glfw/src/%.o: vendor/glfw/src/%.c",
    "\t$(CC) $(ALL_CPPFLAGS) $(ALL_CFLAGS) -DNDEBUG -c $< -o $@",
    "vendor/glfw/src/%.o: vendor/glfw/src/%.m",
    "\t$(OBJC) $(ALL_CPPFLAGS) $(OBJCFLAGS) $(CPICFLAGS) -DNDEBUG -c $< -o $@"
  ),
  file.path(work, "Makevars")
)
setwd(work)
status <- system2(file.path(R.home("bin"), "R"), c("CMD", "SHLIB", "spike.c"))
if (status != 0) {
  stop("Lifecycle spike compilation failed")
}
dll <- dyn.load(paste0("spike", .Platform$dynlib.ext))
stopifnot(isTRUE(.Call(getNativeSymbolInfo("spike", dll))))
dyn.unload(dll[["path"]])
setwd(root)
cat("PASS: Rscript GLFW open, poll, resize, close, reopen, unload.\n")
