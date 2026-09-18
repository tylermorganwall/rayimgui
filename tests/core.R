library(rayimgui)
stopifnot(build_info()$abi_major == 1L, !build_info()$multi_viewport)
before <- list.files(all.files = TRUE)
stopifnot(is.integer(.Call(rayimgui:::C_rayimgui_test_core)))
stopifnot(identical(before, list.files(all.files = TRUE)))
stopifnot(demo_editor(frames = 3L, headless = TRUE) == 3)
api <- acquire_api()
stopifnot(inherits(api, "rayimgui_api_v1"), typeof(api) == "externalptr")
stopifnot(inherits(
  tryCatch(acquire_api(2L), error = identity),
  "rayimgui_unavailable"
))
release_api(api)
release_api(api)
rm(api)
gc()
