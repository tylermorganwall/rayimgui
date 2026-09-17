# Keep the independent consumer fixture synchronized with the public protocol.
source("dev/tools/helpers.R")
names <- c("rimgui_api.h", "rimgui_r.h", "LICENSE.protocol")
sources <- c(file.path("inst/include/rimgui", names), "src/editor_client.h")
targets <- c(
  file.path("dev/consumer/src/rimgui", names),
  "dev/consumer/src/editor_client.h"
)
check <- "--check" %in% commandArgs(TRUE)
for (i in seq_along(sources)) {
  if (check) {
    if (!file.exists(targets[i]) || sha256(sources[i]) != sha256(targets[i])) {
      stop("Outdated consumer copy: ", targets[i])
    }
  } else if (!file.copy(sources[i], targets[i], overwrite = TRUE)) {
    stop("Cannot update ", targets[i])
  }
  cat(sha256(sources[i]), targets[i], "\n")
}
