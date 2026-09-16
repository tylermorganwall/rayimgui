# Remove only known generated package files and objects listed by configure.
if (file.exists("src/build-products.txt")) {
  products <- readLines("src/build-products.txt", warn = FALSE)
  valid <- grepl("^src/[A-Za-z0-9_./-]+$", products) &
    !grepl("\\.\\.", products)
  unlink(products[valid])
}
# Objects for another previously selected backend can remain after a switch.
# Enumerate only this package's known source inputs, never arbitrary *.o files.
glfw_sources <- list.files(
  "src/vendor/glfw/src",
  pattern = "\\.[cm]$",
  full.names = TRUE
)
known <- c(
  sub("\\.[cm]$", ".o", glfw_sources),
  "src/backend_glfw.o",
  "src/backend_none.o",
  "src/vendor/imgui/backends/imgui_impl_opengl3.o"
)
unlink(known)
unlink(c(
  "src/Makevars",
  "src/Makevars.win",
  "src/build_config.h",
  "src/build-products.txt"
))
