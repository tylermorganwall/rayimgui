# Building and updating rayimgui

```
R CMD INSTALL --configure-args=--with-gui=auto .
R CMD INSTALL --configure-args=--with-gui=glfw .
R CMD INSTALL --configure-args=--with-gui=none .
```

`RAYIMGUI_GUI` supplies the same choice, useful for checks and CI. Explicit GLFW
fails on missing prerequisites. Auto chooses none only for detected missing
prerequisites; compiler/linker failures remain failures. DISPLAY is never used
to choose a build. A native build on a machine without a usable display is
different from a none build. `capabilities(probe=FALSE)` never opens a display;
`probe=TRUE` explicitly tests hidden window initialization and closes it.

GLFW 3.4 source selection mirrors its pinned `src/CMakeLists.txt`: common and
null-platform sources, the OS time/thread/module files, and Cocoa, Win32 or X11
files. Linux adds its joystick/poll implementation. No CMake build, dependency
download, submodule initialization or package-manager call occurs at install.
The upstream CMake files are retained only as audit inputs. Native Wayland is
disabled; configure reports detection separately from support.

R compiles and links the shared object normally. Compiler commands are never
split into a guessed executable name. User/site Makevars, PIC, architecture,
SDK, deployment target and sanitizer flags flow through R's make variables;
Objective-C uses OBJC and OBJCFLAGS. C++ uses R's standard C++17 default.
Only GLFW C/Objective-C has NDEBUG explicitly selected (upstream release
assertion behavior). No hard-coded R link flags, release optimization, native
CPU flags, symbol stripping, or absolute runtime search paths are added.
`C_VISIBILITY`/`CXX_VISIBILITY` hide implementation symbols; R's init entry is
explicitly visible. Cocoa classes have private prefixed names.

Configure reports system pkg-config versions before choosing bundled sources.
Ordinary system ImGui builds do not attest this package's assertion, file,
shell and layout configuration or an identically configured ImGuizmo; they
cannot substitute for the private build. GLFW must supply the 3.4 platform API
and an auditable release assertion configuration. The host's 3.3.2 static
library fails the version test. Generic system libraries without that private
build contract are rejected with a reason. OS frameworks remain dependencies.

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
Download its three archive URLs at maintenance time, naming the files
`imgui.tar.gz`, `imguizmo.tar.gz`, and `glfw.tar.gz`, then run:

```
Rscript --vanilla dev/tools/vendor.R /path/to/archives
Rscript --vanilla dev/tools/patch-vendor.R
Rscript --vanilla dev/tools/sync-consumer.R
Rscript --vanilla dev/tools/sync-consumer.R --check
```

Keep ImGui core and renderer backends in the same update. Retain primary
licenses, stb notices, the embedded ProggyClean font notice and its original
TTF, GLFW mapping notices, and Khronos/gl3w notices. Unrelated examples,
executables, screenshots, bindings and platform dependency trees are excluded.
`dev/vendor/generator` contains the pinned upstream template and Khronos inputs.
`dev/tools/regenerate-loader.R` ports the public-domain generator to R and verifies
the generated loader byte for byte without network access. Font compression
source and original TTF are retained. See `dev/README.md` for development-only
R dependencies; package installation does not require them.
`dev/tools/regenerate-mappings.R` reconstructs GLFW's generated mapping header
from its template and normalized mapping rows extracted losslessly from the
pinned source; it never queries a live controller database.

The ImGuizmo patch also fixes scale-handle picking and degenerate scale drags.
The patches preserve an existing Cocoa delegate and host keyboard preferences,
scope a key monitor to provider views, and turn shader failure into a returned
initialization error with bounded diagnostics. The backend never calls a
downstream callback from a destructor or OS callback. See ASSERTIONS.md.

## Developer gates

```
MAKEFLAGS=-j2 Rscript --vanilla dev/tools/optional-consumer.R
RAYIMGUI_GUI=glfw MAKEFLAGS=-j2 Rscript --vanilla dev/tools/lifecycle-spike.R
R CMD build .
RAYIMGUI_GUI=none R CMD check --as-cran rayimgui_0.0.4.tar.gz
```

Native tests require explicit invocation, use finite frame counts, and close
automatically. Ordinary tests build real headless frames. Suggested-package
optionality is proved by separate processes and library trees, not merely by
setting `_R_CHECK_FORCE_SUGGESTS_=false`. Do not compile consumer packages in
ordinary examples or for users installing binary packages.

Cleanup uses only the generated product list and known configuration files.
It preserves all source inputs. Test another R CMD build after installation.
The source tarball is the submission candidate, but this development version
is not ready for submission. Check current name availability again before
submission; names are not reserved by this check.

## Reference review (2026-09-15)

- [Writing R Extensions](https://cran.r-project.org/doc/manuals/r-release/R-exts.html): dependency profiles, registration, external pointers, unwind protection, visibility, portable builds and CMake guidance.
- [CRAN policy](https://cran.r-project.org/web/packages/policies.html): minimize necessary size; the general 5 MB guidance concerns data/documentation, not a universal source-tarball limit.
- [External libraries](https://cran.r-project.org/web/packages/external_libs.html): bundled-source and installed-library considerations.
- [GLFW lifecycle](https://www.glfw.org/docs/latest/intro_guide.html) and [compilation](https://www.glfw.org/docs/latest/compile.html).
- [ImGui header](https://github.com/ocornut/imgui/blob/master/imgui.h), [configuration](https://github.com/ocornut/imgui/blob/master/imconfig.h), [backends](https://github.com/ocornut/imgui/blob/master/docs/BACKENDS.md), and [ImGuizmo](https://github.com/CedricGuillemet/ImGuizmo).
- [Apple OpenGL deprecation](https://developer.apple.com/opengl/).
- [R callable registry](https://github.com/wch/r-source/blob/trunk/src/main/Rdynload.c): missing lookup raises an R error; namespace reachability does not make forced unload safe.
