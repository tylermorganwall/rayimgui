# rayimgui

Display images, edit numeric values and manipulate 3D transforms in an R
session. The editor uses Dear ImGui and ImGuizmo. Packages that share the
GLFW runtime through glfwr can keep their own windows and graphics contexts
open when an editor session closes.

## Installation

For a source checkout, install glfwr first. If it is unavailable from CRAN,
install the two source trees side by side from their parent directory.

```sh
R CMD INSTALL glfwr
R CMD INSTALL rayimgui
```

The default build selects a native backend when the installed glfwr supplies
one and the OpenGL development headers are available. Linux uses X11 or
XWayland, macOS uses Cocoa, and Windows uses Win32. The native editor requires
OpenGL 3.2. Set the environment variable `RAYIMGUI_GUI` to `glfw` to require
native support or `none` for a headless build. The default is `auto`.

## Try the editor

```r
rayimgui::build_info()
rayimgui::demo_editor(headless = TRUE, frames = 3L)
if (interactive() && rayimgui::capabilities(probe = TRUE)$runtime_usable) {
  rayimgui::demo_editor()
}
```

The headless example runs three frames without a display. The interactive
example first checks that the host can create a graphics context.

## Using the C interface

The public function table uses ABI 1.12. Check the supported minor version,
table size and capabilities before calling an optional function. Packages
can use the installed headers with `LinkingTo` or ship a copy of the protocol
and acquire the editor at runtime. Close each session before releasing its
API handle.

Read the installed guide for the callback and ownership rules.

```r
file.show(system.file("developer", "ABI.md", package = "rayimgui", mustWork = TRUE))
```

The [source repository](https://github.com/tylermorganwall/rayimgui)
includes a complete consumer example in `dev/consumer` and platform checks
in `dev/tools`.
