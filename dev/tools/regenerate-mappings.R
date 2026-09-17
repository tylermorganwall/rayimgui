# Reconstruct the pinned GLFW mappings offline without changing the source tree.
source("dev/tools/helpers.R")
text <- read_text("src/vendor/glfw/src/mappings.h.in")
data <- read_json("dev/vendor/glfw-mapping-inputs.json")
for (key in names(data)) {
  text <- gsub(paste0("@", key, "@"), data[[key]], text, fixed = TRUE)
}
stopifnot(identical(text, read_text("src/vendor/glfw/src/mappings.h")))
cat("PASS: normalized pinned mapping records reproduce mappings.h\n")
