# Implementation and test report

Date: 2026-09-15. Development package: rimgui 0.0.3, ABI 1.0 **not frozen**.
Host: macOS Sequoia 15.7.3, Darwin 24.6.0, arm64, R 4.6.0. Package toolchain:
Apple clang 16, SDK 15.2, R's C++17 default, user/site Makevars, at most two make
jobs. No CRAN submission was made and no CRAN approval is claimed.

## Executed successfully

| Gate | Evidence/result |
| --- | --- |
| R-loaded lifecycle spike before editor implementation | GLFW/Cocoa open, event poll, resize, close, reopen, DLL unload. |
| Headless provider and native provider | Both compiled and installed in temporary libraries. Native sessions use GLFW/Cocoa and upstream OpenGL3 rendering. |
| Core protocol behavior | 431 native checks: prefix/table sizes, incompatible majors, malformed inputs, callback order and unregistration, userdata lifetime, phase/reentrancy, wrong-thread calls, stale IDs, repeated close, image stride/overflow/channel/origin conversion, event queues, fault recovery, matrix conventions and real gizmo drag begin/update/commit/cancel in both projection modes. |
| Native editor | CPU image, panels and gizmo submitted through the provider; bounded repeated window sessions and reload. |
| Native failures | Real shader compilation rejection, post-initialization failure and presentation fault; cleanup followed by successful reopening. |
| Interrupt | SIGINT during an R-loaded native session reached R's interrupt handler; cleanup, reopen and namespace unload/reload passed. |
| Independent C/C++ consumer | Built, installed and loaded before rimgui existed; none and simulated legacy paths worked. Installing rimgui afterward enabled both clients with identical consumer DLL checksum (no rebuild). |
| Fallback classification | Auto uses legacy for absence or missing backend; explicit imgui errors. Callback errors propagate without fallback. Legacy/none do not load rimgui. |
| R handle validation | Wrong types, released and serialized/restored pointers rejected; rooted API survives GC stress. Clean unload clears handles; subsequent reload works. |
| Hard getter | Separately tested getter returns the same table for major 1 and NULL for major 2, after explicit R acquisition. |
| Compiler flags and spaces | Consumer/provider sources and libraries in paths with spaces. A temporary compile-time assertion verified a user CPPFLAGS macro; user CXXFLAGS also appeared in actual compile commands. |
| Sanitizers | ASan + UBSan on actual provider core and independent editor client; 431 checks passed. This is a standalone headless harness, not an instrumented R runtime or native driver. macOS leak detection was disabled because that sanitizer mode is unavailable here. |
| Visibility/dependencies | nm shows only R_init_rimgui as an externally defined provider symbol. otool shows OS frameworks/R/C++ runtime; no separately installed libimgui/libglfw. Consumer has no provider, ImGui, ImGuizmo, GLFW or OpenGL link/reference. |
| Generated sources | SHA-256 provenance checks; OpenGL loader and GLFW mappings reproduced byte for byte offline. |
| Source packaging | R CMD build after installation/cleanup; tarball contains no object/shared-library files. |
| R CMD check --as-cran | No errors or warnings; three notes, explained below. PDF manual built. Ordinary examples/tests require no display. |
| Proposed rayrender patch | Applied only to a disposable 0.42.0 package copy, compiled and installed without the provider. Absence/none/legacy, headless-provider fallback and explicit failure passed. Later native-provider availability enabled real progressive RGBA8 publication using the same consumer DLL. Seeded native/none renders matched; repeated close/reload and a two-worker SIGINT/reopen test passed. No provider/ImGui/GLFW/OpenGL dependency or direct reference. git apply --check against the original checkout succeeds; that repository remains unchanged. |

Local command output is preserved under the checkout's `artifacts/` directory;
these machine-specific logs are excluded from the source package. Source size
is approximately 1.3 MiB compressed; installed native package approximately
2.4 MiB, headless approximately 1.9 MiB. Exact sizes for the final artifacts
are recorded alongside the logs.

### Check notes

1. New submission (the active CRAN package index and archive contained no
   `rimgui` on the review date; this does not reserve the name).
2. `configure.R` and `cleanup.R` are nonstandard top-level files. They are
   intentional: the requested portable R-driven configure/cleanup scripts.
3. The host's HTML Tidy is too old for R's HTML validation. Rd checks and the
   PDF manual passed; HTML validation requires a newer external tool.

