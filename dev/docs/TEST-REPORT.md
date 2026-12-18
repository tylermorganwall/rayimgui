# Standalone provider validation

## Cocoa input regression

The Cocoa backend now updates text routing at the end of the frame that
activates a field. The test types immediately after releasing the mouse,
checks for a focused native content view and active ImGui text field, and
returns to the viewport to verify shortcut routing. The headless suite checks the ImGui text routing decision immediately after
the click. Before running the native test, the harness asks AppKit for the
accelerated OpenGL 3.2 core context that GLFW requires. Missing acceleration
is reported as a skip and fails strict runs. A graphical test log must
include `PASS: Cocoa click` to count as interactive evidence. Follow the
[GUI checklist](GUI-CHECKLIST.md) for a strict run.

## R tooling migration (2026-09-16)

The R vendor importer and unified-patch applier reproduced the recorded sources
in a temporary checkout. Reapplying patches was rejected without changing files.
The R loader/mapping generators reproduced the shipped headers byte for byte;
vendor integrity and consumer synchronization checks passed. The R sanitizer
launcher passed 504 checks, and the R interrupt launcher passed cleanup/reopen.
The source archive excludes development tools and application integrations;
headless `R CMD check --no-manual --no-vignettes` returned `Status: OK`.

The R Cocoa launcher compiled its Objective-C++ harness successfully, but the
native run failed at `Click then type did not edit text field`. That GUI check
is unresolved; no passing interactive focus result is claimed for this run.

## Earlier provider baseline

The 0.0.6 provider baseline passed 504 checks under ASan/UBSan on macOS arm64.
Coverage includes protocol validation, callback ordering, stale handles, image
conversion, fault recovery, viewport ownership, hidden viewports, and transform
drag validation/cancellation. This is a headless native harness, not an
instrumented R runtime or graphics driver.

Native smoke and interrupt tests covered window creation, image publication,
widgets, gizmos, cleanup, reopening, and namespace reload. The independent C/C++
consumer fixture exercises runtime API discovery and callback error recovery.
Headless `R CMD check --no-manual --no-vignettes` passed.

## Reproduce

See [development setup](../README.md) for R dependencies and commands. Scripts
run from the repository root; `R_LIBS` can select a temporary installed build.
The optional-consumer test's provider-absent case requires an R library setup
without an existing rayimgui installation.

## Limits

The Cocoa test covers activation policy, host delegate/menu/preferences, and
movement-key text suppression. Its actual OS click/type portion is skipped
when the runner cannot acquire foreground activation. Automation does not
replace manual RStudio, R.app/Rgui, mixed-DPI, minimize/restore, or outside-window
release checks. See [the GUI checklist](GUI-CHECKLIST.md).

Cross-platform jobs are configured in CI; a local macOS pass does not certify
Windows or Linux behavior. Native Wayland, full IME composition and system
clipboard support are not implemented. Physical input-to-visible latency and
independent GPU execution time are not measured by the microbenchmarks.
