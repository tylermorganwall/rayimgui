# rayimgui native protocol (development 1.12)

## Scale interaction

Scale handles use a unit-basis proxy and map each drag from its original object
transform. Scales below one retain usable sensitivity when dragged larger.
Shrinking stops at a magnitude of 0.001 per axis, or the starting magnitude if
the consumer supplied a smaller value. Uniform scaling preserves proportions
and stops when its smallest axis reaches that limit. Idle and click-only frames
preserve the caller matrix; cancellation restores the full gesture baseline.
The proxy never replaces the returned object matrix.

## Tab bars (ABI 1.12)

Pair `RAYIMGUI_TAB_BAR_BEGIN` with `RAYIMGUI_TAB_BAR_END`. Submit tabs inside a
visible bar, pairing each `RAYIMGUI_TAB_BEGIN` with `RAYIMGUI_TAB_END`. Submit a
tab's contents only when its BEGIN returns VISIBLE; always submit its END.
The provider calls the underlying End operation only for active scopes.

Stable widget IDs preserve the selected tab across frames. The first tab is
selected initially. Tab selection is presentation state and does not report
CHANGED/COMMIT. Check `header.abi_minor >= 12`; no table-layout change.

## Item context menus (ABI 1.11)

Submit `RAYIMGUI_CONTEXT_BEGIN` immediately after the item that owns the menu.
Use a stable, unique widget ID. The menu opens on right-click release without
activating that item. Submit `MENU_ITEM` widgets only when BEGIN returns VISIBLE,
and always pair it with `RAYIMGUI_CONTEXT_END`, including when hidden.

Disabled and clipped items cannot open a new context menu. Menu-item activation
returns CHANGED/COMMIT and closes the menu. Open menus suppress keyboard input
to the surrounding panel. Check `header.abi_minor >= 11`; no table-layout change.

## Panel keyboard input (ABI 1.10)

`window_input(session, &state, &error)` reads keyboard input in the current
visible window, including focus held by one of its children. Call it during the
draw callback after submitting that panel's widgets. It does not require an
image and always returns zero mouse availability and button masks.

Text editing, active widgets, popups, active gizmos, and loss of native window
focus suppress keyboard input. Consumers choose which keys act as shortcuts;
commands remain queued until their normal safe checkpoint.

This function is appended after `input`. Check `header.abi_minor >= 10`,
`RAYIMGUI_CAP_INPUT`, and table size through `RAYIMGUI_MEMBER_SIZE(window_input)`.
The original viewport-only `input` contract is unchanged.

## Paths and validation (ABI 1.9)

`RAYIMGUI_FILE_PICKER` combines an editable path and Browse button. Supply the
same bounded `text`/`text_capacity` buffer as `INPUT_TEXT`, and a stable ID.
The modal browser returns an absolute UTF-8 path only on Open/double-click;
cancelling preserves the input. Directory navigation, refresh and hidden-file
visibility are available. The provider retains no caller buffer. Typed changes
return normal input flags; choosing a file returns `CHANGED | COMMIT`.

After an input, submit `TOOLTIP` with `RAYIMGUI_TOOLTIP_ERROR` and a nonempty
message to tint its row red and show that message on hover. This decoration
preserves layout and input ownership. Consumers own validation and decide which
values to commit. `INT`/`DOUBLE` also accept `RAYIMGUI_VALIDATE_NUMBER` with a
writable diagnostic buffer in `text`/`text_capacity`. Incomplete numeric text
returns `INPUT_INVALID`, a diagnostic, and preserves the previous numeric value;
it does not return `CHANGED`. Range validation remains with the consumer.
Check `header.abi_minor >= 9`; structures remain unchanged.

## Escape to close (ABI 1.8)

Open with `RAYIMGUI_ESCAPE_CLOSE` to make Escape request a session close from
any panel while the native window is focused. Active text fields, popups and
gizmos do not suppress it. `step.close_requested` remains set after the key is
released. The consumer must finish any outstanding work and call `close` through
its normal cleanup path; the provider never destroys a session during a frame.
Consumers without this flag keep the usual widget cancellation behavior.
Check `header.abi_minor >= 8`; no structure or function-table layout changes.

## Application history shortcuts (ABI 1.7)

