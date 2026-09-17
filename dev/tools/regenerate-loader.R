# Offline R port of the pinned public-domain gl3w generator (see its UNLICENSE).
# Preserve the upstream template verbatim so the result can be checked byte for byte.
source("dev/tools/helpers.R")
directory <- "dev/vendor/generator"
manifest <- read_json("dev/vendor/generator.json")
for (name in names(manifest$files)) {
  if (sha256(file.path(directory, name)) != manifest$files[[name]]) {
    stop("Generator input checksum mismatch: ", name)
  }
}
refs <- c(
  "src/vendor/imgui/backends/imgui_impl_opengl3.cpp",
  file.path(directory, "extra_symbols.txt")
)
whitelist <- character()
for (path in refs) {
  text <- gsub("(?s)//[^\n]*\n|/\\*.*?\\*/", "", read_text(path), perl = TRUE)
  symbols <- regmatches(
    text,
    gregexpr("\\b(gl[A-Z][a-zA-Z0-9_]+|GL_[a-zA-Z0-9_]+)\\b", text, perl = TRUE)
  )[[1]]
  functions <- symbols[startsWith(symbols, "gl")]
  whitelist <- unique(c(
    whitelist,
    symbols,
    paste0("PFN", toupper(functions), "PROC")
  ))
}
# Store preprocessor blocks as a tree, then prune blocks with no retained content.
node <- function(parent = NULL) {
  result <- new.env(parent = emptyenv())
  result$children <- list()
  result$parent <- parent
  result
}
append_child <- function(node, child) {
  node$children[[length(node$children) + 1L]] <- child
}
capture <- function(pattern, line) {
  match <- regmatches(line, regexec(pattern, line, perl = TRUE))[[1]]
  if (length(match) > 1L) match[2] else NULL
}
tree <- node()
current <- tree
procs <- character()
for (line in readLines(file.path(directory, "include/GL/glcorearb.h"))) {
  proc <- capture("^GLAPI.*APIENTRY\\s+(\\w+)", line)
  if (!is.null(proc)) {
    if (!proc %in% whitelist) {
      next
    }
    procs <- c(procs, proc)
  }
  definition <- capture(
    "^#define\\s+(GL_[a-zA-Z0-9_]+)\\s+(0x)?[0-9A-F]+",
    line
  )
  if (!is.null(definition) && !definition %in% whitelist) {
    next
  }
  pointer <- capture("\\bAPIENTRYP (PFNGL[A-Z0-9]+PROC)\\b", line)
  if (!is.null(pointer) && !pointer %in% whitelist) {
    next
  }
  if (startsWith(line, "#if")) {
    child <- node(current)
    append_child(current, child)
    current <- child
    append_child(current, line)
  } else if (startsWith(line, "#endif")) {
    append_child(current, line)
    current <- current$parent
  } else if (nzchar(line)) {
    append_child(current, line)
  }
}
stopifnot(identical(current, tree))
prune <- function(node) {
  keep <- vapply(
    node$children,
    function(child) is.character(child) || prune(child),
    logical(1)
  )
  node$children <- node$children[keep]
  length(node$children) > 2L
}
gather <- function(node) {
  unlist(
    lapply(node$children, function(child) {
      if (is.character(child)) child else gather(child)
    }),
    use.names = FALSE
  )
}
invisible(prune(tree))
procs <- sort(procs, method = "radix")
width <- max(nchar(procs)) + 7L
text <- read_text(file.path(directory, "template/gl3w.h"))
replace <- function(marker, lines) {
  text <<- gsub(marker, paste(lines, collapse = "\n"), text, fixed = TRUE)
}
replace(
  "/* gl3w internal state */",
  c(
    "/* gl3w internal state */",
    "union ImGL3WProcs {",
    sprintf("    GL3WglProc ptr[%d];", length(procs)),
    "    struct {",
    sprintf(
      "        %-*s %s;",
      width,
      paste0("PFN", toupper(procs), "PROC"),
      substring(procs, 3)
    ),
    "    } gl;",
    "};"
  )
)
replace(
  "/* OpenGL functions */",
  c(
    "/* OpenGL functions */",
    sprintf("#define %-*s imgl3wProcs.gl.%s", width, procs, substring(procs, 3))
  )
)
replace("#include <GL/glcorearb.h>", gather(tree))
replace("#include <KHR/khrplatform.h>", "")
replace(
  "static const char *proc_names[] = {",
  c("static const char *proc_names[] = {", sprintf('    "%s",', procs))
)
stopifnot(identical(
  text,
  read_text("src/vendor/imgui/backends/imgui_impl_opengl3_loader.h")
))
cat(
  "PASS: R generator and pinned Khronos inputs reproduce the loader byte for byte\n"
)
