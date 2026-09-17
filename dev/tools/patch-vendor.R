# Apply the recorded unified patches with exact context and checksum validation.
# No fuzzy matching: a changed upstream source requires a separately reviewed patch.
source("dev/tools/helpers.R")
apply_patch <- function(original, patch) {
  lines <- strsplit(original, "\n", fixed = TRUE)[[1]]
  hunks <- grep("^@@ ", patch)
  if (!length(hunks)) {
    stop("Patch has no hunks")
  }
  output <- character()
  cursor <- 1L
  for (i in seq_along(hunks)) {
    header <- patch[hunks[i]]
    start <- as.integer(sub("^@@ -([0-9]+).*", "\\1", header))
    if (start == 0L) {
      start <- 1L
    }
    if (start < cursor) {
      stop("Overlapping patch hunks")
    }
    if (start > cursor) {
      output <- c(output, lines[seq.int(cursor, start - 1L)])
    }
    cursor <- start
    end <- if (i < length(hunks)) hunks[i + 1L] - 1L else length(patch)
    for (line in patch[seq.int(hunks[i] + 1L, end)]) {
      kind <- substr(line, 1, 1)
      text <- substring(line, 2)
      if (kind %in% c(" ", "-")) {
        if (cursor > length(lines) || lines[cursor] != text) {
          stop("Patch context mismatch")
        }
        cursor <- cursor + 1L
      }
      if (kind %in% c(" ", "+")) {
        output <- c(output, text)
      }
      if (!kind %in% c(" ", "+", "-")) stop("Unsupported patch line")
    }
  }
  if (cursor <= length(lines)) {
    output <- c(output, lines[seq.int(cursor, length(lines))])
  }
  paste0(paste(output, collapse = "\n"), "\n")
}
with_work(function(work) {
  copies <- list()
  for (library in read_json("dev/vendor/manifest.json")) {
    for (name in library$patches) {
      patch <- readLines(file.path("dev/vendor/patches", name), warn = FALSE)
      target <- sub("^--- a/", "", patch[1])
      if (!target %in% names(library$patched_files)) {
        stop("Unrecorded patch target")
      }
      path <- file.path("src/vendor", library$name, target)
      if (sha256(path) != library$files[[target]]) {
        stop("Patch input already changed: ", path)
      }
      candidate <- file.path(work, name)
      write_text(apply_patch(read_text(path), patch), candidate)
      if (sha256(candidate) != library$patched_files[[target]]) {
        stop("Patch output mismatch: ", path)
      }
      copies[[length(copies) + 1L]] <- c(candidate, path)
    }
  }
  for (pair in copies) {
    if (!file.copy(pair[1], pair[2], overwrite = TRUE)) {
      stop("Copy failed: ", pair[2])
    }
  }
})
cat("PASS: reviewed patches applied with exact output checksums\n")
