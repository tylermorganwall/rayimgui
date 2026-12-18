# Configuration uses R's own make rules, including user and site Makevars.
args <- commandArgs(TRUE)
choice <- Sys.getenv("RAYIMGUI_GUI", "auto")
for (arg in args) {
  if (grepl("^--with-gui=", arg)) {
    choice <- sub("^--with-gui=", "", arg)
  } else {
    stop("Unknown configure option: ", arg)
  }
}
if (!choice %in% c("auto", "glfw", "none")) {
  stop("--with-gui must be auto, glfw, or none")
}
windows <- .Platform$OS.type == "windows"
platform <- glfwr::glfw_build_info()$platform
prerequisites <- platform != "null"
reason <- "The installed glfwr has only the null platform"
native_cppflags <- ""
run_pkg <- function(args) {
  if (!nzchar(Sys.which("pkg-config"))) {
    return(character())
  }
  out <- suppressWarnings(system2(
    "pkg-config",
    args,
    stdout = TRUE,
    stderr = FALSE
  ))
  if (!is.null(attr(out, "status"))) character() else out
}
probe_headers <- function(headers, cppflags) {
  previous <- getwd()
  path <- tempfile("configure-probe-", tmpdir = "src")
  dir.create(path)
  path <- normalizePath(path)
  on.exit(
    {
      setwd(previous)
      unlink(path, recursive = TRUE)
    },
    add = TRUE
  )
  setwd(path)
  code <- unlist(lapply(headers, function(header) {
    c(
      paste0("#if !__has_include(<", header, ">)"),
      paste0('#error "RAYIMGUI_MISSING_HEADER: ', header, '"'),
      "#endif"
    )
  }))
  writeLines(c(code, "void rayimgui_prerequisite_probe(void) {}"), "probe.c")
  writeLines(paste("PKG_CPPFLAGS =", cppflags), "Makevars")
  output <- suppressWarnings(system2(
    file.path(R.home("bin"), "R"),
    c("CMD", "SHLIB", "probe.c"),
    stdout = TRUE,
    stderr = TRUE
  ))
  status <- attr(output, "status")
  if (is.null(status) || status == 0L) {
    return(character())
  }
  missing <- headers[vapply(
    headers,
    function(header) {
      any(grepl(
        paste0("RAYIMGUI_MISSING_HEADER: ", header),
        output,
        fixed = TRUE
      ))
    },
    logical(1)
  )]
  if (!length(missing)) {
    stop(
      "Compiler prerequisite probe failed:\n",
      paste(output, collapse = "\n")
    )
  }
  missing
}
if (platform == "x11" && choice != "none") {
  native_cppflags <- paste(run_pkg(c("--cflags-only-I", "gl")), collapse = " ")
  if (length(probe_headers("GL/gl.h", native_cppflags))) {
    prerequisites <- FALSE
    reason <- "Missing OpenGL development header GL/gl.h"
  }
}
if (choice == "glfw" && !prerequisites) {
  stop(reason, "; install prerequisites or use --with-gui=none")
}
native <- choice != "none" && prerequisites
if (!prerequisites && choice == "auto") {
  cat(reason, "; selecting none.\n")
}
core <- c(
  "provider.o",
  "backend_none.o",
  "r_api.o",
  "demo.o",
  "core_tests.o",
  paste0(
    "vendor/imgui/",
    c("imgui", "imgui_draw", "imgui_tables", "imgui_widgets"),
    ".o"
  ),
  "vendor/imguizmo/ImGuizmo.o"
)
libs <- ""
if (native) {
  core <- c(
    core,
    "backend_glfw.o",
    "vendor/imgui/backends/imgui_impl_opengl3.o"
  )
  if (platform == "cocoa") {
    core <- c(core, "cocoa_host.o")
  }
  libs <- switch(
    platform,
    cocoa = "-framework Cocoa -framework OpenGL",
    win32 = "-lopengl32",
    x11 = "-lGL"
  )
}
target <- if (windows) "src/Makevars.win" else "src/Makevars"
make <- readLines(paste0(target, ".in"))
values <- c(
  cppflags = native_cppflags,
  libs = libs,
  objects = paste(core, collapse = " ")
)
for (key in names(values)) {
  make <- gsub(paste0("@", key, "@"), values[[key]], make, fixed = TRUE)
}
writeLines(make, target)
# Binary output keeps the generated header LF-terminated on Windows.
header <- c(
  paste0("#define RAYIMGUI_NATIVE ", as.integer(native)),
  paste0(
    '#define RAYIMGUI_BACKEND "',
    if (native) paste0("glfw-", platform) else "none",
    '"'
  ),
  paste0('#define RAYIMGUI_CONFIGURE_CHOICE "', choice, '"')
)
writeBin(charToRaw(paste0(header, "\n", collapse = "")), "src/build_config.h")
writeLines(
  c(paste0("src/", core), "src/rayimgui.so", "src/rayimgui.dll"),
  "src/build-products.txt"
)
cat(
  "rayimgui: backend =",
  if (native) paste0("glfw-", platform) else "none",
  "; docking = TRUE; detached windows = FALSE\n"
)
