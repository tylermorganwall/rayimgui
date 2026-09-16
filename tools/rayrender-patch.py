#!/usr/bin/env python3
"""Generate a focused, unapplied patch without modifying the rayrender checkout.

An optional second argument prepares a disposable patched package for tests.
"""
import difflib
import pathlib
import shutil
import sys
import subprocess
import tempfile

root = pathlib.Path(__file__).resolve().parent.parent
ray = pathlib.Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else root.parent / "rayrender"
changes = {}


def change(path, old, new):
    text = changes.get(path, (ray / path).read_text())
    if text.count(old) != 1:
        raise RuntimeError(f"Expected one matching patch anchor in {path}: {old[:80]!r}")
    changes[path] = text.replace(old, new, 1)


change("DESCRIPTION", "Suggests:\n", "Suggests:\n    rimgui,\n")
for source, destination in [
    ("resolve_gui.R", "R/resolve_native_gui.R"),
    ("rimgui_adapter.h", "src/core/rimgui_adapter.h"),
    ("rimgui_preview.h", "src/core/rimgui_preview.h"),
]:
    changes[destination] = (root / "inst/rayrender" / source).read_text()
for name in ["rimgui_api.h", "rimgui_r.h", "LICENSE.protocol"]:
    changes["src/core/rimgui/" + name] = (root / "inst/include/rimgui" / name).read_text()

path = "R/render_scene.R"
change(path, "#' @param preview Default", "#' @param gui Default `c(\"auto\", \"imgui\", \"legacy\", \"none\")`. Preview provider.\n#' Auto tries the optional native provider for still renders and falls back on\n#' classified availability failures. Imgui requires it; legacy uses the existing\n#' preview; none opens no window. Animation retains the legacy path in this version.\n#' @param preview Default")
change(path, '  mode = c("auto", "image", "animation", "preview")\n',
       '  mode = c("auto", "image", "animation", "preview"),\n  gui = c("auto", "imgui", "legacy", "none")\n')
change(path, '  mode = match.arg(mode)\n', '''  mode = match.arg(mode)
  gui = match.arg(gui)
  if (gui == "none") {
    preview = FALSE
    interactive = FALSE
    deferred_render = FALSE
  }
''')
change(path, '    if (length(batch_blockers) == 0) {', '''    if (gui == "imgui") {
      batch_blockers = c(batch_blockers, "native editor requested")
    }
    if (length(batch_blockers) == 0) {''')
change(path, '        mode = mode\n      )', '        mode = mode,\n        gui = gui\n      )')
change(path, '        preview = if (identical(mode, "preview")) TRUE else preview,',
       '        preview = gui != "none" && (if (identical(mode, "preview")) TRUE else preview),')
change(path, '    return(render_animation_camera(', '''    if (gui == "imgui") {
      stop("The native editor currently supports still-image renders only.", call. = FALSE)
    }
    return(render_animation_camera(''')
change(path, '      preview = if (render_mode == "preview") TRUE else preview,',
       '      preview = gui != "none" && (if (render_mode == "preview") TRUE else preview),')
change(path, '  init_time()\n', '''  if (gui == "none") preview = FALSE
  if (gui == "imgui") preview = TRUE

  init_time()
''')
change(path, '    preview &&\n      interactive &&', '    gui == "legacy" &&\n      preview &&\n      interactive &&')
change(path, '  #Pathtrace Scene\n', '''  if (gui == "imgui" && render_info$debug_channel != 0) {
    stop("The native editor currently requires debug_channel = 'none'.", call. = FALSE)
  }
  native_gui = resolve_native_gui(gui, isTRUE(preview) && render_info$debug_channel == 0)
  if (!is.null(native_gui$api)) {
    on.exit(rimgui::release_api(native_gui$api), add = TRUE)
  }
  render_info$native_gui = native_gui

  #Pathtrace Scene
''')

path = "src/core/PreviewDisplay.h"
change(path, '#include "Rcpp.h"', '#include "Rcpp.h"\n#include "rimgui_adapter.h"')
change(path, '  ~PreviewDisplay();', '''  ~PreviewDisplay();
  RayrenderGui* native_gui = nullptr; // Owned by the outer R unwind boundary.
  void AttachNativeGui(RayrenderGui*,bool edit,bool deferred);
  bool DrawNativeGui(adaptive_sampler&,size_t,Float,hitable*,random_gen&);''')
path = "src/core/PreviewDisplay.cpp"
change(path, '  snapshot_width = 0;\n  snapshot_height = 0;',
       '  snapshot_width = _width;\n  snapshot_height = _height;')
# Use renderer image dimensions independently of either legacy window API.
extent = '''  unsigned int display_width = 0;
  unsigned int display_height = 0;
#ifdef RAY_HAS_X11
  display_width = width;
  display_height = height;
#endif
#ifdef RAY_WINDOWS
  display_width = ::width;
  display_height = ::height;
#endif'''
text = changes[path]
assert text.count(extent) == 4
changes[path] = text.replace(extent, '''  const unsigned int display_width = snapshot_width;
  const unsigned int display_height = snapshot_height;''')
