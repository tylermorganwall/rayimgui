# Proposed rayrender integration

`optional-gui.patch` is an unapplied patch against the neighboring rayrender
0.42.0 checkout. It adds `Suggests: rimgui`, attributed protocol headers, a
native preview adapter, and `render_scene(gui = c("auto", "imgui", "legacy", "none"))`.
It adds no provider Imports, LinkingTo or linker flags. The source checkout is
read only; build tests use a disposable copy.

For a still image, auto retains the effective preview setting. With preview
enabled it tries the provider and falls back only for provider absence, ABI
incompatibility, an unbuilt backend or backend initialization failure. Imgui
requires successful initialization. Legacy and none never load the provider.
None disables preview in batch and animation paths too. Animation retains its
existing preview in auto/legacy; explicit imgui reports that animation editing
is unsupported in this version.

## Connected native behavior

- Opens the provider before constructing the existing PreviewDisplay. A
  successful native initialization disables the legacy OS window while keeping
  rayrender's existing camera/render state.
- Publishes an RGBA8 copy after `wait_for_render_jobs` drains all sample tasks.
  Uses rayrender's existing exposure, denoising and overlay code. The provider
  copies the pixels synchronously; no worker accumulation buffer is shared.
- Polls at most once per 16 ms during worker waits, drawing the last complete
  texture. The native callback touches only adapter-owned state. Image updates
  and renderer mutations occur after workers finish.
- Provides progress, exposure, camera reset, deferred final-render and cancel
  controls. Prague atmosphere haze/altitude edits are coalesced in native state
  and applied at the next safe checkpoint using the existing sky callback.
  Callback errors and interrupts propagate; they do not start a fallback GUI.
- Uses an explicit R unwind boundary to close the provider and free its image
  and callback state. C++ errors are captured inside that boundary and rethrown
  after its C frames return. Existing render-job waits cancel and drain workers
  before propagating C++ errors or interrupts.
- Uses image dimensions independently of X11/Windows state for renderer
  overlays, including when only the provider has a native window.

The adapter does **not yet connect scene/material edits, object selection,
transform gizmos, or camera orbit/picking to rayrender's live scene**. Those
features are demonstrated by the separate provider C/C++ editor clients, but
require rayrender-specific scene invalidation and editing-camera work. The
patch is a working preview/fallback integration proposal, not a completed
rayrender scene editor. Animation editing, prolonged interactive tests,
arbitrary R allocation-failure cleanup of existing renderer objects, and
other host platforms remain acceptance work.

## Reproduce the proposed patch and tests

Run from the rimgui checkout (the destination must not exist):

```sh
python3 tools/rayrender-patch.py ../rayrender /tmp/rayrender-gui-test
mkdir -p /tmp/rayrender-gui-lib
MAKEFLAGS=-j2 R CMD INSTALL -l /tmp/rayrender-gui-lib /tmp/rayrender-gui-test
Rscript --vanilla tools/rayrender-integration.R /tmp/rayrender-gui-lib
Rscript --vanilla tools/rayrender-integration.R /tmp/rayrender-gui-lib /path/to/headless-library
# Explicit native-window opt-in; four samples per render, then close:
Rscript --vanilla tools/rayrender-integration.R /tmp/rayrender-gui-lib /path/to/native-library --native
python3 tools/rayrender-interrupt.py /tmp/rayrender-gui-lib /path/to/native-library
```

The first test requires no installed provider in its library paths. The later
processes use the same compiled rayrender DLL. The provider-only CI does not
implicitly claim these integration tests ran against arbitrary rayrender
versions. See `developer/TEST-REPORT.md` for executed results.

Patch context includes rayrender source, copyright Tyler Morgan-Wall and its
contributors, licensed GPL-3; see `LICENSE.rayrender`. New protocol and adapter
files retain their MIT notices. The generator uses `air format` for R changes.