Open with `RAYIMGUI_HISTORY_SHORTCUTS` to receive `RAYIMGUI_COMMAND_UNDO` for
Control/Command-Z and `RAYIMGUI_COMMAND_REDO` for Control/Command-Shift-Z.
Drain `event_poll` outside callbacks. Events have `phase = COMMIT`, zero
`application_id`/`count`, and are generated once per press from any panel.
They are suppressed while text entry, another active widget, a popup, or a
gizmo owns input, and when the native window is unfocused. The consumer owns
history and safely applies the requested scene changes. Existing consumers
receive no new events unless they opt in. Check `header.abi_minor >= 7`.

## Thumbnail panels (ABI 1.6)

`RAYIMGUI_DOCK_BOTTOM` initially docks a window in a full-width strip below the
three-column workspace. The strip is created only if requested, including when
added after other windows. Its divider and tab remain movable.

`RAYIMGUI_IMAGE_BUTTON` uses a texture, stable `id`, caption in `label`, and
positive `width`/`height` for the image box. It preserves aspect ratio with
letterboxing and adds a caption below. `RAYIMGUI_IMAGE_SELECTED` highlights the
border. Clicks return `CHANGED`; ordinary disabled scopes and clipping apply.
It never registers or changes the image viewport used by input and gizmos.
`RAYIMGUI_CHILD_HORIZONTAL_SCROLL` enables a horizontal scrollbar on a child
window, for rows of image buttons separated by `RAYIMGUI_SAME_LINE`.
Positive `width` also sets the input width of `DOUBLE` and `COMBO` widgets,
allowing compact control rows. Texture ownership and destruction follow the
existing texture API.
Check `header.abi_minor >= 6`; no structure or function-table layout changes.

## Angle controls (ABI 1.5)

`RAYIMGUI_ANGLE` edits one finite double in degrees (`numbers`, `count = 1`).
The default is a full circle: zero at the top, increasing clockwise, with
`minimum = 0` and `maximum = 360`. `RAYIMGUI_ANGLE_QUARTER` draws an arc from
zero at the right to 90 at the top; use `maximum = 90` and a minimum from -90
through zero. The numeric input can retain negative values; the quarter-arc
handle stays at zero for them. Merely drawing a widget never clamps its value.

The number is editable inside the arc/circle. Drag its handle, click the track,
or type a value. Numeric edits clamp to the declared bounds. `width`/`height`
size the diagram in logical pixels; zero defaults to a compact 120-pixel square,
scaled with the font and reduced to fit the panel. The label is drawn above it.
Flags combine both input items, including
`ACTIVE`, `CHANGED`, and `COMMIT`, so expensive consumers can wait for release
or text deactivation. Disabled scopes and clipping apply normally.
Check `header.abi_minor >= 5`; no function-table or structure layout changes.

## Image overlays (ABI 1.4)

After a visible image, submit a `RAYIMGUI_IMAGE_OVERLAY` widget in the same
window with an RGBA `texture` and `fraction` opacity from zero to one.
The overlay covers the image's letterboxed rectangle and uses its clipping.
It adds no input item, changes no cursor position, and preserves the viewport
and gizmo input state. Missing, hidden, or other-window images produce no draw.
The consumer owns mask generation and uploads ordinary alpha textures.
Check `header.abi_minor >= 4` before using this widget; table layout is unchanged.


This ABI remains **unfrozen**. Version 0.0.4 is an implementation and integration
test release. Release 1.0 requires the outstanding platform and frontend gates
in TEST-REPORT.md. Neither the ImGui C++ ABI nor the private backend is public.

## RGB material colors (ABI 1.2)

`RAYIMGUI_COLOR_RGB` on a `RAYIMGUI_COLOR` widget displays bounded RGB editing
without the separate intensity drag control. `fraction` is still validated
and remains unchanged. Check `header.abi_minor >= 2` before using this option.
The function table and existing widget behavior are unchanged.

## Viewport input (ABI 1.1)

The `input` function is appended after `event_poll`; all ABI 1.0 fields and
signatures are unchanged. Check `RAYIMGUI_CAP_INPUT`, the table size through
`RAYIMGUI_MEMBER_SIZE(input)`, and the function pointer before calling it.
Older clients can continue using the original table prefix.

Call `input(session, &state, &error)` from the native draw callback, after a
visible image and its optional gizmo, in that image's window. Initialize
`state.struct_size`. The function fills caller-owned `rayimgui_input_v1` storage,
borrows nothing after return, and never calls R. Calls in another phase/window,
or without a visible image, return `RAYIMGUI_PHASE`; malformed outputs return
`RAYIMGUI_INVALID`. Normal session/thread/error rules apply.