for anchor in ['  if(text_overlays.empty() || rgb.empty()) {',
               '  if(line_overlays.empty() || rgb.empty()) {']:
    change(path, anchor, '  const unsigned int width=snapshot_width,height=snapshot_height;\n' + anchor)
change(path, '  if(PollCloseEvent()) {\n    return;\n  }\n#ifdef RAY_HAS_X11', '''  if(PollCloseEvent()) {
    return;
  }
  if(native_gui) {
    if(DrawNativeGui(adaptive_pixel_sampler,ns,percent_done,world,rng)) reset_preview_render();
    return;
  }
#ifdef RAY_HAS_X11''')
change(path, 'bool PreviewDisplay::PollCloseEvent() {', '''bool PreviewDisplay::PollCloseEvent() {
  // During worker waits this touches only GUI-owned state and its last image.
  if(native_gui) { terminate=native_gui->poll();return terminate; }''')
changes[path] += '\n#include "rimgui_preview.h"\n'

path = "src/render_scene_rcpp.cpp"
change(path, '// [[Rcpp::export]]\nList render_scene_rcpp(List scene, List camera_info, List scene_info, List render_info) {',
       'static List render_scene_impl(List scene, List camera_info, List scene_info, List render_info, RayrenderGui* native_gui) {')
change(path, '  preview = preview && debug_channel == 0;', '''  preview = preview && debug_channel == 0;
  bool use_native_gui=false;
  if(render_info.containsElementNamed("native_gui")) {
    List selection=render_info["native_gui"];
    const std::string mode=as<std::string>(selection["mode"]);
    if(mode=="none") preview=false;
    if(mode=="imgui") {
      int32_t status=native_gui->acquire(selection["api"]);
      if(!status) status=native_gui->open(nx,ny);
      if(status) {
        const std::string detail=native_gui->message;
        native_gui->close();
        if(as<bool>(selection["fallback"]) && RayrenderGui::expected_unavailability(status)) {
          Rprintf("Native editor unavailable (status %d, %s); using existing preview.\\n",status,detail.c_str());
        } else {
          stop("Native editor initialization failed (status %d): %s",status,detail.c_str());
        }
      } else {
        use_native_gui=true;
        native_gui->objects=shape.size();
      }
    }
  }
  const bool legacy_preview=preview && !use_native_gui;''')
# These two branches differ only in optional OIDN constructor arguments.
text = changes[path]
assert text.count('PreviewDisplay Display(nx,ny, preview, interactive,') == 2
changes[path] = text.replace('PreviewDisplay Display(nx,ny, preview, interactive,',
                             'PreviewDisplay Display(nx,ny, legacy_preview, interactive,')
change(path, '  // Keep complete, immutable light variants', '''  if(use_native_gui) Display.AttachNativeGui(native_gui,interactive,deferred_render);
  // Keep complete, immutable light variants''')
changes[path] += '\n' + (root / 'inst/rayrender/rimgui_entry.h').read_text()

path = "man/render_scene.Rd"
change(path, '  mode = c("auto", "image", "animation", "preview")\n',
       '  mode = c("auto", "image", "animation", "preview"),\n  gui = c("auto", "imgui", "legacy", "none")\n')
change(path, r"\item{preview}", r'\item{gui}{Default `c("auto", "imgui", "legacy", "none")`. Preview provider. Auto tries the optional native provider for still renders and falls back on classified availability failures. Imgui requires it; legacy uses the existing preview; none opens no window. Animation retains the legacy path in this version.}' + "\n\n" + r"\item{preview}")

# Always use the project's required formatter on generated R edits.
with tempfile.TemporaryDirectory(prefix="rimgui-rayrender-format-") as scratch:
    for path, text in list(changes.items()):
        if path.endswith(".R"):
            temporary = pathlib.Path(scratch) / pathlib.Path(path).name
            temporary.write_text(text)
            subprocess.run(["air", "format", str(temporary)], check=True)
            changes[path] = temporary.read_text()

parts = []
for path, after in changes.items():
    source = ray / path
    before = source.read_text() if source.exists() else ""
    parts.extend(difflib.unified_diff(before.splitlines(True), after.splitlines(True),
                                     fromfile="a/" + path if source.exists() else "/dev/null",
                                     tofile="b/" + path))
(root / "inst/rayrender/optional-gui.patch").write_text("".join(parts))
if len(sys.argv) > 2:
    target = pathlib.Path(sys.argv[2]).resolve()
    if target == ray or target.exists():
        raise RuntimeError("The disposable package path must be new and outside the source checkout")
    target.mkdir(parents=True)
    for name in ["DESCRIPTION", "NAMESPACE", "configure", "configure.win", "cleanup", "cleanup.win",
                 "R", "src", "inst", "man", "tools", "LICENSE", "LICENSE.md"]:
        source = ray / name
        if source.is_dir():
            shutil.copytree(source, target / name,
                            ignore=shutil.ignore_patterns("*.o", "*.so", "*.dll", "*.dylib", "__pycache__"))
        elif source.exists():
            shutil.copy2(source, target / name)
    for path, text in changes.items():
        destination = target / path
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_text(text)
    print(target)
