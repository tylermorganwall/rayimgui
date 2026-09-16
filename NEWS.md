# rimgui 0.0.3

- Hide the image and transform gizmo when the viewport is collapsed or hidden.
  Toggling selection no longer draws an overlay over a closed viewport.
- Respect image clipping and release drag state when no gizmo is submitted.
- Add collapse, selection-toggle, clipping and reopen-during-drag regressions.

# rimgui 0.0.2

- Fix scaling drags that could create a non-finite model matrix and close the
  demo. Scale handles now use screen-space picking and a stable drag plane.
- Validate gizmo results before publishing them. Invalid results cancel the
  drag and preserve the model and editor session.
- Add scale-drag and invalid-result recovery regression tests.
