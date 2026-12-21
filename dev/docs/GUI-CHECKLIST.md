# Manual native frontend acceptance

Record OS, architecture, R/frontend version, GPU/driver, date, and logs. A Linux
Xvfb job is not evidence for macOS or Windows. Rscript lifecycle checks here do
not complete RStudio, R.app, Rgui or terminal-R interactive checks.

On macOS, use a foreground desktop and the installed native build. From the
repository root, run the following in a terminal before the manual checks.

```sh
RAYIMGUI_REQUIRE_COCOA_INPUT=true Rscript --vanilla dev/tools/cocoa-input-test.R
```

The strict run fails if the process cannot obtain foreground activation.
Record the click/type result separately from the hidden-window checks.

- [ ] Terminal R: open, type, close, reopen; interrupt while idle and while dragging.
- [ ] RStudio: preserve menus, application delegate, project working directory,
      plots/device behavior and keyboard shortcuts after close.
- [ ] R.app/Rgui: the same lifecycle and ownership checks.
- [ ] Resize, minimize/restore, close from OS chrome, re-open after failure.
- [ ] Move between different-DPI monitors; verify texture and gizmo alignment.
- [ ] Text focus, Unicode text input, command/control shortcuts, IME composition.
- [ ] Drag outside window and release; switch applications while dragging.
- [ ] Rotate/scale/translate asymmetric object: positive rotation direction,
      perspective and orthographic camera, local/world mode, snapping.
- [ ] Escape cancels to original matrix; release produces one commit.
- [ ] Background picking/camera motion blocked by panels, popups and gizmos.
- [ ] Simulated renderer failure and partial initialization clean up; next open works.
- [ ] Close, release handle, unload consumer/provider, reload, and use again.
- [ ] No imgui.ini, log files, changed working directory or shell launches.
- [ ] Copy selected UTF-8 text to another application and paste different text
      back with Command+C/V on macOS or Ctrl+C/V on Windows and X11. Repeat
      after closing and reopening the editor.

Full IME placement support remains a native usability task.
Limit runs with `demo_editor(frames=600L)` and use a separate process timeout for
automated smoke tests. Do not run interactive sessions in normal CRAN checks.

## Clipboard regression test

From the repository root in Bash, set `GLFWR_INCLUDE` to glfwr's installed
include directory. This test uses a fake clipboard and requires no display.
It checks both shortcut conventions and callback cleanup across contexts.

```sh
c++ -std=c++17 -Isrc -Isrc/vendor/imgui -I"$GLFWR_INCLUDE" \
  -DIMGUI_USER_CONFIG='"rayimgui_config.h"' dev/tools/clipboard-test.cpp \
  src/vendor/imgui/imgui{,_draw,_tables,_widgets}.cpp -o clipboard-test
./clipboard-test
```
