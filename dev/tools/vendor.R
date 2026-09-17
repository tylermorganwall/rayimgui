# Restore the reviewed source subset from locally downloaded, pinned archives.
# Keep the manifest and patches: patch-vendor.R validates against those records.
source("dev/tools/helpers.R")
args <- commandArgs(TRUE)
if (length(args) != 1L) {
  stop("Usage: Rscript dev/tools/vendor.R ARCHIVE_DIRECTORY")
}
manifest <- read_json("dev/vendor/manifest.json")
archives <- vapply(
  manifest,
  function(x) file.path(args[1], paste0(x$name, ".tar.gz")),
  ""
)
for (i in seq_along(manifest)) {
  if (sha256(archives[i]) != manifest[[i]]$archive_sha256) {
    stop("Archive checksum mismatch: ", archives[i])
  }
}
with_work(function(work) {
  # Validate all selected files before replacing anything in the checkout.
  copies <- list()
  for (i in seq_along(manifest)) {
    library <- manifest[[i]]
    members <- utils::untar(archives[i], list = TRUE)
    relative <- sub("^[^/]+/", "", members)
    selected <- match(names(library$files), relative)
    if (anyNA(selected)) {
      stop("Missing archive member: ", library$name)
    }
    destination <- file.path(work, library$name)
    dir.create(destination)
    status <- utils::untar(
      archives[i],
      files = members[selected],
      exdir = destination
    )
    if (status != 0L) {
      stop("Archive extraction failed")
    }
    for (j in seq_along(selected)) {
      name <- names(library$files)[j]
      path <- file.path(destination, members[selected[j]])
      if (sha256(path) != library$files[[name]]) {
        stop("Source checksum mismatch: ", name)
      }
      copies[[length(copies) + 1L]] <- c(
        path,
        file.path("src/vendor", library$name, name)
      )
    }
  }
  for (pair in copies) {
    dir.create(dirname(pair[2]), recursive = TRUE, showWarnings = FALSE)
    if (!file.copy(pair[1], pair[2], overwrite = TRUE)) {
      stop("Copy failed: ", pair[2])
    }
  }
})
cat(
  "Restored pinned upstream sources; now run Rscript dev/tools/patch-vendor.R\n"
)
