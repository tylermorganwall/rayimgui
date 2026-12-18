# Building and updating rayimgui

```
R CMD INSTALL ../glfwr
R CMD INSTALL --configure-args=--with-gui=auto .
R CMD INSTALL --configure-args=--with-gui=glfw .
R CMD INSTALL --configure-args=--with-gui=none .
```

On Windows use the environment variable `RAYIMGUI_GUI` with `auto`, `glfw` or
`none`. It also works on Unix, where explicit configure arguments take
precedence. Explicit GLFW
fails on missing prerequisites. Auto chooses none only for detected missing
prerequisites; compiler/linker failures remain failures. DISPLAY is never used
to choose a build. A native build on a machine without a usable display is
different from a none build. `capabilities(probe=FALSE)` never opens a display;
`probe=TRUE` explicitly tests hidden window initialization and closes it.

glfwr builds GLFW 3.4 and reports its compiled desktop platform. rayimgui
uses that platform and probes for its own OpenGL headers. A null-only glfwr
installation supports a headless rayimgui build. The glfwr namespace import
keeps its registered function table available throughout rayimgui's lifetime.

R compiles and links the rayimgui shared library with the selected compiler,
architecture, SDK, user and site flags. The native editor links its renderer
to OpenGL and its macOS host integration to Cocoa. All GLFW calls use the
runtime table. See the glfwr README for the public API and provider build.

## macOS keyboard focus

Visible sessions in background R processes temporarily use AppKit accessory
activation so their windows can accept focus without a menu bar or Dock icon.
Hidden probes leave activation unchanged, and closing restores an owned policy
change. Existing GUI-host policies are retained. Mouse presses explicitly focus
the native window; Cocoa text interpretation is enabled only during text editing.
The host's press-and-hold preference is never changed.

Apple documents accessory and prohibited activation policies in its
[AppKit reference](https://developer.apple.com/documentation/appkit/nsapplication/activationpolicy-swift.enum).

## Maintainer vendoring

The repository file `dev/vendor/manifest.json` records exact commits, source URLs, archive
and per-file SHA-256 values and patches. It is not a floating-branch build.
Download its two archive URLs at maintenance time, naming the files
`imgui.tar.gz` and `imguizmo.tar.gz`, then run:

```
Rscript --vanilla dev/tools/vendor.R /path/to/archives
Rscript --vanilla dev/tools/patch-vendor.R
Rscript --vanilla dev/tools/sync-consumer.R
Rscript --vanilla dev/tools/sync-consumer.R --check
```

Keep ImGui core and renderer backends in the same update. Retain primary
licenses, stb notices, the embedded ProggyClean font notice and its original
TTF, and Khronos/gl3w notices. Unrelated examples,
executables, screenshots, bindings and platform dependency trees are excluded.
`dev/vendor/generator` contains the pinned upstream template and Khronos inputs.
`dev/tools/regenerate-loader.R` ports the public-domain generator to R and verifies
the generated loader byte for byte without network access. Font compression
source and original TTF are retained. See `dev/README.md` for development-only
R dependencies; package installation does not require them.
glfwr maintains GLFW provenance, mapping inputs and Cocoa host patches.

The ImGuizmo patch fixes scale-handle picking and degenerate scale drags.
The renderer patch returns initialization errors with bounded diagnostics.
The backend never calls a
downstream callback from a destructor or OS callback. See ASSERTIONS.md.

## Developer gates

```
MAKEFLAGS=-j2 Rscript --vanilla dev/tools/optional-consumer.R
RAYIMGUI_GUI=glfw MAKEFLAGS=-j2 Rscript --vanilla dev/tools/lifecycle-spike.R
R CMD build .
RAYIMGUI_GUI=none R CMD check --as-cran rayimgui_*.tar.gz
```

Native tests require explicit invocation, use finite frame counts, and close
automatically. Ordinary tests build real headless frames. Suggested-package
optionality is proved by separate processes and library trees, not merely by
setting `_R_CHECK_FORCE_SUGGESTS_=false`. Do not compile consumer packages in
ordinary examples or for users installing binary packages.

Cleanup uses only the generated product list and known configuration files.
It preserves all source inputs. Test another R CMD build after installation.
For a release, run the provider-and-consumer workflow manually with
`cran_only` enabled. This requires glfwr from CRAN and checks the source
archive with incoming checks enabled. Inspect the full logs before submission.

## Reference review (2026-09-15)

- [Writing R Extensions](https://cran.r-project.org/doc/manuals/r-release/R-exts.html): dependency profiles, registration, external pointers, unwind protection, visibility, portable builds and CMake guidance.
- [CRAN policy](https://cran.r-project.org/web/packages/policies.html): minimize necessary size; the general 5 MB guidance concerns data/documentation, not a universal source-tarball limit.
- [External libraries](https://cran.r-project.org/web/packages/external_libs.html): bundled-source and installed-library considerations.
- [GLFW lifecycle](https://www.glfw.org/docs/latest/intro_guide.html) and [compilation](https://www.glfw.org/docs/latest/compile.html).
- [ImGui header](https://github.com/ocornut/imgui/blob/master/imgui.h), [configuration](https://github.com/ocornut/imgui/blob/master/imconfig.h), [backends](https://github.com/ocornut/imgui/blob/master/docs/BACKENDS.md), and [ImGuizmo](https://github.com/CedricGuillemet/ImGuizmo).
- [Apple OpenGL deprecation](https://developer.apple.com/opengl/).
- [R callable registry](https://github.com/wch/r-source/blob/trunk/src/main/Rdynload.c): missing lookup raises an R error; namespace reachability does not make forced unload safe.
