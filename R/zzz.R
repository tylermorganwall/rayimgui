#' @keywords internal
provider_state <- new.env(parent = emptyenv())
provider_state$handles <- list()

# Invalidate acquired handles and close native resources before unloading code.
.onUnload <- function(libpath) {
  .Call(C_rayimgui_shutdown, provider_state$handles)
  provider_state$handles <- list()
  library.dynam.unload("rayimgui", libpath)
}
