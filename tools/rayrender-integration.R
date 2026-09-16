# Developer test for the disposable tree from rayrender-patch.py.
# Run in separate R processes with no provider, a headless provider, and (only
# with explicit --native) a native provider. Native runs finish after 4 samples.
args <- commandArgs(TRUE)
stopifnot(length(args) >= 1L)
.libPaths(c(args[[1]], if (length(args) >= 2L) args[[2]], .libPaths()))
native <- "--native" %in% args
library(rayrender)
stopifnot(!"rimgui" %in% loadedNamespaces())
scene <- sphere(material = diffuse(color = "orange"))
render <- function(gui, preview = TRUE) {
  set.seed(42)
  render_scene(
    scene,
    width = 32,
    height = 32,
    samples = 4,
    sample_method = "random",
    ambient_light = TRUE,
    lookfrom = c(0, 0, 5),
    lookat = c(0, 0, 0),
    parallel = FALSE,
    progress = FALSE,
    plot_scene = FALSE,
    denoise = FALSE,
    preview = preview,
    interactive = FALSE,
    gui = gui
  )
}
none <- render("none")
stopifnot(!"rimgui" %in% loadedNamespaces(), all(is.finite(none)))
no_preview <- render("auto", FALSE)
stopifnot(!"rimgui" %in% loadedNamespaces(), identical(none, no_preview))
legacy <- render("legacy", FALSE)
stopifnot(!"rimgui" %in% loadedNamespaces(), identical(none, legacy))
provider <- requireNamespace("rimgui", quietly = TRUE)
if (!provider) {
  auto <- render("auto")
  explicit <- tryCatch(render("imgui"), error = identity)
  stopifnot(
    inherits(explicit, "error"),
    grepl("provider_absent", conditionMessage(explicit))
  )
  cat(
    "PASS: patched rayrender loads/renders with provider absent; modes and absence fallback\n"
  )
} else if (!native) {
  stopifnot(rimgui::build_info()$backend == "none")
  auto <- render("auto")
  explicit <- tryCatch(render("imgui"), error = identity)
  stopifnot(
    inherits(explicit, "error"),
    grepl("status 3", conditionMessage(explicit))
  )
  cat(
    "PASS: patched rayrender headless-provider fallback and explicit failure\n"
  )
} else {
  first <- render("imgui")
  second <- render("auto")
  stopifnot(identical(none, first), identical(none, second))
  unloadNamespace("rimgui")
  third <- render("imgui")
  stopifnot(identical(none, third))
  cat(
    "PASS: patched rayrender native image publication, repeated close and provider reload\n"
  )
}