Reading viewport `input()` enables a blue focus border when that viewport owns
navigation or transform input. It is drawn after consumer callbacks, using the
final input/gizmo state, without creating input items, altering viewport geometry,
or modifying uploaded image pixels. Panel-only `window_input()` queries do not
enable the border.

Keys are stable provider enums represented by `RAYIMGUI_KEY_BIT(key)` masks.
`keys_down` reports held keys; `keys_pressed` reports the initial press;
`keys_repeated` includes the initial press and keyboard repeat. Shift, Control,
Alt and Super have separate modifier bits. Mouse masks use LEFT/RIGHT/MIDDLE;
image-relative positions and bounds come from `viewport()`.

Keyboard masks are zero unless the image's window has focus and no text editor,
active widget, popup or gizmo owns input. Mouse masks are zero outside the image
or while another widget/gizmo owns input. Use `RAYIMGUI_WINDOW_VIEWPORT` on an
image-only window to let the host handle navigation keys such as Tab/arrows.
This disables ImGui navigation for that window, not for the control panels.
Consumers should discard queued movement when the viewport becomes hidden or
loses input ownership, and apply renderer mutations only at safe checkpoints.

## Optional dependency profile

Use `Suggests: rayimgui`, copy `include/rayimgui/rayimgui_api.h`, `rayimgui_r.h`, and
`LICENSE.protocol`, and retain their attribution. The `consumer` directory is a
complete R package with independently compiled C and C++ clients. It has no
`Imports`, `LinkingTo`, provider symbols or GUI linker flags. The maintainer
script `dev/tools/sync-consumer.R --check` checks the copies and prints SHA-256s.
Installation never searches for provider headers or downloads anything.

The R wrapper resolves availability once, calls `acquire_api(1L)`, roots the
result through `.Call`, and releases it after native cleanup. Native code calls
`rayimgui_api_from_R_v1()` before reading any function pointers. That helper checks
SEXP type, tag, class, non-NULL address, major version, minimum table size and
capabilities. A restored/serialized or released pointer fails validation. A
hostile native extension that forges a tagged pointer to unreadable memory is
outside the contract; no ordinary C pointer validation can make that safe.

## Separate hard dependency profile

Use `Imports: rayimgui`, `importFrom(rayimgui, acquire_api)` in NAMESPACE, and
`LinkingTo: rayimgui` for installed headers. After the namespace has loaded, obtain
the getter once at a safe R boundary:

```c
#include <R_ext/Rdynload.h>
#include <rayimgui/rayimgui_api.h>
rayimgui_get_api_v1_fn getter =
    (rayimgui_get_api_v1_fn) R_GetCCallable("rayimgui", "rayimgui_get_api_v1");
const rayimgui_api_v1 *api = getter(1);
```

Validate the result before use. The getter returns NULL for other majors. No OS
link to rayimgui is required. `R_GetCCallable()` throws on absence, does not load
the namespace, and is not an optional-availability test. Do not call it from
consumer DLL initialization or per frame. There is no static-library consumer
distribution profile.

## Negotiation and compatibility

`rayimgui_api_header_v1` is the fixed prefix: size, major, minor, reserved (zero),
then a 64-bit capability mask. Read only the prefix first, then require at least
`RAYIMGUI_MEMBER_SIZE(last_needed_member)`. An advertised size is a trusted native
provider's promise of readable storage. All functions currently in v1 are
non-NULL. Widget, image, gizmo and event services require their respective
capabilities. Native capability means compiled support, not runtime usability.
Headless sessions are explicit and require HEADLESS; they never satisfy a
request for a native GUI.

Future minor versions append members and structures, without reordering,
changing signatures, reusing values, or changing ownership. New clients must
reject short old tables before reading a member. Incompatible changes require a
new major, external-pointer tag, and getter name; released compatible entry
points must be retained. Public types contain no R/C++/ImGui/backend types.

## Shared function contract

All functions run on the thread that loaded the provider into R, which must
also be Cocoa's process main thread for native macOS sessions. There is one
active session, including headless sessions. Calls from workers return
WRONG_THREAD before touching the registry. This does not authorize concurrent
unloading, nor calling R from workers.

