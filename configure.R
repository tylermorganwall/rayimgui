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
os <- Sys.info()[["sysname"]]
windows <- .Platform$OS.type == "windows"
platform <- if (windows) {
  "win32"
} else if (os == "Darwin") {
  "cocoa"
} else {
  "x11"
}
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
for (lib in c("imgui", "glfw3")) {
  version <- run_pkg(c("--modversion", lib))
  cat("System", lib, ":", if (length(version)) version else "not found", "\n")
  if (length(version)) {
    cat(
      "  Not suitable: private assertion/configuration contract is not certified;",
      "using pinned, hidden bundled sources.\n"
    )
    if (lib == "glfw3" && utils::compareVersion(version, "3.4") < 0) {
      cat("  GLFW 3.4 platform-selection API is also required.\n")
    }
  }
}
wayland <- length(run_pkg(c("--modversion", "wayland-client"))) > 0L
cat(
  "Wayland development library detected:",
  wayland,
  "; native Wayland support: FALSE (X11/XWayland only on Linux).\n"
)
prerequisites <- TRUE
reason <- ""
if (!windows && !os %in% c("Darwin", "Linux", "FreeBSD")) {
  prerequisites <- FALSE
  reason <- paste("Unsupported native build platform", os)
}
# Probe with R's actual compiler and user/site Makevars. Only our explicit
# missing-header marker permits auto to choose headless; other failures stop.
native_cppflags <- ""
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
  headers <- c(
    "X11/Xlib.h",
    "X11/extensions/Xrandr.h",
    "X11/extensions/Xinerama.h",
    "X11/XKBlib.h",
    "X11/Xcursor/Xcursor.h",
    "X11/extensions/XInput2.h",
    "X11/extensions/shape.h",
    "GL/gl.h"
  )
  pc <- run_pkg(c(
    "--cflags-only-I",
    "x11",
    "xrandr",
    "xinerama",
    "xcursor",
    "xi"
  ))
  native_cppflags <- paste(pc, collapse = " ")
  missing <- probe_headers(headers, native_cppflags)
  if (length(missing)) {
    prerequisites <- FALSE
    reason <- paste(
      "Missing native development headers:",
      paste(missing, collapse = ", ")
    )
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
glfw <- character()
libs <- ""
defines <- ""
if (native) {
  core <- c(
    core,
    "backend_glfw.o",
    "vendor/imgui/backends/imgui_impl_opengl3.o"
  )
  common <- c(
    "context",
    "init",
    "input",
    "monitor",
    "platform",
    "vulkan",
    "window",
    "egl_context",
    "osmesa_context",
    "null_init",
    "null_monitor",
    "null_window",
    "null_joystick"
  )
  sources <- switch(
    platform,
    cocoa = c(
      "cocoa_time.c",
      "posix_thread.c",
      "posix_module.c",
      "cocoa_init.m",
      "cocoa_joystick.m",
      "cocoa_monitor.m",
      "cocoa_window.m",
      "nsgl_context.m"
    ),
    win32 = paste0(
      c(
        "win32_time",
        "win32_thread",
        "win32_module",
        "win32_init",
        "win32_joystick",
        "win32_monitor",
        "win32_window",
        "wgl_context"
      ),
      ".c"
    ),
    x11 = paste0(
      c(
        "posix_time",
        "posix_thread",
        "posix_module",
        "posix_poll",
        "x11_init",
        "x11_monitor",
        "x11_window",
        "xkb_unicode",
        "glx_context",
        if (os == "Linux") "linux_joystick" else "null_joystick"
      ),
      ".c"
    )
  )
  sources <- unique(c(paste0(common, ".c"), sources))
  glfw <- paste0("vendor/glfw/src/", sub("\\.[cm]$", ".o", sources))
  defines <- paste0("-D_GLFW_", toupper(platform))
  if (platform == "cocoa") {
    core <- c(core, "cocoa_host.o")
    classes <- c(
      "GLFWApplicationDelegate",
      "GLFWHelper",
      "GLFWWindowDelegate",
      "GLFWContentView",
      "GLFWWindow"
    )
    defines <- paste(
      defines,
      paste0("-D", classes, "=Rayimgui", classes, collapse = " ")
    )
  }
  libs <- switch(
    platform,
    cocoa = "-framework Cocoa -framework IOKit -framework CoreFoundation -framework OpenGL",
    win32 = "-lopengl32 -lgdi32",
    x11 = "-lGL -ldl -lpthread -lm"
  )
}
make <- c(
  "# Generated by configure.R. R supplies compiler, architecture, SDK and flags.",
  paste(
    "PKG_CPPFLAGS = -I../inst/include -I. -Ivendor/imgui -Ivendor/imguizmo -Ivendor/glfw/include -DIMGUI_USER_CONFIG='\"rayimgui_config.h\"'",
    defines,
    native_cppflags
  ),
  "PKG_CFLAGS = $(C_VISIBILITY)",
  "PKG_CXXFLAGS = $(CXX_VISIBILITY)",
  paste("PKG_LIBS =", libs),
  paste("OBJECTS =", paste(c(core, glfw), collapse = " ")),
  "all: $(SHLIB)",
  "$(OBJECTS): build_config.h rayimgui_config.h",
  "provider.o r_api.o demo.o core_tests.o: ../inst/include/rayimgui/rayimgui_api.h internal.h",
  "demo.o core_tests.o: editor_client.h",
  "provider.o: angle_widget.h file_picker.h",
  "cocoa_host.o: cocoa_host.m",
  "\t$(OBJC) $(ALL_CPPFLAGS) $(OBJCFLAGS) $(CPICFLAGS) $(C_VISIBILITY) -c $< -o $@",
  "vendor/imgui/%.o: vendor/imgui/%.cpp vendor/imgui/imgui.h vendor/imgui/imgui_internal.h",
  "\t$(CXX) $(ALL_CPPFLAGS) $(ALL_CXXFLAGS) -c $< -o $@",
  "vendor/imguizmo/ImGuizmo.o: vendor/imguizmo/ImGuizmo.cpp vendor/imguizmo/ImGuizmo.h vendor/imgui/imgui.h",
  "\t$(CXX) $(ALL_CPPFLAGS) $(ALL_CXXFLAGS) -c $< -o $@",
  "vendor/glfw/src/%.o: vendor/glfw/src/%.c vendor/glfw/src/internal.h",
  "\t$(CC) $(ALL_CPPFLAGS) $(ALL_CFLAGS) -DNDEBUG -c $< -o $@",
  "vendor/glfw/src/%.o: vendor/glfw/src/%.m vendor/glfw/src/internal.h",
  "\t$(OBJC) $(ALL_CPPFLAGS) $(OBJCFLAGS) $(CPICFLAGS) $(C_VISIBILITY) -DNDEBUG -c $< -o $@"
)
writeLines(make, if (windows) "src/Makevars.win" else "src/Makevars")
writeLines(
  c(
    paste0("#define RAYIMGUI_NATIVE ", as.integer(native)),
    paste0(
      '#define RAYIMGUI_BACKEND "',
      if (native) paste0("glfw-", platform) else "none",
      '"'
    ),
    paste0('#define RAYIMGUI_CONFIGURE_CHOICE "', choice, '"')
  ),
  "src/build_config.h"
)
writeLines(
  c(paste0("src/", c(core, glfw)), "src/rayimgui.so", "src/rayimgui.dll"),
  "src/build-products.txt"
)
cat(
  "rayimgui: backend =",
  if (native) paste0("glfw-", platform) else "none",
  "; ABI = 1.0 development; docking = TRUE; detached windows = FALSE\n"
)
