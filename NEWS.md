# rayimgui 0.0.6

- Rename the package and native protocol prefix to `rayimgui`. Public headers
  are installed under `rayimgui/`; build settings use the `RAYIMGUI_` prefix.
- Keep downstream application integrations outside this repository. Replace
  development Python scripts with R tools and retain no Python scripts.
- Add the ABI 1.2 `RAYIMGUI_COLOR_RGB` widget option for material color controls
  that do not need a separate emission intensity field. The function table
  remains compatible with existing ABI 1 consumers.

# rayimgui 0.0.5

- Allow visible Cocoa windows to take focus in background R processes. Temporarily
  use accessory activation and restore the host policy when the session closes.
- Transfer keyboard focus on a native window click. Interpret Cocoa text events
  only while a text field is active, leaving host keyboard preferences unchanged.
- Add native event regression coverage for focus, typing, numeric drags and
  viewport shortcuts.

# rayimgui 0.0.4

- Append a capability-gated viewport input query to ABI 1.1, preserving the
  existing table prefix. Report keyboard, modifier and mouse-button state.
- Route viewport navigation keys to the consumer and suppress movement input
  during text/widget editing, focus loss, popups and gizmo interaction.

# rayimgui 0.0.3

- Hide the image and transform gizmo when the viewport is collapsed or hidden.
  Toggling selection no longer draws an overlay over a closed viewport.
- Respect image clipping and release drag state when no gizmo is submitted.
- Add collapse, selection-toggle, clipping and reopen-during-drag regressions.

# rayimgui 0.0.2

- Fix scaling drags that could create a non-finite model matrix and close the
  demo. Scale handles now use screen-space picking and a stable drag plane.
- Validate gizmo results before publishing them. Invalid results cancel the
  drag and preserve the model and editor session.
- Add scale-drag and invalid-result recovery regression tests.