Initialize every descriptor/output structure to zero and set `struct_size` to
`sizeof(struct)`. Larger structures are accepted; unknown flags and invalid
enum values are rejected. Buffers must actually span their stated lengths.
All text is UTF-8 with explicit byte counts; labels exclude a terminating NUL.
Input-text buffers include a NUL and their full writable capacity. Numeric
arrays contain the stated count. Finite values are required. All pointers are
borrowed for the call; callback userdata remains borrowed until unregistration
or close. Provider allocations never need to be freed by the consumer.

Return codes are `rayimgui_status`. Optional caller-owned errors are written only
when `struct_size` is sufficient. Capacity includes the terminating NUL;
messages may truncate. A NULL error buffer is allowed. Never call R error or
allocation APIs, Rcpp, R closures, or throw across a callback. C++ callbacks
must use an exception-catching C-compatible thunk, as in `client_cpp.cpp`.

## Phases, ownership, and lifetimes

| Function | Valid phase | Contract |
| --- | --- | --- |
| open | No active session | Copies title; output handle must start at zero. Failure cleans partial initialization and leaves zero. HEADLESS explicitly selects no display. HIDDEN is for opt-in native tests. |
| close | Between steps, including failed session | Dereferences only the caller's handle storage, validates the integer ID, destroys provider resources, detaches callbacks, and writes zero. Repeating with zero succeeds. A copied stale nonzero ID fails. No downstream cleanup callback is invoked. |
| register_callback | Between steps | Copies descriptor, borrows userdata, returns unique registration ID. Invocation order is registration order. |
| unregister_callback | Between steps | Validates registration ID; writes zero. Then userdata can be freed. Mutation during dispatch returns PHASE. |
| step | Between steps | Poll, begin ImGui, run callbacks, draw and present; returns close/timing/size/focus information. It does not evaluate R or own the host loop. |
| request_close | Between steps or in callback | Sets a flag; the host decides when to end its loop. |
| texture_create/update | Between steps | Validates dimensions, stride, length and overflow, synchronously copies to provider storage and uploads. Caller can reuse the buffer on return. Same dimensions and version skip upload. |
| texture_destroy | Between steps | Removes provider storage and writes zero; a repeated zero handle succeeds. Session close also releases all textures. |
| widget | Draw callback | Uses borrowed buffers, modifies editor values in place, and returns item flags. |
| gizmo | Draw callback, after image | Borrows camera matrices and modifies model matrix; reports interaction state. |
| viewport | Draw callback, after image | Copies the latest image's viewport state. Call again after gizmo for background-click routing. |
| event_push | Draw callback | Copies an application-defined event to a bounded 1024-entry queue; full queue returns LIMIT. |
| event_poll | Between steps | Removes and copies one event, or returns EMPTY. |

Session, texture and registration handles use monotonically increasing 64-bit
IDs in provider registries; no arbitrary opaque address is dereferenced. Handle
generation does not wrap. At most 128 callbacks and 128 textures are allowed.
Strings are bounded to 1 MiB; images/windows to 16384 per dimension. Invalid
inputs fail before their operation modifies ImGui. Frame errors mark the
session failed, discard its frame and require close; they are application
errors and must not trigger fallback.

Every Begin operation, including a false-returning menu/tree Begin, must be
matched by its corresponding End. Draw contents only if VISIBLE is returned.
The wrapper tracks whether upstream needs an End and validates nesting across
windows, child panels, IDs, trees, menus and disabled sections. Each callback
must balance its own scopes. Stable application IDs supply ImGui's `###` suffix;
Images also return VISIBLE only when their image rectangle is visible inside
the current window. A collapsed/hidden window or a fully clipped image submits
no image geometry and invalidates the current viewport. Call viewport/gizmo
only after an image returned VISIBLE. Omitting the gizmo for a frame releases
its active drag state and leaves the last accepted model unchanged; a host
that wants to revert an omitted drag must do so in its own model state.

Visible labels may change without changing identity. Do not reuse IDs within
the same scope. Text, separators and other layout-only operations can use zero.
CHECKBOX uses one int32. INT/DOUBLE use 1..4 values; COMBO indices are zero based.
COLOR uses RGB [0,1] plus a separate nonnegative intensity (`fraction`). It does
not perform tone mapping. INPUT_TEXT also serves path editing; no file dialog,
shell launch or file access is implied.

