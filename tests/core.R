library(rayimgui)
stopifnot(
  build_info()$abi_major == 1L,
  build_info()$abi_minor == 12L,
  !build_info()$multi_viewport,
  file.exists(system.file("developer", "ABI.md", package = "rayimgui"))
)
before <- list.files(all.files = TRUE)
fixture <- tempfile("rayimgui picker ", tmpdir = tempdir())
stopifnot(is.integer(.Call(rayimgui:::C_rayimgui_test_core, fixture)))
stopifnot(!file.exists(fixture))
stopifnot(identical(before, list.files(all.files = TRUE)))
stopifnot(demo_editor(frames = 3L, headless = TRUE) == 3)
api <- acquire_api()
stopifnot(inherits(api, "rayimgui_api_v1"), typeof(api) == "externalptr")
stopifnot(inherits(
  tryCatch(acquire_api(2L), error = identity),
  "rayimgui_unavailable"
))
# Releasing one handle twice must preserve every other live wrapper.
other <- acquire_api()
release_api(other)
release_api(other)
state <- rayimgui:::provider_state
stopifnot(
  length(state$handles) == 1L,
  identical(state$handles[[1L]], api, extptr.as.ref = TRUE)
)
release_api(api)
for (i in seq_len(100L)) {
  release_api(acquire_api())
}
stopifnot(length(state$handles) == 0L)
rm(api, other, state)
gc()
