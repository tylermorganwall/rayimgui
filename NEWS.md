# rayimgui 0.0.19

* Share the GLFW runtime through glfwr. Other packages can keep their
  windows and graphics contexts open when an editor session closes.
* Install the C protocol guide with the package and report ABI 1.12.
* Release the R references to closed API handles.

# rayimgui 0.0.18

* Show a blue border when an image viewport owns navigation or transform input.
  The border does not capture input or change image pixels. No ABI change.

# rayimgui 0.0.17

* Add tab bars and tabs to the native widget protocol (ABI 1.12), with stable
  selection and paired scopes for hidden and visible tab contents.

# rayimgui 0.0.16

* Add item context menus with paired Begin/End widgets (ABI 1.11). Right-click
  menus preserve the underlying item's normal selection behavior.

# rayimgui 0.0.15

* Add keyboard input scoped to a visible panel and its children (ABI 1.10).
  Consumers can handle panel shortcuts while text fields, active widgets,
  popups and unfocused windows retain their keyboard ownership.

# rayimgui 0.0.14

* Keep nearly flat objects recoverable with the scale gizmo. Scale drags use
  stable handle directions, a positive lower limit and usable sensitivity near
  zero; the center handle preserves proportions. No ABI change.

# rayimgui 0.0.13

* Add an editable path/file-picker widget and red input diagnostics with hover
  messages (ABI 1.9). File browsing works within the GUI on each native backend.

# rayimgui 0.0.12

* Add an opt-in Escape-to-close session flag (ABI 1.8). The shortcut works from
  every focused panel, including active text fields, popups and transform drags.

# rayimgui 0.0.11

* Add opt-in application undo/redo shortcut events (ABI 1.7) for Control/Command-Z
  and Control/Command-Shift-Z. Active text fields retain their native text history.

# rayimgui 0.0.10

* Add an optional bottom docking slot, horizontal child scrolling, and
  captioned image buttons with selection highlighting (ABI 1.6). Image buttons
  preserve the main viewport and its input state.

# rayimgui 0.0.9

* Add a generic angle widget (ABI 1.5): a draggable quarter arc or full circle
  with an embedded numeric input and combined drag/text interaction flags.

# rayimgui 0.0.8

* Add a generic RGBA image overlay widget (ABI 1.4). Consumers can display
  selection masks without changing image pixels, viewport input, or layout.

# rayimgui 0.0.7

- Add ABI 1.3 initial docking slots for resizable editor workspaces.
- Add selected/leaf/default-open tree options and label-click selection events.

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
