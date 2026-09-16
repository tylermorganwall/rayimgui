library(rimgui)
stopifnot(build_info()$abi_major == 1L, !build_info()$multi_viewport)
before <- list.files(all.files = TRUE)
stopifnot(is.integer(.Call(rimgui:::C_rimgui_test_core)))
stopifnot(identical(before, list.files(all.files = TRUE)))
stopifnot(demo_editor(frames = 3L, headless = TRUE) == 3)
api <- acquire_api()
stopifnot(inherits(api, "rimgui_api_v1"), typeof(api) == "externalptr")
stopifnot(inherits(
  tryCatch(acquire_api(2L), error = identity),
  "rimgui_unavailable"
))
release_api(api)
release_api(api)
rm(api)
gc()
