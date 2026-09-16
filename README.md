# rimgui

An optional native editor service for R packages. The provider privately builds
Dear ImGui, ImGuizmo and GLFW and exposes a small C protocol. Consumers can
compile with only a copied protocol header, then discover the provider at
runtime. Installing rimgui later requires no consumer rebuild.

```r
rimgui::build_info()
rimgui::capabilities()                 # Does not open a display
rimgui::demo_editor(headless = TRUE, frames = 3L)
if (interactive()) rimgui::demo_editor()
```

The demo displays a native CPU-generated image, transform gizmos, and scene,
material, environment and render panels. The provider contains no pathtracer,
scene graph, material engine, or geometry importer.

Build with `R CMD INSTALL --configure-args=--with-gui=glfw .` for the native
backend, or `--with-gui=none` for a headless package. The default `auto` reports
its selected backend. Linux supports X11/XWayland, Windows Win32, and macOS
Cocoa with OpenGL. Apple has deprecated OpenGL; the private backend interface
allows a future implementation using a different graphics API.

**Development release: ABI 1.0 is not frozen and CRAN readiness is not claimed.**
See the [test report](inst/developer/TEST-REPORT.md),
[build guide](inst/developer/BUILD.md), [C ABI](inst/developer/ABI.md),
[complete optional consumer](inst/consumer), and
[rayrender adapter proposal](inst/rayrender/README.md).

Maintainer metadata follows the neighboring rayrender checkout. The package
name was absent from the active CRAN index and archive on 2026-09-15; recheck
before a future submission. No submission is automated.
