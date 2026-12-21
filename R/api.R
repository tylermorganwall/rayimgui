#' Acquire the native editor protocol
#'
#' The handle does not open a display. Pass it to a registered native consumer
#' entry point, and retain it until the native session is closed.
#' @param major Default `1L`. Required protocol major version.
#' @return A classed external pointer. Serialization does not preserve validity.
#' @export
#' @examples
#' api <- acquire_api()
#' release_api(api)
acquire_api <- function(major = 1L) {
  if (length(major) != 1L || is.na(major) || major != 1) {
    stop(structure(
      list(
        message = "Unsupported rayimgui ABI major (available: 1)",
        call = NULL,
        reason = "abi_incompatible"
      ),
      class = c("rayimgui_unavailable", "error", "condition")
    ))
  }
  result <- .Call(C_rayimgui_acquire, as.integer(major))
  provider_state$handles[[length(provider_state$handles) + 1L]] <- result
  result
}

#' Release an API handle
#'
#' Close native sessions before releasing their API handle.
#' @param handle Required; no default. A handle from [acquire_api()].
#' @return Invisibly `NULL`.
#' @export
release_api <- function(handle) {
  .Call(C_rayimgui_release, handle)
  # All live pointers share one API table. Remove only this R wrapper.
  for (i in seq_along(provider_state$handles)) {
    if (identical(handle, provider_state$handles[[i]], extptr.as.ref = TRUE)) {
      provider_state$handles[[i]] <- NULL
      break
    }
  }
  invisible(NULL)
}

#' Native editor capabilities
#'
#' Compiled support does not prove runtime display availability.
#' @param probe Default `FALSE`. Explicitly create and close a hidden native
#'   window to test backend initialization.
#' @return A list of build flags, runtime usability, and a probe diagnostic.
#' @export
#' @examples
#' rayimgui::capabilities()
capabilities <- function(probe = FALSE) {
  stopifnot(is.logical(probe), length(probe) == 1L, !is.na(probe))
  info <- build_info()
  info$runtime_usable <- if (info$native) NA else FALSE
  info$runtime_known <- !info$native
  info$reason <- if (info$native) "not_probed" else "backend_not_built"
  if (probe) {
    result <- .Call(C_rayimgui_probe)
    info$runtime_usable <- result[[1L]] == 0L
    info$runtime_known <- TRUE
    info$status <- result[[1L]]
    info$reason <- result[[2L]]
  }
  info
}

#' Native provider build information
#' @return A list with pinned versions, ABI, backend, and build options.
#' @export
#' @examples
#' build_info()
build_info <- function() {
  .Call(C_rayimgui_info)
}

#' Open the native editor demonstration
#'
#' Runs a blocking native callback client. Interrupts unwind and close the
#' session before returning to R. The headless mode builds real ImGui frames
#' without opening a display. All image and editor data are native-owned.
#' @param frames Default `36000L`. Maximum number of frames before closing.
#' @param headless Default `FALSE`. Use the headless test backend.
#' @param hidden Default `FALSE`. Hide the native window for opt-in smoke tests.
#' @return Invisibly the number of completed frames.
#' @export
#' @examples
#' demo_editor(frames = 2L, headless = TRUE)
#' if (interactive()) demo_editor()
demo_editor <- function(frames = 36000L, headless = FALSE, hidden = FALSE) {
  stopifnot(
    length(frames) == 1L,
    is.finite(frames),
    frames >= 1,
    frames <= .Machine$integer.max,
    is.logical(headless),
    length(headless) == 1L,
    !is.na(headless),
    is.logical(hidden),
    length(hidden) == 1L,
    !is.na(hidden)
  )
  invisible(.Call(C_rayimgui_demo, headless, as.integer(frames), hidden))
}
