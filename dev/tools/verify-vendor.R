# Verify pinned upstream files and the reviewed local patch outputs.
source("dev/tools/helpers.R")
for (library in read_json("dev/vendor/manifest.json")) {
  files <- library$files
  files[names(library$patched_files)] <- library$patched_files
  for (name in names(files)) {
    path <- file.path("src/vendor", library$name, name)
    if (sha256(path) != files[[name]]) stop("Vendor mismatch: ", path)
  }
}
cat("PASS: source and patch checksums\n")
