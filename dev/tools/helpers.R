# Shared development utilities. Run scripts from the repository root.
root <- normalizePath(".", mustWork = TRUE)
if (!file.exists(file.path(root, "DESCRIPTION")) || !dir.exists("dev/vendor")) {
  stop("Run this script from the rayimgui repository root")
}
need <- function(package) {
  if (!requireNamespace(package, quietly = TRUE)) {
    stop(
      "Install the development dependency with install.packages(\"",
      package,
      "\")"
    )
  }
}
read_text <- function(path) {
  rawToChar(readBin(path, "raw", n = file.info(path)$size))
}
write_text <- function(text, path) writeBin(charToRaw(text), path)
sha256 <- function(path) {
  need("digest")
  digest::digest(file = path, algo = "sha256")
}
read_json <- function(path) {
  need("jsonlite")
  jsonlite::fromJSON(path, simplifyVector = FALSE)
}
run <- function(command, args = character(), echo = TRUE, env = NULL, ...) {
  need("processx")
  # processx replaces the environment when env is supplied; retain PATH, R_LIBS,
  # and the user's toolchain settings while overriding only requested variables.
  if (!is.null(env)) {
    inherited <- Sys.getenv()
    inherited[names(env)] <- env
    env <- inherited
  }
  invisible(processx::run(command, args, echo = echo, env = env, ...))
}
with_work <- function(code) {
  work <- tempfile("rayimgui development ")
  dir.create(work)
  on.exit(unlink(work, recursive = TRUE), add = TRUE)
  code(work)
}
