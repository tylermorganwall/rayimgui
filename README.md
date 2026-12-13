# rayimgui

An optional native editor service for R packages. The provider builds Dear ImGui and ImGuizmo,
uses the shared GLFW runtime from glfwr, and exposes a small C protocol. Consumers can
compile with only a copied protocol header, then discover the provider at
runtime. Installing rayimgui later requires no consumer rebuild.

## Installation

Install rayimgui from GitHub. `remotes` also installs its `glfwr` dependency
from GitHub.

```r
# install.packages("remotes")
remotes::install_github("tylermorganwall/rayimgui")
```

To install the GLFW provider on its own, run
`remotes::install_github("tylermorganwall/glfwr")` in R.

If you have both source repositories checked out side by side, run these
commands from the rayimgui directory.

```sh
R CMD INSTALL ../glfwr
R CMD INSTALL .
```

Build with `R CMD INSTALL --configure-args=--with-gui=glfw .` for the native
backend, or `--with-gui=none` for a headless package. The default `auto` reports
its selected backend. Linux supports X11/XWayland, Windows Win32, and macOS
Cocoa with OpenGL. Apple has deprecated OpenGL; the private backend interface
allows a future implementation using a different graphics API.

## Demo

```r
rayimgui::build_info()
rayimgui::capabilities()                 # Does not open a display
rayimgui::demo_editor(headless = TRUE, frames = 3L)
if (interactive()) rayimgui::demo_editor()
```

The demo displays a native CPU-generated image, transform gizmos, and scene,
material, environment and render panels. The provider contains no pathtracer,
scene graph, material engine, or geometry importer.

**Development release: ABI 1.0 is not frozen and CRAN readiness is not claimed.**
See the [test report](dev/docs/TEST-REPORT.md),
[build guide](dev/docs/BUILD.md), [C ABI](dev/docs/ABI.md),
[complete optional consumer](dev/consumer).

Development utilities are R scripts under `dev/tools/`; see [development setup](dev/README.md).
Downstream integrations are maintained in their own repositories and use the
public protocol headers. This package contains no application-specific adapters.