## Images, transforms and input

RGBA8/BGRA8 supports top/bottom origin, opaque or straight alpha, and already
display-encoded channels. GPU textures use RGBA storage without another sRGB
conversion. The host owns HDR and tone mapping. Images are letterboxed; row
padding is accepted. Never submit a buffer while render workers write it:
publish an immutable snapshot or synchronize before calling update.

Matrices are 16 column-major floats, right-handed, column vectors,
`clip = projection * view * model * position`, OpenGL depth [-1,1], camera
looking along -Z. Translation is elements 12..14. Positive Z rotation takes +X
toward +Y. Keep the full model matrix authoritative. Perspective and
orthographic editing cameras are supported. Panoramic and realistic lenses
need a separate linear editing camera; there is no claim of a direct match.

Gizmo operation is translate/rotate/scale; mode is local/world. Snap increments
are positive translation/scale units or rotation degrees. Flags include
hovered, active, begin, update, commit and cancel. Escape or focus loss during
an active drag restores the starting matrix. Provider-generated non-finite or
singular results also cancel the drag and preserve the starting matrix, without
ending the session. Invalid caller-supplied matrices still return an input error.
The headless tests inject actual
ImGui mouse input and check manipulation and matrix conventions.

Image bounds, letterbox offsets, pointer coordinates, framebuffer scale and
focus are returned in logical units. `widget_owns_mouse` considers the actual
image window, active widgets and popups. After gizmo, `background_click` excludes
gizmo use/hover and active widgets. Picking and camera orbit remain host-owned;
never start them while either service owns the input. One selected-object gizmo
is supported per frame in this release. Native focus, mixed DPI and IME behavior
still need the manual frontend checks.

## R checkpoints and unloading

Keep the API SEXP and any R-owned data rooted throughout native use. A rooted
namespace or pointer does **not** pin DLL code against explicit unload. No
provider function pointer may outlive its active session. Forced unloading of
either owner during native execution is unsupported.

The R demo and C consumer allocate an R unwind continuation before opening the
session. `R_UnwindProtect` closes the session and frees consumer userdata on
ordinary return, error, interrupt, or allocation failure. R checkpoints occur
after step returns, with no ImGui frame or lock active. A renderer with workers
must also cancel/join workers in that cleanup before freeing snapshots. C++ RAII
alone cannot handle R nonlocal jumps.

There are no external-pointer finalizers and no cached consumer function table.
Normal `.onUnload` tears down idle state, clears provider-created external
pointers, and unloads the DLL. No consumer callback runs in this cleanup.
Explicit `release_api()` clears its pointer; close its session first. Clean
close/unload/reload and GC stress are tested by the separate consumer script.

## Private backend boundary

GLFW platform handling and matching ImGui OpenGL3 rendering live behind a
private C++ interface. No backend handle crosses this C ABI. Input callbacks
enqueue bounded native records and do not allocate, call ImGui, enter R or
throw. Dispatch occurs after the OS callback stack unwinds. GL state is kept
in a private context; the previous GLFW context is restored. ImGui windows stay
inside one OS window. No ini/log output or shell handler is enabled. Clipboard
and IME integration are not yet exposed by the custom platform adapter.

Apple deprecated OpenGL; this first backend is a packaging choice. An SDL3/Metal
implementation can replace it behind the same interface. Linux is explicitly
X11 (including use through XWayland), not native Wayland.

## ABI 1.3 editor layout and tree selection

The function-table layout is unchanged. New `WINDOW_BEGIN` options select an
initial dock slot: `RAYIMGUI_DOCK_LEFT`, `RAYIMGUI_DOCK_CENTER`,
`RAYIMGUI_DOCK_RIGHT_TOP`, or `RAYIMGUI_DOCK_RIGHT_BOTTOM`. Choose one per window.
The workspace initializes once per session, then follows host-window resizing
and preserves user rearrangements. Consumers retain ownership of panel contents.

`TREE_BEGIN` accepts `RAYIMGUI_TREE_SELECTED`, `RAYIMGUI_TREE_LEAF`, and
`RAYIMGUI_TREE_DEFAULT_OPEN`. A label click reports `RAYIMGUI_CHANGED`; an arrow
click only changes expansion. `RAYIMGUI_VISIBLE` still determines whether to draw
children, and every begin requires its matching end, including collapsed nodes.
