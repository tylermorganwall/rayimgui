# Explicit native test invocation, never part of ordinary examples/checks.
library(rimgui)
stopifnot(build_info()$native)
before <- getwd()
files <- list.files(all.files = TRUE)
stopifnot(isTRUE(rimgui::capabilities(probe = TRUE)$runtime_usable))
stopifnot(.Call(rimgui:::C_rimgui_test_native))
for (i in seq_len(3L)) {
  stopifnot(demo_editor(frames = 8L) == 8)
}
stopifnot(
  identical(getwd(), before),
  identical(list.files(all.files = TRUE), files)
)
api <- acquire_api()
unloadNamespace("rimgui")
stopifnot(rimgui::demo_editor(frames = 2L, hidden = TRUE) == 2)
cat("PASS: native window, image, widgets, gizmo, repeated close and reload\n")
