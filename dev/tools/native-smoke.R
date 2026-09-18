# Explicit native test invocation, never part of ordinary examples/checks.
library(rayimgui)
stopifnot(build_info()$native)
before <- getwd()
files <- list.files(all.files = TRUE)
stopifnot(isTRUE(rayimgui::capabilities(probe = TRUE)$runtime_usable))
stopifnot(.Call(rayimgui:::C_rayimgui_test_native))
for (i in seq_len(3L)) {
  stopifnot(demo_editor(frames = 8L) == 8)
}
stopifnot(
  identical(getwd(), before),
  identical(list.files(all.files = TRUE), files)
)
api <- acquire_api()
unloadNamespace("rayimgui")
stopifnot(rayimgui::demo_editor(frames = 2L, hidden = TRUE) == 2)
cat("PASS: native window, image, widgets, gizmo, repeated close and reload\n")