The first check exposed stale objects from backend switching and upstream
diagnostic suppression pragmas. Cleanup was corrected and suppression pragmas
removed with recorded source patches; the clean check above followed those
fixes. The rayrender integration test also exposed a C++ exception escaping
through R_UnwindProtect; the boundary now captures it, cleans up and rethrows
after R's C frames return. Headless initialization failure and a native worker
interrupt then passed. Compiler messages about unused upstream stb routines and Apple's OpenGL
deprecation remain enabled and are not hidden.

## Hidden viewport regression fixed in 0.0.3

The demo ignored a collapsed window's Begin result, and the image/gizmo used
low-level drawing that bypassed widget hiding. The regression reproduced a
nonempty viewport after collapse. Demo and consumer callbacks now gate panel
contents and gizmos on visibility, and clear cached viewport/interaction data
when hidden. The provider skips images in hidden windows or wholly outside the
window clip rectangle. A frame without a gizmo releases its previous drag.

Tests collapse the viewport, toggle selection repeatedly, compare its geometry,
reopen it, and hide/reopen during an active drag with the mouse still held.
Additional provider tests deliberately submit an image inside a collapsed
window or fully clipped area and verify no image geometry or viewport remains.

## Scaling regression fixed in 0.0.2

An automated off-handle mouse drag reproduced the reported non-finite matrix.
The pinned ImGuizmo code could pick a hidden/misprojected axis and divide by a
zero scale reference. The local patch now picks visible screen segments, uses
a camera-facing drag plane containing the axis, and guards the scale ratio.
The provider validates a temporary edited matrix before copying it to the
consumer. Invalid output discards that gizmo's geometry, restores the matrix
from the start of the drag and returns cancel; the editor session remains usable.

Regression coverage includes X/Y and uniform scaling of an initially rotated
object in perspective and orthographic views, the reproduced off-handle hit,
and non-finite/singular output injection with a successful following drag.
The source, vendoring recipe and patch checksums were updated together.

## Measurements executed

Measurements below were collected with 0.0.1 before the scaling fix, using
31 batches, the same host/toolchain, 512 x 512 RGBA8 (1 MiB) image for native copy
tests. Values below are milliseconds per operation; they are microbenchmarks,
not a frame-rate or end-to-end latency guarantee.

| Workload | Median ms | p95 ms |
| --- | ---: | ---: |
| Native typed function-pointer dispatch | 0.00000201 | 0.00000213 |
| Native 1 MiB allocation and copy | 0.0160 | 0.0188 |
| Provider 1 MiB copy plus GL upload submission | 0.317 | 0.329 |
| R closure returning an existing object | 0.000110 | 0.000120 |
| Headless demo open, three frames, close | 1.00 | 1.50 |

The native upload row includes the provider copy and driver submission. It
does not isolate GPU execution, synchronize scanout, or measure physical
input-to-visible latency. Sky model construction and full scene updates were
not benchmarked. The scripts report missing workloads as NA.

## Outstanding acceptance gates and known limitations

- The rayrender patch connects the public gui argument, progressive snapshots,
  exposure/render controls, coarse atmosphere commits and native cleanup. It
  does not yet connect live scene/material edits, object selection/gizmos,
  camera orbit/picking or animation editing. Its proposed atmosphere controls
  and prolonged interactive behavior still need manual validation. Worker
  interrupt cleanup passed; arbitrary R allocation failures across all
  existing renderer-owned objects remain unproved.
- Windows/Rtools, Linux GCC/Clang and macOS Intel are configured in CI but were
  not executed in this session. R-devel, win-builder and mac-builder were not
  run. Linux native/no-display and Xvfb jobs are configured, not measured here.
- Actual terminal-R interactive use, RStudio, R.app/Rgui, mixed-DPI monitors,
  minimize/restore, keyboard focus and outside-window release require the
  manual GUI checklist. Rscript automation does not certify those frontends.
- The custom GLFW input adapter lacks system clipboard and complete IME
  composition/placement support. Native Wayland is not supported. The build
  explicitly reports X11/XWayland on Linux.
- OOM injection covers selected provider paths, not every upstream allocation.
  Exhaustive recovery from arbitrary driver/Objective-C failures is unproved.
- Physical input-to-visible latency, realistic sky/model construction and
  independent GPU upload time remain unmeasured. No 60 Hz guarantee is made.
- There is one native session and one selected-object gizmo per frame.
  Detached OS viewports, zero-copy uploads, float HDR textures and a static
  consumer library distribution are not offered by ABI 1.

These limitations keep the ABI unfrozen and the package out of submission
status. A clean headless check is not proof of cross-platform native behavior.
