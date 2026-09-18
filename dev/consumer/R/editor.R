#' Exercise an optional native provider
#' @param gui Default `"auto"`. One of auto, imgui, legacy or none.
#' @param frames Default `3L`. Bounded frame count.
#' @param headless Default `FALSE`. Explicit headless developer test.
#' @param client Default `"c"`. Use the C or C++ native client.
#' @param fail_callback Default `FALSE`. Inject a consumer callback failure.
#' @return A list describing the selected path and completed frames.
#' @export
run_editor <- function(
  gui = c("auto", "imgui", "legacy", "none"),
  frames = 3L,
  headless = FALSE,
  client = c("c", "cpp"),
  fail_callback = FALSE
) {
  gui <- match.arg(gui)
  client <- match.arg(client)
  stopifnot(
    length(frames) == 1L,
    is.finite(frames),
    frames > 0,
    frames <= .Machine$integer.max
  )
  # Fixture stand-ins make fallback decisions observable without copying the
  # downstream platform-specific preview implementation.
  legacy <- function(reason = NULL) {
    list(path = "legacy", frames = 0L, reason = reason)
  }
  if (gui == "none") {
    return(list(path = "none", frames = 0L))
  }
  if (gui == "legacy") {
    return(legacy())
  }
  unavailable <- function(reason) {
    if (gui == "auto") {
      return(legacy(reason))
    }
    stop(structure(
      list(message = paste("rayimgui unavailable:", reason), call = NULL),
      class = c("rayimgui_consumer_unavailable", "error", "condition")
    ))
  }
  if (!requireNamespace("rayimgui", quietly = TRUE)) {
    return(unavailable("provider_absent"))
  }
  # Only the typed ABI-acquisition condition is eligible for fallback.
  handle <- tryCatch(
    rayimgui::acquire_api(major = 1L),
    rayimgui_unavailable = identity
  )
  if (inherits(handle, "rayimgui_unavailable")) {
    return(unavailable(handle$reason))
  }
  on.exit(rayimgui::release_api(handle), add = TRUE)
  result <- .Call(
    if (client == "c") C_consumer_run_c else C_consumer_run_cpp,
    handle,
    as.integer(frames),
    as.logical(headless),
    as.logical(fail_callback)
  )
  if (result$status %in% c(2L, 3L, 4L)) {
    return(unavailable(result$reason))
  }
  result
}

#' Validate an API handle in native code
#' @param handle A provider handle or malformed test value.
#' @return The native validation status code.
#' @export
validate_handle <- function(handle) .Call(C_consumer_validate, handle)
