#include "internal.h"
#include "imgui_internal.h"
#include "ImGuizmo.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <limits>
#include <cstdlib>
#include <filesystem>
#include <array>
#include <cctype>

void rayimgui_assert_failed(const char* expression, const char* file, int line) {
  static thread_local char message[512];
  std::snprintf(message,
                sizeof(message),
                "Private ImGui assertion: %s (%s:%d); close this session",
                expression,
                file,
                line);
  throw rayimgui::Failure(RAYIMGUI_INTERNAL, message);
}

namespace rayimgui {
static std::thread::id owner;
static std::unique_ptr<Session> current;
// Never reuse handles: a closed session or texture must remain detectably stale.
static uint64_t next_id = 1;
static int32_t failure_point = 0;
static void* allocate(size_t size, void*) {
  void* p = std::malloc(size ? size : 1);
  if (!p) {
    throw std::bad_alloc();
  }
  return p;
}

static void deallocate(void* p, void*) {
  std::free(p);
}

void initialize() {
  owner = std::this_thread::get_id();
  ImGui::SetAllocatorFunctions(allocate, deallocate);
}

void inject_failure(int32_t point) {
  failure_point = point;
}

bool take_failure(int32_t point) {
  if (failure_point != point) {
    return false;
  }
  failure_point = 0;
  return true;
}

void fault(int32_t point) {
  if (take_failure(point)) {
    if (point == 1) {
      throw std::bad_alloc();
    }
    throw Failure(point == 2 ? RAYIMGUI_BACKEND_INIT : RAYIMGUI_INTERNAL,
                  "Injected provider failure");
  }
}

int32_t error(rayimgui_error_v1* e, int32_t code, const char* message) noexcept {
  if (e && e->struct_size >= sizeof(*e)) {
    e->code = code;
    if (e->message && e->capacity && e->message != message) {
      std::snprintf(e->message, e->capacity, "%s", message ? message : "");
    }
  }
  return code;
}
// Keep exceptions and thread violations inside the provider. Consumers receive
// status codes and bounded error text through the C ABI.
template <class F> static int32_t boundary(rayimgui_error_v1* e, F f) noexcept {
  try {
    require(owner == std::this_thread::get_id(),
            RAYIMGUI_WRONG_THREAD,
            "GUI calls must run on R's execution thread");
    f();
    return error(e, RAYIMGUI_OK, "");
  } catch (const Failure& x) {
    return error(e, x.code, x.what());
  } catch (const std::bad_alloc&) {
    return error(e, RAYIMGUI_MEMORY, "Native allocation failed");
  } catch (const std::exception& x) {
    return error(e, RAYIMGUI_INTERNAL, x.what());
  } catch (...) {
    return error(e, RAYIMGUI_INTERNAL, "Unknown native exception");
  }
}

template <class T> static void structure(const T* p) {
  require(p && p->struct_size >= sizeof(T),
          RAYIMGUI_INVALID,
          "Missing or truncated structure");
}

static uint64_t identifier() {
  require(next_id != UINT64_MAX, RAYIMGUI_LIMIT, "Handle generation exhausted");
  return next_id++;
}
// Phase 0 is idle; phase 1 is callback dispatch. Validate the handle before
// selecting the private ImGui context or allowing phase-sensitive operations.
static Session& session(uint64_t handle, int phase = -1) {
  require(current && handle && current->id == handle,
          RAYIMGUI_STALE,
          "Closed or foreign session handle");
  if (phase >= 0) {
    require(current->dispatch == (phase == 1),
            RAYIMGUI_PHASE,
            phase ? "Operation requires a native draw callback"
                  : "Operation requires an idle session");
    require(!current->poisoned, RAYIMGUI_INTERNAL, "Failed frame; close the session");
  }
  ImGui::SetCurrentContext(current->context);
  return *current;
}

static std::string string(const char* p, uint32_t size) {
  require(size <= 1048576 && (p || size == 0),
          RAYIMGUI_INVALID,
          "Invalid UTF-8 text buffer");
  require(
      !size || !std::memchr(p, '\0', size), RAYIMGUI_INVALID, "Embedded NUL in label");
  return size ? std::string(p, size) : std::string();
}
// Drop borrowed callbacks before destroying the resources they could access.
// Cleanup must also tolerate a session whose initialization only partly succeeded.
static void dispose(Session& s) noexcept {
  s.callbacks.clear();
  ImGui::SetCurrentContext(s.context);
  ImGuizmo::Enable(false);
  for (auto& entry : s.textures) {
    s.backend->destroy(entry.second);
  }
  s.textures.clear();
  if (s.backend) {
    s.backend->shutdown();
  }
  if (s.context) {
    try {
      ImGui::DestroyContext(s.context);
    } catch (...) { /* No callback or R entry during cleanup. */
    }
    s.context = nullptr;
  }
  ImGuizmo::SetImGuiContext(nullptr);
}

void teardown() noexcept {
  if (current) {
    dispose(*current);
    current.reset();
  }
}

// Build a candidate session privately and publish its handle only after the
// context and backend are ready. A failed open leaves no live session behind.
static int32_t open_session(const rayimgui_session_desc_v1* desc, uint64_t* out,
                            rayimgui_error_v1* e) {
  return boundary(e, [&] {
    structure(desc);
    require(out && *out == 0,
            RAYIMGUI_INVALID,
            "Output session must be a zero-initialized handle");
    require(!current, RAYIMGUI_BUSY, "Only one session is supported");
    require(!(desc->flags & ~(RAYIMGUI_HEADLESS | RAYIMGUI_HIDDEN |
                              RAYIMGUI_HISTORY_SHORTCUTS | RAYIMGUI_ESCAPE_CLOSE)),
            RAYIMGUI_INVALID,
            "Unknown session flags");
    require(desc->width > 0 && desc->height > 0 && desc->width <= 16384 &&
                desc->height <= 16384,
            RAYIMGUI_INVALID,
            "Window dimensions must be between 1 and 16384");
    auto title = string(desc->title, desc->title_length);
    auto s = std::make_unique<Session>();
    s->headless = (desc->flags & RAYIMGUI_HEADLESS) != 0;
    s->history_shortcuts = (desc->flags & RAYIMGUI_HISTORY_SHORTCUTS) != 0;
    s->escape_closes = (desc->flags & RAYIMGUI_ESCAPE_CLOSE) != 0;
    if (s->headless) {
      s->backend = none_backend();
    } else {
#if RAYIMGUI_NATIVE
      s->backend = glfw_backend();
#else
      throw Failure(RAYIMGUI_BACKEND_NOT_BUILT,
                    "Native backend not built; install with --with-gui=glfw");
#endif
    }
    try {
      fault(1);
      s->context = ImGui::CreateContext();
      ImGuizmo::SetImGuiContext(s->context);
      auto& io = ImGui::GetIO();
      io.IniFilename = nullptr;
      io.LogFilename = nullptr;
      io.ConfigFlags =
          ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_NavEnableKeyboard;
      io.ConfigWindowsMoveFromTitleBarOnly = true;
      io.ConfigErrorRecoveryEnableAssert = true;
      io.ConfigErrorRecoveryEnableDebugLog = false;
      io.ConfigErrorRecoveryEnableTooltip = false;
      ImGui::StyleColorsDark();
      s->backend->open(
          title, desc->width, desc->height, (desc->flags & RAYIMGUI_HIDDEN) != 0);
      fault(2);
      s->id = identifier();
      s->previous = std::chrono::steady_clock::now();
      s->backend->leave();
      *out = s->id;
      current = std::move(s);
    } catch (...) {
      dispose(*s);
      throw;
    }
  });
}

static int32_t close_session(uint64_t* handle, rayimgui_error_v1* e) {
  return boundary(e, [&] {
    require(handle, RAYIMGUI_INVALID, "NULL handle address");
    if (!*handle) {
      return;
    }
    auto& s = session(*handle);
    require(!s.dispatch, RAYIMGUI_PHASE, "Cannot close during callback dispatch");
    dispose(s);
    current.reset();
    *handle = 0;
  });
}

static int32_t register_callback(uint64_t handle, const rayimgui_callback_v1* desc,
                                 uint64_t* out, rayimgui_error_v1* e) {
  return boundary(e, [&] {
    auto& s = session(handle, 0);
    structure(desc);
    require(out && !*out && desc->draw_ui,
            RAYIMGUI_INVALID,
            "Invalid callback or output handle");
    require(desc->abi_major == 1, RAYIMGUI_ABI, "Unsupported callback ABI");
    require(
        s.callbacks.size() < 128, RAYIMGUI_LIMIT, "At most 128 callbacks per session");
    auto id = identifier();
    s.callbacks.push_back({id, *desc});
    *out = id;
  });
}

static int32_t unregister_callback(uint64_t handle, uint64_t* callback,
                                   rayimgui_error_v1* e) {
  return boundary(e, [&] {
    auto& s = session(handle, 0);
    require(callback, RAYIMGUI_INVALID, "NULL callback handle address");
    if (!*callback) {
      return;
    }
    auto it =
        std::find_if(s.callbacks.begin(), s.callbacks.end(), [&](const Callback& x) {
          return x.id == *callback;
        });
    require(it != s.callbacks.end(), RAYIMGUI_STALE, "Expired callback handle");
    s.callbacks.erase(it);
    *callback = 0;
  });
}
// Mirror the consumer's Begin/End stack, including scopes that were not active.
// This also lets a failed frame unwind any scopes left open by its callback.
static void end_scope(Session& s, uint32_t kind) {
  require(!s.scopes.empty() && s.scopes.back().kind == kind,
          RAYIMGUI_PHASE,
          "Mismatched Begin/End operation");
  auto scope = s.scopes.back();
  if (scope.active) {
    switch (kind) {
    case RAYIMGUI_WINDOW_BEGIN:
      ImGui::End();
      break;
    case RAYIMGUI_CHILD_BEGIN:
      ImGui::EndChild();
      break;
    case RAYIMGUI_ID_PUSH:
      ImGui::PopID();
      break;
    case RAYIMGUI_TREE_BEGIN:
      ImGui::TreePop();
      break;
    case RAYIMGUI_MENU_BAR_BEGIN:
      ImGui::EndMenuBar();
      break;
    case RAYIMGUI_MENU_BEGIN:
      ImGui::EndMenu();
      break;
    case RAYIMGUI_CONTEXT_BEGIN:
      ImGui::EndPopup();
      break;
    case RAYIMGUI_TAB_BAR_BEGIN:
      ImGui::EndTabBar();
      break;
    case RAYIMGUI_TAB_BEGIN:
      ImGui::EndTabItem();
      break;
    case RAYIMGUI_DISABLED_BEGIN:
      ImGui::EndDisabled();
      break;
    }
  }
  s.scopes.pop_back();
}
// Draw focus after callbacks so the border follows the final input/gizmo state.
// Draw-list primitives do not create items, intercept clicks or enter snapshots.
static void draw_viewport_focus(Session& s) {
  if (!s.has_viewport || !s.viewport_input_queried) {
    return;
  }
  auto* window = ImGui::FindWindowByID(s.viewport_window);
  if (!window || window->SkipItems) {
    return;
  }
  const auto& view = s.viewport;
  const bool focused =
      view.focused && (s.viewport_keyboard_available || view.gizmo_active ||
                       (view.gizmo_hovered && !view.widget_owns_mouse));
  if (!focused) {
    return;
  }
  const float thickness = 2 * ImGui::GetFontSize() / 13.f;
  const float inset = thickness / 2;
  const ImVec2 minimum(view.x, view.y),
      maximum(view.x + view.width, view.y + view.height);
  auto* draw = window->DrawList;
  draw->PushClipRect(window->InnerClipRect.Min, window->InnerClipRect.Max, true);
  draw->PushClipRect(minimum, maximum, true);
  draw->AddRect(ImVec2(minimum.x + inset, minimum.y + inset),
                ImVec2(maximum.x - inset, maximum.y - inset),
                IM_COL32(65, 175, 255, 255),
                0,
                0,
                thickness);
  draw->PopClipRect();
  draw->PopClipRect();
}

// A frame owns callback dispatch and presentation as one operation. On failure,
// unwind GUI scopes, restore the host context, and require the session to close.
static int32_t step(uint64_t handle, rayimgui_step_v1* out, rayimgui_error_v1* e) {
  return boundary(e, [&] {
    auto& s = session(handle, 0);
    structure(out);
    bool frame_started = false;
    s.has_viewport = false;
    s.viewport_input_queried = s.viewport_keyboard_available = false;
    s.gizmo_drawn = false;
    auto now = std::chrono::steady_clock::now();
    double dt = std::chrono::duration<double>(now - s.previous).count();
    s.previous = now;
    auto& io = ImGui::GetIO();
    io.DeltaTime = static_cast<float>(std::max(0.000001, std::min(dt, 0.25)));
    try {
      s.backend->begin();
      ImGui::NewFrame();
      frame_started = true;
      ImGuizmo::BeginFrame();
      s.dockspace = ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport());
      s.dispatch = true;
      for (auto& cb : s.callbacks) {
        int32_t status;
        try {
          status = cb.desc.draw_ui(api(), handle, cb.desc.userdata, e);
        } catch (...) {
          throw Failure(RAYIMGUI_CALLBACK_ERROR,
                        "Consumer exception escaped its callback thunk");
        }
        require(status == RAYIMGUI_OK,
                RAYIMGUI_CALLBACK_ERROR,
                e && e->struct_size >= sizeof(*e) && e->message && e->capacity &&
                        e->message[0]
                    ? e->message
                    : "Native draw callback returned an error");
        require(s.scopes.empty(),
                RAYIMGUI_PHASE,
                "Callback left Begin/End operations unmatched");
      }
      // A hidden viewport or deselected object submits no gizmo. Stop
      // capture now; never retain or dereference a borrowed model pointer.
      if (!s.gizmo_drawn) {
        ImGuizmo::Enable(false);
        s.gizmo_active = false;
        s.gizmo_id = 0;
      }
      draw_viewport_focus(s);
      // Escape is a window-level close request for consumers that opt in.
      // Read the press directly: text fields and popups can lock key ownership,
      // but must not swallow this shortcut. Finish the frame and let the consumer
      // stop its workers and close the session through its normal cleanup path.
      const auto* escape = ImGui::GetKeyData(ImGuiKey_Escape);
      if (s.escape_closes && s.backend->focused() && escape->Down &&
          escape->DownDuration == 0.0f) {
        s.close_requested = true;
      }
      // Route application history once per key press, from any focused panel.
      // Text fields and active drags keep their own input/undo behavior; consumers
      // opt in and drain these value-only events after the callback has returned.
      if (s.history_shortcuts && s.backend->focused() && (io.KeyCtrl || io.KeySuper) &&
          !io.KeyAlt && ImGui::IsKeyPressed(ImGuiKey_Z, false) && !io.WantTextInput &&
          !ImGui::IsAnyItemActive() && !s.gizmo_active &&
          !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId) &&
          s.events.size() < 1024) {
        rayimgui_event_v1 event{};
        event.struct_size = sizeof(event);
        event.phase = RAYIMGUI_COMMIT;
        event.command = io.KeyShift ? RAYIMGUI_COMMAND_REDO : RAYIMGUI_COMMAND_UNDO;
        s.events.push_back(event);
      }
      s.dispatch = false;
      ImGui::Render();
      frame_started = false;
      fault(3);
      s.backend->present();
      s.backend->leave();
      out->close_requested = s.close_requested || s.backend->closing();
      out->frame = ++s.frame;
      out->delta_seconds = dt;
      out->width = io.DisplaySize.x;
      out->height = io.DisplaySize.y;
      out->framebuffer_scale_x = io.DisplayFramebufferScale.x;
      out->framebuffer_scale_y = io.DisplayFramebufferScale.y;
      out->focused = s.backend->focused();
      out->want_keyboard = io.WantCaptureKeyboard;
    } catch (...) {
      s.dispatch = false;
      s.poisoned = true;
      s.close_requested = true;
      if (frame_started) {
        try {
          while (!s.scopes.empty()) {
            end_scope(s, s.scopes.back().kind);
          }
          ImGui::EndFrame();
        } catch (...) {
        }
      }
      s.backend->leave();
      throw;
    }
  });
}

static int32_t request_close(uint64_t h, rayimgui_error_v1* e) {
  return boundary(e, [&] {
    session(h).close_requested = true;
  });
}

static Texture& texture(Session& s, uint64_t id) {
  auto it = s.textures.find(id);
  require(it != s.textures.end(), RAYIMGUI_STALE, "Stale or foreign texture handle");
  return it->second;
}

const Texture& test_texture(uint64_t h, uint64_t id) {
  return texture(session(h), id);
}
// Validate the caller's buffer before copying pixels into provider-owned storage.
// Upload a candidate first so a failed upload does not publish partial state.
static void image_update(Session& s, Texture& tex, const rayimgui_image_v1* image) {
  structure(image);
  require(image->width && image->height && image->width <= 16384 &&
              image->height <= 16384,
          RAYIMGUI_INVALID,
          "Image dimensions must be between 1 and 16384");
  require(image->origin == RAYIMGUI_TOP_LEFT || image->origin == RAYIMGUI_BOTTOM_LEFT,
          RAYIMGUI_INVALID,
          "Unknown pixel origin");
  require(image->channels == RAYIMGUI_RGBA || image->channels == RAYIMGUI_BGRA,
          RAYIMGUI_INVALID,
          "Unknown channel order");
  require(image->alpha == RAYIMGUI_OPAQUE || image->alpha == RAYIMGUI_STRAIGHT,
          RAYIMGUI_INVALID,
          "Unknown alpha convention");
  require(image->color_space == RAYIMGUI_DISPLAY_ENCODED,
          RAYIMGUI_INVALID,
          "Only display-encoded RGBA8 is supported");
  uint64_t row = uint64_t(image->width) * 4;
  require(image->row_stride >= row && image->pixels,
          RAYIMGUI_INVALID,
          "Invalid image stride or pixels");
  require(image->height == 1 ||
              image->row_stride <= (UINT64_MAX - row) / (image->height - 1),
          RAYIMGUI_INVALID,
          "Image stride overflow");
  uint64_t needed = image->row_stride * (image->height - 1) + row;
  require(needed <= image->buffer_length && needed <= SIZE_MAX,
          RAYIMGUI_INVALID,
          "Image buffer too short or too large");
  bool resized = tex.width != image->width || tex.height != image->height;
  if (!resized && tex.version == image->version) {
    return;
  }
  fault(1);
  // Convert to tightly packed top-left RGBA. Never retain the caller's buffer.
  std::vector<uint8_t> pixels(static_cast<size_t>(row * image->height));
  for (uint32_t y = 0; y < image->height; ++y) {
    uint32_t source_y = image->origin == RAYIMGUI_TOP_LEFT ? y : image->height - 1 - y;
    auto src = image->pixels + static_cast<size_t>(source_y * image->row_stride);
    auto dst = pixels.data() + y * row;
    std::memcpy(dst, src, static_cast<size_t>(row));
    for (uint32_t x = 0; x < image->width; ++x) {
      if (image->channels == RAYIMGUI_BGRA) {
        std::swap(dst[4 * x], dst[4 * x + 2]);
      }
      if (image->alpha == RAYIMGUI_OPAQUE) {
        dst[4 * x + 3] = 255;
      }
    }
  }
  Texture next;
  next.width = image->width;
  next.height = image->height;
  next.version = image->version;
  next.pixels = std::move(pixels);
  next.gpu = tex.gpu;
  try {
    s.backend->upload(next, resized);
  } catch (...) {
    if (next.gpu && next.gpu != tex.gpu) {
      s.backend->destroy(next);
    }
    throw;
  }
  tex = std::move(next);
}

static int32_t texture_create(uint64_t h, const rayimgui_image_v1* image, uint64_t* out,
                              rayimgui_error_v1* e) {
  return boundary(e, [&] {
    auto& s = session(h, 0);
    require(out && !*out,
            RAYIMGUI_INVALID,
            "Texture output must be a zero-initialized handle");
    require(s.textures.size() < 128, RAYIMGUI_LIMIT, "At most 128 textures");
    auto id = identifier();
    auto it = s.textures.emplace(id, Texture()).first;
    try {
      image_update(s, it->second, image);
    } catch (...) {
      s.backend->destroy(it->second);
      s.textures.erase(it);
      throw;
    }
    *out = id;
  });
}

static int32_t texture_update(uint64_t h, uint64_t t, const rayimgui_image_v1* image,
                              rayimgui_error_v1* e) {
  return boundary(e, [&] {
    auto& s = session(h, 0);
    image_update(s, texture(s, t), image);
  });
}

static int32_t texture_destroy(uint64_t h, uint64_t* t, rayimgui_error_v1* e) {
  return boundary(e, [&] {
    auto& s = session(h, 0);
    require(t, RAYIMGUI_INVALID, "NULL texture handle address");
    if (!*t) {
      return;
    }
    s.backend->destroy(texture(s, *t));
    s.textures.erase(*t);
    *t = 0;
  });
}

static uint32_t item_flags(bool changed) {
  uint32_t flags = changed ? RAYIMGUI_CHANGED | RAYIMGUI_UPDATE : 0;
  if (ImGui::IsItemActive()) {
    flags |= RAYIMGUI_ACTIVE;
  }
  if (ImGui::IsItemHovered()) {
    flags |= RAYIMGUI_HOVERED;
  }
  if (ImGui::IsItemActivated()) {
    flags |= RAYIMGUI_BEGIN;
  }
  if (ImGui::IsItemDeactivated()) {
    flags |= RAYIMGUI_DEACTIVATED;
  }
  if (ImGui::IsItemDeactivatedAfterEdit()) {
    flags |= RAYIMGUI_COMMIT;
  }
  if (ImGui::IsItemVisible()) {
    flags |= RAYIMGUI_VISIBLE;
  }
  return flags;
}

#include "angle_widget.h"
#include "file_picker.h"

static void numeric(const rayimgui_widget_v1& w, bool integer) {
  require(w.count > 0 && w.count <= 4 &&
              (integer ? w.integers != nullptr : w.numbers != nullptr),
          RAYIMGUI_INVALID,
          "Numeric widget requires 1..4 values");
  require(std::isfinite(w.minimum) && std::isfinite(w.maximum) &&
              std::isfinite(w.speed) && w.speed >= 0 && w.speed <= 1e6,
          RAYIMGUI_INVALID,
          "Invalid numeric bounds or speed");
  if (!integer) {
    for (uint32_t i = 0; i < w.count; ++i) {
      require(std::isfinite(w.numbers[i]), RAYIMGUI_INVALID, "Non-finite widget value");
    }
  }
}
// ImGui's scalar parser accepts a numeric prefix (for example "1e" as 1).
// Consumers can opt into complete-number validation while text entry is active.
static bool invalid_numeric_text(rayimgui_widget_v1& w) {
  if (!(w.options & RAYIMGUI_VALIDATE_NUMBER)) {
    return false;
  }
  require(w.text && w.text_capacity > 0 && w.text_capacity <= 1048576,
          RAYIMGUI_INVALID,
          "Numeric validation requires a diagnostic buffer");
  w.text[0] = '\0';
  auto* state = ImGui::GetInputTextState(GImGui->ActiveId);
  if (!ImGui::IsItemActive() || !ImGui::TempInputIsActive(GImGui->ActiveId) || !state ||
      !state->TextA.Data) {
    return false;
  }
  const char* input = state->TextA.Data;
  char* end = nullptr;
  const double value = std::strtod(input, &end);
  const bool parsed = end != input;
  while (end && std::isspace(static_cast<unsigned char>(*end))) {
    ++end;
  }
  const char* message = nullptr;
  if (!parsed || !end || *end != '\0') {
    message = "Enter a complete number.";
  } else if (!std::isfinite(value)) {
    message = "Enter a finite number.";
  } else if (w.kind == RAYIMGUI_INT &&
             (value != std::floor(value) || value < INT32_MIN || value > INT32_MAX)) {
    message = "Enter a whole number within the 32-bit integer range.";
  }
  if (message) {
    std::snprintf(w.text, w.text_capacity, "%s", message);
  }
  return message != nullptr;
}

// Initialize a generic workspace once. Dock nodes then resize with the main
// viewport, and user changes to the panel arrangement survive subsequent frames.
static void dock_window(Session& s, uint32_t options) {
  const uint32_t slots[] = {RAYIMGUI_DOCK_LEFT,
                            RAYIMGUI_DOCK_CENTER,
                            RAYIMGUI_DOCK_RIGHT_TOP,
                            RAYIMGUI_DOCK_RIGHT_BOTTOM,
                            RAYIMGUI_DOCK_BOTTOM};
  unsigned chosen = 5;
  for (unsigned i = 0; i < 5; ++i) {
    if (options & slots[i]) {
      require(chosen == 5, RAYIMGUI_INVALID, "Choose one docking slot per window");
      chosen = i;
    }
  }
  if (chosen == 5) {
    return;
  }
  if (!s.dock_layout_ready) {
    ImGui::DockBuilderRemoveNode(s.dockspace);
    ImGui::DockBuilderAddNode(s.dockspace, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(s.dockspace, ImGui::GetMainViewport()->WorkSize);
    ImGuiID center = s.dockspace, right = 0;
    ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, .22f, &s.dock_slots[0], &center);
    ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, .35f, &right, &center);
    ImGui::DockBuilderSplitNode(
        right, ImGuiDir_Up, .38f, &s.dock_slots[2], &s.dock_slots[3]);
    s.dock_slots[1] = center;
    ImGui::DockBuilderFinish(s.dockspace);
    s.dock_layout_ready = true;
  }
  if (chosen == 4 && !s.dock_slots[4]) {
    // Add the strip only when requested. Splitting the root preserves the
    // existing column nodes and also supports consumers adding this panel later.
    ImGui::DockBuilderSplitNode(
        s.dockspace, ImGuiDir_Down, .24f, &s.dock_slots[4], nullptr);
    ImGui::DockBuilderFinish(s.dockspace);
  }
  ImGui::SetNextWindowDockID(s.dock_slots[chosen], ImGuiCond_FirstUseEver);
}

// Translate the public widget protocol into private ImGui calls. Scope entries
// track which matching End/Pop calls are required during normal or error cleanup.
static int32_t widget(uint64_t h, rayimgui_widget_v1* w, rayimgui_item_v1* result,
                      rayimgui_error_v1* e) {
  return boundary(e, [&] {
    auto& s = session(h, 1);
    structure(w);
    structure(result);
    result->flags = 0;
    require(w->kind >= 1 && w->kind <= RAYIMGUI_TAB_END,
            RAYIMGUI_INVALID,
            "Unknown widget kind");
    require(
        !(w->options &
          ~(RAYIMGUI_WINDOW_MENU_BAR | RAYIMGUI_WINDOW_POSITION |
            RAYIMGUI_WINDOW_VIEWPORT | RAYIMGUI_COLOR_RGB | RAYIMGUI_DOCK_LEFT |
            RAYIMGUI_DOCK_CENTER | RAYIMGUI_DOCK_RIGHT_TOP |
            RAYIMGUI_DOCK_RIGHT_BOTTOM | RAYIMGUI_TREE_SELECTED | RAYIMGUI_TREE_LEAF |
            RAYIMGUI_TREE_DEFAULT_OPEN | RAYIMGUI_ANGLE_QUARTER | RAYIMGUI_DOCK_BOTTOM |
            RAYIMGUI_CHILD_HORIZONTAL_SCROLL | RAYIMGUI_IMAGE_SELECTED |
            RAYIMGUI_TOOLTIP_ERROR | RAYIMGUI_VALIDATE_NUMBER)),
        RAYIMGUI_INVALID,
        "Unknown widget option");
    require(std::isfinite(w->width) && std::isfinite(w->height) &&
                std::isfinite(w->x) && std::isfinite(w->y),
            RAYIMGUI_INVALID,
            "Invalid widget size or position");
    auto label = string(w->label, w->label_length);
    char suffix[32];
    std::snprintf(
        suffix, sizeof(suffix), "###%llu", static_cast<unsigned long long>(w->id));
    std::string stable = label + suffix;
    bool changed = false, visible = true, has_item = true;
    // Reserve before Begin so allocation failure cannot strand a scope.
    if (s.scopes.capacity() < s.scopes.size() + 1) {
      s.scopes.reserve(s.scopes.size() + 16);
    }
    if (w->width > 0 && (w->kind == RAYIMGUI_DOUBLE || w->kind == RAYIMGUI_INT ||
                         w->kind == RAYIMGUI_COMBO)) {
      ImGui::SetNextItemWidth(w->width);
    }
    switch (w->kind) {
    case RAYIMGUI_WINDOW_BEGIN:
      dock_window(s, w->options);
      if (w->options & RAYIMGUI_WINDOW_POSITION) {
        ImGui::SetNextWindowPos(ImVec2(w->x, w->y), ImGuiCond_FirstUseEver);
      }
      if (w->width > 0 && w->height > 0) {
        ImGui::SetNextWindowSize(ImVec2(w->width, w->height), ImGuiCond_FirstUseEver);
      }
      visible = ImGui::Begin(
          stable.c_str(),
          nullptr,
          ((w->options & RAYIMGUI_WINDOW_MENU_BAR) ? ImGuiWindowFlags_MenuBar : 0) |
              ((w->options & RAYIMGUI_WINDOW_VIEWPORT) ? ImGuiWindowFlags_NoNavInputs
                                                       : 0));
      s.scopes.push_back({w->kind, true});
      has_item = false;
      break;
    case RAYIMGUI_WINDOW_END:
      end_scope(s, RAYIMGUI_WINDOW_BEGIN);
      has_item = false;
      break;
    case RAYIMGUI_CHILD_BEGIN:
      visible = ImGui::BeginChild(stable.c_str(),
                                  ImVec2(w->width, w->height),
                                  0,
                                  (w->options & RAYIMGUI_CHILD_HORIZONTAL_SCROLL)
                                      ? ImGuiWindowFlags_HorizontalScrollbar
                                      : 0);
      s.scopes.push_back({w->kind, true});
      has_item = false;
      break;
    case RAYIMGUI_CHILD_END:
      end_scope(s, RAYIMGUI_CHILD_BEGIN);
      has_item = false;
      break;
    case RAYIMGUI_ID_PUSH:
      ImGui::PushID(stable.c_str());
      s.scopes.push_back({w->kind, true});
      has_item = false;
      break;
    case RAYIMGUI_ID_POP:
      end_scope(s, RAYIMGUI_ID_PUSH);
      has_item = false;
      break;
    case RAYIMGUI_TEXT:
      ImGui::TextUnformatted(label.c_str(), label.c_str() + label.size());
      break;
    case RAYIMGUI_BUTTON:
      changed = ImGui::Button(stable.c_str(), ImVec2(w->width, w->height));
      break;
    case RAYIMGUI_CHECKBOX: {
      require(w->integers && w->count == 1,
              RAYIMGUI_INVALID,
              "Checkbox requires one integer");
      bool checked = *w->integers != 0;
      changed = ImGui::Checkbox(stable.c_str(), &checked);
      *w->integers = checked;
      break;
    }
    case RAYIMGUI_INT: {
      numeric(*w, true);
      std::array<int32_t, 4> original{};
      std::copy_n(w->integers, w->count, original.begin());
      require(w->minimum >= INT32_MIN && w->minimum <= INT32_MAX &&
                  w->maximum >= INT32_MIN && w->maximum <= INT32_MAX,
              RAYIMGUI_INVALID,
              "Integer bounds overflow");
      int32_t lo = static_cast<int32_t>(w->minimum),
              hi = static_cast<int32_t>(w->maximum);
      changed = ImGui::DragScalarN(stable.c_str(),
                                   ImGuiDataType_S32,
                                   w->integers,
                                   w->count,
                                   static_cast<float>(w->speed),
                                   lo < hi ? &lo : nullptr,
                                   lo < hi ? &hi : nullptr);
      if (invalid_numeric_text(*w)) {
        std::copy_n(original.begin(), w->count, w->integers);
        changed = false;
        result->flags |= RAYIMGUI_INPUT_INVALID;
      }
      break;
    }
    case RAYIMGUI_DOUBLE: {
      numeric(*w, false);
      std::array<double, 4> original{};
      std::copy_n(w->numbers, w->count, original.begin());
      changed = ImGui::DragScalarN(stable.c_str(),
                                   ImGuiDataType_Double,
                                   w->numbers,
                                   w->count,
                                   static_cast<float>(w->speed),
                                   w->minimum < w->maximum ? &w->minimum : nullptr,
                                   w->minimum < w->maximum ? &w->maximum : nullptr);
      if (invalid_numeric_text(*w)) {
        std::copy_n(original.begin(), w->count, w->numbers);
        changed = false;
        result->flags |= RAYIMGUI_INPUT_INVALID;
      }
      break;
    }
    case RAYIMGUI_ANGLE:
      numeric(*w, false);
      require(w->count == 1 && w->minimum < w->maximum,
              RAYIMGUI_INVALID,
              "Angle requires one value and increasing bounds");
      require((w->options & RAYIMGUI_ANGLE_QUARTER)
                  ? (w->minimum >= -90 && w->minimum <= 0 && w->maximum == 90)
                  : (w->minimum == 0 && w->maximum == 360),
              RAYIMGUI_INVALID,
              "Angle bounds must cover the quarter arc or full circle");
      result->flags = angle_widget(*w, label, stable);
      return;
    case RAYIMGUI_COLOR: {
      numeric(*w, false);
      require(w->count == 3 && std::isfinite(w->fraction) && w->fraction >= 0,
              RAYIMGUI_INVALID,
              "Color requires RGB and nonnegative intensity");
      float color[3];
      for (int i = 0; i < 3; ++i) {
        require(w->numbers[i] >= 0 && w->numbers[i] <= 1,
                RAYIMGUI_INVALID,
                "RGB must be in [0,1]");
        color[i] = static_cast<float>(w->numbers[i]);
      }
      changed = ImGui::ColorEdit3(stable.c_str(), color);
      for (int i = 0; i < 3; ++i) {
        w->numbers[i] = color[i];
      }
      double minimum = 0;
      if (!(w->options & RAYIMGUI_COLOR_RGB)) {
        changed |= ImGui::DragScalar((std::string("Intensity") + suffix + "i").c_str(),
                                     ImGuiDataType_Double,
                                     &w->fraction,
                                     0.05f,
                                     &minimum);
      }
      break;
    }
    case RAYIMGUI_FILE_PICKER:
    case RAYIMGUI_INPUT_TEXT:
      require(w->text && w->text_capacity > 0 && w->text_capacity <= 1048576 &&
                  std::memchr(w->text, 0, w->text_capacity),
              RAYIMGUI_INVALID,
              "Text requires a bounded NUL-terminated writable buffer");
      if (w->kind == RAYIMGUI_FILE_PICKER) {
        result->flags = file_picker(s, *w, stable);
        return;
      }
      changed = ImGui::InputText(stable.c_str(), w->text, w->text_capacity);
      break;
    case RAYIMGUI_COMBO: {
      require(w->integers && w->count == 1 && w->choices && w->choice_lengths &&
                  w->choice_count && w->choice_count <= 1024,
              RAYIMGUI_INVALID,
              "Invalid combo choices");
      require(*w->integers >= 0 &&
                  static_cast<uint32_t>(*w->integers) < w->choice_count,
              RAYIMGUI_INVALID,
              "Combo index out of bounds");
      std::vector<std::string> choices;
      choices.reserve(w->choice_count);
      for (uint32_t i = 0; i < w->choice_count; ++i) {
        choices.push_back(string(w->choices[i], w->choice_lengths[i]));
      }
      if (ImGui::BeginCombo(stable.c_str(), choices[*w->integers].c_str())) {
        for (uint32_t i = 0; i < w->choice_count; ++i) {
          ImGui::PushID(static_cast<int>(i));
          if (ImGui::Selectable(choices[i].c_str(),
                                *w->integers == static_cast<int32_t>(i))) {
            *w->integers = i;
            changed = true;
          }
          ImGui::PopID();
        }
        ImGui::EndCombo();
      }
      break;
    }
    case RAYIMGUI_TREE_BEGIN: {
      ImGuiTreeNodeFlags flags =
          ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
      if (w->options & RAYIMGUI_TREE_SELECTED) {
        flags |= ImGuiTreeNodeFlags_Selected;
      }
      if (w->options & RAYIMGUI_TREE_LEAF) {
        flags |= ImGuiTreeNodeFlags_Leaf;
      }
      if (w->options & RAYIMGUI_TREE_DEFAULT_OPEN) {
        flags |= ImGuiTreeNodeFlags_DefaultOpen;
      }
      visible = ImGui::TreeNodeEx(stable.c_str(), flags);
      // Clicking an arrow only expands/collapses; clicking the label selects.
      changed = ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen();
      s.scopes.push_back({w->kind, visible});
      break;
    }
    case RAYIMGUI_TREE_END:
      end_scope(s, RAYIMGUI_TREE_BEGIN);
      has_item = false;
      break;
    case RAYIMGUI_MENU_BAR_BEGIN:
      visible = ImGui::BeginMenuBar();
      s.scopes.push_back({w->kind, visible});
      has_item = false;
      break;
    case RAYIMGUI_MENU_BAR_END:
      end_scope(s, RAYIMGUI_MENU_BAR_BEGIN);
      has_item = false;
      break;
    case RAYIMGUI_MENU_BEGIN:
      visible = ImGui::BeginMenu(stable.c_str());
      s.scopes.push_back({w->kind, visible});
      break;
    case RAYIMGUI_MENU_END:
      end_scope(s, RAYIMGUI_MENU_BEGIN);
      has_item = false;
      break;
    case RAYIMGUI_MENU_ITEM:
      changed = ImGui::MenuItem(stable.c_str());
      break;
    case RAYIMGUI_CONTEXT_BEGIN:
      // Right-click opens a menu without activating the preceding item. Its
      // disabled state and clipping still determine whether it can be opened.
      visible = ImGui::BeginPopupContextItem(suffix, ImGuiPopupFlags_MouseButtonRight);
      s.scopes.push_back({w->kind, visible});
      has_item = false;
      break;
    case RAYIMGUI_CONTEXT_END:
      end_scope(s, RAYIMGUI_CONTEXT_BEGIN);
      has_item = false;
      break;
    case RAYIMGUI_TAB_BAR_BEGIN:
      visible = ImGui::BeginTabBar(suffix);
      s.scopes.push_back({w->kind, visible});
      has_item = false;
      break;
    case RAYIMGUI_TAB_BAR_END:
      end_scope(s, RAYIMGUI_TAB_BAR_BEGIN);
      has_item = false;
      break;
    case RAYIMGUI_TAB_BEGIN:
      require(!s.scopes.empty() && s.scopes.back().kind == RAYIMGUI_TAB_BAR_BEGIN &&
                  s.scopes.back().active,
              RAYIMGUI_PHASE,
              "Tab requires an active tab bar");
      // Stable IDs retain the selected tab across frames and label changes.
      visible = ImGui::BeginTabItem(stable.c_str());
      s.scopes.push_back({w->kind, visible});
      has_item = false;
      break;
    case RAYIMGUI_TAB_END:
      end_scope(s, RAYIMGUI_TAB_BEGIN);
      has_item = false;
      break;
    case RAYIMGUI_SEPARATOR:
      ImGui::Separator();
      has_item = false;
      break;
    case RAYIMGUI_SAME_LINE:
      ImGui::SameLine();
      has_item = false;
      break;
    case RAYIMGUI_DISABLED_BEGIN:
      require(w->integers && w->count == 1,
              RAYIMGUI_INVALID,
              "Disabled scope requires one integer");
      ImGui::BeginDisabled(*w->integers != 0);
      s.scopes.push_back({w->kind, true});
      has_item = false;
      break;
    case RAYIMGUI_DISABLED_END:
      end_scope(s, RAYIMGUI_DISABLED_BEGIN);
      has_item = false;
      break;
    case RAYIMGUI_PROGRESS:
      require(
          std::isfinite(w->fraction), RAYIMGUI_INVALID, "Invalid progress fraction");
      ImGui::ProgressBar(static_cast<float>(std::clamp(w->fraction, 0.0, 1.0)),
                         ImVec2(w->width, w->height),
                         label.c_str());
      break;
    case RAYIMGUI_IMAGE: {
      auto& t = texture(s, w->texture);
      s.has_viewport = false;
      s.viewport = {};
      s.viewport.struct_size = sizeof(s.viewport);
      auto* window = ImGui::GetCurrentWindow();
      if (window->SkipItems) {
        visible = false;
        has_item = false;
        break;
      }
      auto origin = ImGui::GetCursorScreenPos();
      auto avail = ImGui::GetContentRegionAvail();
      float width = w->width > 0 ? w->width : std::max(1.0f, avail.x),
            height = w->height > 0 ? w->height : std::max(1.0f, avail.y);
      float scale = std::min(width / t.width, height / t.height);
      float iw = t.width * scale, ih = t.height * scale;
      ImVec2 offset((width - iw) * 0.5f, (height - ih) * 0.5f);
      ImGui::Dummy(ImVec2(width, height));
      visible = ImGui::IsRectVisible(
          ImVec2(origin.x + offset.x, origin.y + offset.y),
          ImVec2(origin.x + offset.x + iw, origin.y + offset.y + ih));
      if (!visible) {
        has_item = false;
        break;
      }
      ImGui::GetWindowDrawList()->AddImage(
          static_cast<ImTextureID>(s.headless ? 1 : t.gpu),
          ImVec2(origin.x + offset.x, origin.y + offset.y),
          ImVec2(origin.x + offset.x + iw, origin.y + offset.y + ih));
      auto& v = s.viewport;
      v = {};
      v.struct_size = sizeof(v);
      v.x = origin.x + offset.x;
      v.y = origin.y + offset.y;
      v.width = iw;
      v.height = ih;
      v.letterbox_x = offset.x;
      v.letterbox_y = offset.y;
      auto& io = ImGui::GetIO();
      v.mouse_x = io.MousePos.x - v.x;
      v.mouse_y = io.MousePos.y - v.y;
      v.framebuffer_scale_x = io.DisplayFramebufferScale.x;
      v.framebuffer_scale_y = io.DisplayFramebufferScale.y;
      v.focused = s.backend->focused();
      v.inside = v.mouse_x >= 0 && v.mouse_y >= 0 && v.mouse_x < iw && v.mouse_y < ih;
      v.mouse_down = ImGui::IsMouseDown(0);
      v.mouse_clicked = ImGui::IsMouseClicked(0);
      v.mouse_released = ImGui::IsMouseReleased(0);
      // ImGui captures empty-window clicks with MoveId even when title-only
      // moving is enabled. That is the viewport's own input, not a widget.
      bool other_active = GImGui->ActiveId != 0 && GImGui->ActiveId != window->MoveId;
      v.widget_owns_mouse =
          !ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows |
                                  ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) ||
          other_active || ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId);
      v.background_click =
          v.inside && v.focused && v.mouse_clicked && !v.widget_owns_mouse;
      s.viewport_window = window->ID;
      s.viewport_input_queried = s.viewport_keyboard_available = false;
      s.has_viewport = true;
      break;
    }
    case RAYIMGUI_IMAGE_BUTTON: {
      auto& t = texture(s, w->texture);
      require(w->width > 0 && w->height > 0,
              RAYIMGUI_INVALID,
              "Image button requires positive dimensions");
      // One ordinary input item owns the image and caption. It must never
      // replace the main viewport or its camera/gizmo input metadata.
      const ImVec2 origin = ImGui::GetCursorScreenPos();
      const ImVec2 padding = ImGui::GetStyle().FramePadding;
      const float caption = label.empty() ? 0 : ImGui::GetTextLineHeightWithSpacing();
      changed = ImGui::Button(
          suffix,
          ImVec2(w->width + 2 * padding.x, w->height + caption + 2 * padding.y));
      if (ImGui::IsItemVisible()) {
        const float scale = std::min(w->width / t.width, w->height / t.height);
        const ImVec2 begin(origin.x + padding.x + (w->width - t.width * scale) / 2,
                           origin.y + padding.y + (w->height - t.height * scale) / 2);
        const ImVec2 end(begin.x + t.width * scale, begin.y + t.height * scale);
        auto* draw = ImGui::GetWindowDrawList();
        // Letterbox the image without stretching it.
        draw->AddRectFilled(ImVec2(origin.x + padding.x, origin.y + padding.y),
                            ImVec2(origin.x + padding.x + w->width,
                                   origin.y + padding.y + w->height + caption),
                            ImGui::GetColorU32(ImGuiCol_WindowBg));
        draw->AddImage(static_cast<ImTextureID>(s.headless ? 1 : t.gpu), begin, end);
        if (!label.empty()) {
          draw->PushClipRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), true);
          draw->AddText(ImVec2(origin.x + padding.x, origin.y + padding.y + w->height),
                        ImGui::GetColorU32(ImGuiCol_Text),
                        label.c_str());
          draw->PopClipRect();
        }
        if (w->options & RAYIMGUI_IMAGE_SELECTED) {
          draw->AddRect(ImGui::GetItemRectMin(),
                        ImGui::GetItemRectMax(),
                        ImGui::GetColorU32(ImGuiCol_PlotHistogram),
                        0,
                        0,
                        2);
        }
      }
      break;
    }
    case RAYIMGUI_IMAGE_OVERLAY: {
      auto& t = texture(s, w->texture);
      require(std::isfinite(w->fraction) && w->fraction >= 0 && w->fraction <= 1,
              RAYIMGUI_INVALID,
              "Overlay opacity must be between zero and one");
      has_item = false;
      auto* window = ImGui::GetCurrentWindow();
      visible = s.has_viewport && window->ID == s.viewport_window && !window->SkipItems;
      if (!visible) {
        break;
      }
      // Match the letterboxed image exactly. This draw-only layer cannot steal
      // clicks from picking/gizmos, advance the cursor, or register a viewport.
      const auto& v = s.viewport;
      const ImVec2 begin(v.x, v.y), end(v.x + v.width, v.y + v.height);
      auto* draw = ImGui::GetWindowDrawList();
      draw->PushClipRect(begin, end, true);
      draw->AddImage(static_cast<ImTextureID>(s.headless ? 1 : t.gpu),
                     begin,
                     end,
                     ImVec2(0, 0),
                     ImVec2(1, 1),
                     IM_COL32(255, 255, 255, int(255 * w->fraction)));
      draw->PopClipRect();
      break;
    }
    case RAYIMGUI_TOOLTIP:
      // Decorate the last input without advancing layout or stealing its input.
      // Keep diagnostics hoverable even while its text editor or popup is active.
      if ((w->options & RAYIMGUI_TOOLTIP_ERROR) && !label.empty() &&
          ImGui::IsItemVisible()) {
        auto* draw = ImGui::GetWindowDrawList();
        draw->AddRectFilled(ImGui::GetItemRectMin(),
                            ImGui::GetItemRectMax(),
                            IM_COL32(230, 45, 45, 55),
                            3);
        draw->AddRect(ImGui::GetItemRectMin(),
                      ImGui::GetItemRectMax(),
                      IM_COL32(255, 75, 75, 255),
                      3,
                      0,
                      1.5f);
      }
      if (!label.empty() &&
          ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)) {
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 36);
        ImGui::TextUnformatted(label.c_str());
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
      }
      has_item = false;
      break;
    }
    result->flags |= has_item ? item_flags(changed) : 0;
    if (visible) {
      result->flags |= RAYIMGUI_VISIBLE;
    } else {
      result->flags &= ~RAYIMGUI_VISIBLE;
    }
    if (changed && (w->kind == RAYIMGUI_BUTTON || w->kind == RAYIMGUI_MENU_ITEM ||
                    w->kind == RAYIMGUI_COMBO || w->kind == RAYIMGUI_CHECKBOX)) {
      result->flags |= RAYIMGUI_COMMIT;
    }
  });
}

// Finite entries alone are insufficient: transforms must also be invertible.
// Pivoted elimination rejects singular matrices before they reach ImGuizmo.
static void matrix(const float* m) {
  require(m, RAYIMGUI_INVALID, "NULL matrix");
  double a[4][4];
  for (int i = 0; i < 16; ++i) {
    require(std::isfinite(m[i]), RAYIMGUI_INVALID, "Non-finite matrix");
    a[i % 4][i / 4] = m[i];
  }
  for (int col = 0; col < 4; ++col) {
    int pivot = col;
    for (int r = col + 1; r < 4; ++r) {
      if (std::abs(a[r][col]) > std::abs(a[pivot][col])) {
        pivot = r;
      }
    }
    require(std::abs(a[pivot][col]) > 1e-12, RAYIMGUI_INVALID, "Singular matrix");
    for (int k = 0; k < 4; ++k) {
      std::swap(a[col][k], a[pivot][k]);
    }
    for (int r = col + 1; r < 4; ++r) {
      double f = a[r][col] / a[col][col];
      for (int k = col; k < 4; ++k) {
        a[r][k] -= f * a[col][k];
      }
    }
  }
}
// The gizmo's handles use normalized directions. Normalize with double precision
// before calling ImGuizmo so its float epsilon cannot erase a nearly flat axis.
static std::array<double, 3> model_scale(const float* model) {
  std::array<double, 3> lengths;
  for (int axis = 0; axis < 3; ++axis) {
    lengths[axis] = std::hypot(double(model[4 * axis]),
                               double(model[4 * axis + 1]),
                               double(model[4 * axis + 2]));
    require(lengths[axis] > 0 && std::isfinite(lengths[axis]),
            RAYIMGUI_INVALID,
            "Object scale must be finite and nonzero");
  }
  return lengths;
}
static void unit_scale(float* model) {
  const auto lengths = model_scale(model);
  for (int axis = 0; axis < 3; ++axis) {
    for (int row = 0; row < 3; ++row) {
      model[4 * axis + row] /= lengths[axis];
    }
  }
}

// Convert handle movement back to real object scales using the gesture's start.
// Ordinary scales retain proportional movement; below unit scale, dragging has
// a fixed sensitivity so a flattened object can grow again in a single gesture.
static void recoverable_scale(const float* start, float* model) {
  const auto origin = model_scale(start);
  const auto handles = model_scale(model);
  auto ratios = handles;
  for (double& ratio : ratios) {
    if (std::abs(ratio - 1) < 1e-6) {
      ratio = 1; // Normalizing a rotated basis must not edit an untouched axis.
    }
  }
  if (ratios[0] == 1 && ratios[1] == 1 && ratios[2] == 1) {
    std::memcpy(model, start, 16 * sizeof(float));
    return;
  }
  std::array<double, 3> scales;
  const bool uniform =
      std::abs(ratios[0] - ratios[1]) < 1e-6 && std::abs(ratios[0] - ratios[2]) < 1e-6;
  if (uniform) {
    // The center handle must preserve proportions, even for unequal scales.
    // Stop shrinking when any axis reaches the floor; caller-supplied smaller
    // scales remain valid and can grow without jumping on the initial click.
    const double largest = *std::max_element(origin.begin(), origin.end());
    double floor = 0;
    for (double value : origin) {
      floor = std::max(floor, std::min(1.0, .001 / value));
    }
    const double factor =
        std::max(floor, 1 + (ratios[0] - 1) * std::max(largest, 1.0) / largest);
    for (int axis = 0; axis < 3; ++axis) {
      scales[axis] = origin[axis] * factor;
    }
  } else {
    for (int axis = 0; axis < 3; ++axis) {
      scales[axis] =
          std::max(std::min(.001, origin[axis]),
                   origin[axis] + (ratios[axis] - 1) * std::max(origin[axis], 1.0));
    }
  }
  // Scale the existing directions, retaining rotations, reflections and origin.
  for (int axis = 0; axis < 3; ++axis) {
    for (int row = 0; row < 3; ++row) {
      model[4 * axis + row] *= scales[axis] / handles[axis];
    }
  }
}
// ImGuizmo can emit geometry before its edited matrix is validated. Save enough
// draw-list state to remove that geometry if the candidate transform is invalid.
struct GizmoDrawCheckpoint {
  ImDrawList* draw;
  int vertices, indices, commands, clips;
  unsigned int vertex_index;
  ImDrawCmd last_command;
  ImDrawCmdHeader header;
  explicit GizmoDrawCheckpoint(ImDrawList* list)
      : draw(list), vertices(list->VtxBuffer.Size), indices(list->IdxBuffer.Size),
        commands(list->CmdBuffer.Size), clips(list->_ClipRectStack.Size),
        vertex_index(list->_VtxCurrentIdx), last_command(list->CmdBuffer.back()),
        header(list->_CmdHeader) {
  }
  void restore() {
    draw->VtxBuffer.resize(vertices);
    draw->IdxBuffer.resize(indices);
    draw->CmdBuffer.resize(commands);
    draw->CmdBuffer.back() = last_command;
    draw->_ClipRectStack.resize(clips);
    draw->_CmdHeader = header;
    draw->_VtxCurrentIdx = vertex_index;
    draw->_VtxWritePtr =
        draw->VtxBuffer.Data ? draw->VtxBuffer.Data + vertices : nullptr;
    draw->_IdxWritePtr =
        draw->IdxBuffer.Data ? draw->IdxBuffer.Data + indices : nullptr;
  }
};
// Edit a local matrix and commit only validated output. Drag cancellation restores
// a copied baseline; no caller-owned matrix pointer is retained between frames.
static int32_t gizmo(uint64_t h, const rayimgui_gizmo_v1* g, rayimgui_item_v1* out,
                     rayimgui_error_v1* e) {
  return boundary(e, [&] {
    auto& s = session(h, 1);
    structure(g);
    structure(out);
    structure(g->viewport);
    require(s.has_viewport, RAYIMGUI_PHASE, "Draw an image viewport before its gizmo");
    require(!s.gizmo_drawn,
            RAYIMGUI_LIMIT,
            "Only one selected-object gizmo is supported per frame");
    matrix(g->view);
    matrix(g->projection_matrix);
    matrix(g->model);
    require(g->operation >= 1 && g->operation <= 3 && g->mode >= 1 && g->mode <= 2 &&
                g->projection >= 1 && g->projection <= 2,
            RAYIMGUI_INVALID,
            "Invalid gizmo mode");
    const auto& v = *g->viewport;
    require(std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.width) &&
                std::isfinite(v.height) && v.width > 0 && v.height > 0,
            RAYIMGUI_INVALID,
            "Invalid gizmo viewport");
    require(g->snap_enabled <= 1, RAYIMGUI_INVALID, "Invalid snap flag");
    if (g->snap_enabled) {
      for (float x : g->snap) {
        require(std::isfinite(x) && x > 0,
                RAYIMGUI_INVALID,
                "Snap increments must be finite and positive");
      }
    }
    s.gizmo_drawn = true;
    auto* draw = ImGui::GetWindowDrawList();
    ImGuizmo::SetDrawlist(draw);
    ImGuizmo::SetOrthographic(g->projection == RAYIMGUI_ORTHOGRAPHIC);
    ImGuizmo::SetRect(v.x, v.y, v.width, v.height);
    // One active gizmo per session; the full 64-bit application ID is retained.
    ImGuizmo::PushID(0);
    ImGuizmo::Enable(!s.viewport.widget_owns_mouse && s.viewport.focused);
    bool before = s.gizmo_active && s.gizmo_id == g->id;
    float original[16], edited[16];
    std::memcpy(original, g->model, sizeof(original));
    std::memcpy(edited, original, sizeof(edited));
    const bool scaling = g->operation == RAYIMGUI_SCALE;
    if (scaling) {
      unit_scale(edited);
    }
    GizmoDrawCheckpoint drawing(draw);
    auto operation = g->operation == RAYIMGUI_TRANSLATE ? ImGuizmo::TRANSLATE
                     : g->operation == RAYIMGUI_ROTATE  ? ImGuizmo::ROTATE
                                                        : ImGuizmo::SCALE;
    bool changed = ImGuizmo::Manipulate(g->view,
                                        g->projection_matrix,
                                        operation,
                                        g->mode == RAYIMGUI_LOCAL ? ImGuizmo::LOCAL
                                                                  : ImGuizmo::WORLD,
                                        edited,
                                        nullptr,
                                        g->snap_enabled ? g->snap : nullptr);
    bool active = ImGuizmo::IsUsing();
    bool hovered = ImGuizmo::IsOver();
    ImGuizmo::PopID();
    if (take_failure(4)) {
      edited[0] = std::numeric_limits<float>::infinity();
    }
    if (take_failure(5)) {
      for (int i = 0; i < 4; ++i) {
        edited[i] = 0;
      }
    }
    bool valid = true;
    try {
      matrix(edited);
      if (scaling) {
        if (changed && (active || before)) {
          recoverable_scale(before ? s.gizmo_start : original, edited);
          matrix(edited);
        } else {
          // The unit-scale proxy is private: idle/click-only frames return the
          // consumer matrix unchanged, and cancellation keeps its real baseline.
          std::memcpy(edited, original, sizeof(edited));
        }
        changed = std::memcmp(edited, original, sizeof(edited)) != 0;
      }
    } catch (const Failure&) {
      valid = false;
    }
    // A bad library result must never poison the consumer's authoritative
    // matrix or submit its invalid overlay geometry to the renderer.
    if (!valid) {
      drawing.restore();
    }
    bool cancel =
        !valid ||
        (before && (!s.viewport.focused || ImGui::IsKeyPressed(ImGuiKey_Escape)));
    out->flags = (active ? RAYIMGUI_ACTIVE : 0) | (hovered ? RAYIMGUI_HOVERED : 0) |
                 (changed ? RAYIMGUI_CHANGED | RAYIMGUI_UPDATE : 0);
    if (active && !before) {
      std::memcpy(s.gizmo_start, original, sizeof(original));
      out->flags |= RAYIMGUI_BEGIN;
    }
    if (cancel) {
      std::memcpy(g->model, before ? s.gizmo_start : original, sizeof(original));
      ImGuizmo::Enable(false);
      active = false;
      out->flags = RAYIMGUI_CANCEL | RAYIMGUI_CHANGED;
    } else {
      std::memcpy(g->model, edited, sizeof(edited));
      if (before && !active) {
        out->flags |= RAYIMGUI_COMMIT | RAYIMGUI_DEACTIVATED;
      }
    }
    s.gizmo_active = active;
    s.gizmo_id = g->id;
    s.viewport.gizmo_hovered = hovered;
    s.viewport.gizmo_active = active;
    s.viewport.background_click =
        s.viewport.background_click && !hovered && !active && !before;
  });
}

static int32_t viewport(uint64_t h, rayimgui_viewport_v1* out, rayimgui_error_v1* e) {
  return boundary(e, [&] {
    auto& s = session(h, 1);
    structure(out);
    require(s.has_viewport, RAYIMGUI_PHASE, "No image viewport in this frame");
    *out = s.viewport;
  });
}
// Share keyboard ownership checks between viewport navigation and panel shortcuts.
// Panel queries never expose mouse input or require an image viewport.
static int32_t read_input(uint64_t h, rayimgui_input_v1* out, rayimgui_error_v1* e,
                          bool keyboard_only) {
  return boundary(e, [&] {
    auto& s = session(h, 1);
    structure(out);
    auto* window = ImGui::GetCurrentWindow();
    if (keyboard_only) {
      const bool in_window =
          std::any_of(s.scopes.begin(), s.scopes.end(), [](const Scope& scope) {
            return scope.kind == RAYIMGUI_WINDOW_BEGIN;
          });
      require(in_window && !window->SkipItems,
              RAYIMGUI_PHASE,
              "Read window input inside a visible window");
    } else {
      require(s.has_viewport && window->ID == s.viewport_window && !window->SkipItems,
              RAYIMGUI_PHASE,
              "Read input in the window containing the visible image");
    }
    *out = {};
    out->struct_size = sizeof(*out);
    auto& io = ImGui::GetIO();
    bool other_active = GImGui->ActiveId && GImGui->ActiveId != window->MoveId;
    bool blocked =
        other_active || ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId) ||
        s.viewport.gizmo_active || (!keyboard_only && s.viewport.gizmo_hovered) ||
        !s.backend->focused();
    out->keyboard_available =
        !blocked && !io.WantTextInput &&
        ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
    if (!keyboard_only) {
      s.viewport_input_queried = true;
      s.viewport_keyboard_available = out->keyboard_available;
    }
    out->mouse_available = !keyboard_only && !blocked && s.viewport.inside &&
                           !s.viewport.widget_owns_mouse;
    out->modifiers = (io.KeyShift ? RAYIMGUI_SHIFT : 0) |
                     (io.KeyCtrl ? RAYIMGUI_CTRL : 0) | (io.KeyAlt ? RAYIMGUI_ALT : 0) |
                     (io.KeySuper ? RAYIMGUI_SUPER : 0);
    const ImGuiKey extra[] = {ImGuiKey_Tab,
                              ImGuiKey_LeftArrow,
                              ImGuiKey_RightArrow,
                              ImGuiKey_UpArrow,
                              ImGuiKey_DownArrow,
                              ImGuiKey_Enter,
                              ImGuiKey_Escape,
                              ImGuiKey_LeftBracket,
                              ImGuiKey_RightBracket,
                              ImGuiKey_Comma,
                              ImGuiKey_Period,
                              ImGuiKey_Slash,
                              ImGuiKey_Space,
                              ImGuiKey_KeypadEnter};
    if (out->keyboard_available) {
      for (unsigned k = 0; k < RAYIMGUI_KEY_COUNT; ++k) {
        ImGuiKey key = k < 26   ? static_cast<ImGuiKey>(ImGuiKey_A + k)
                       : k < 36 ? static_cast<ImGuiKey>(ImGuiKey_0 + k - 26)
                                : extra[k - 36];
        if (ImGui::IsKeyDown(key)) {
          out->keys_down |= RAYIMGUI_KEY_BIT(k);
        }
        if (ImGui::IsKeyPressed(key, false)) {
          out->keys_pressed |= RAYIMGUI_KEY_BIT(k);
        }
        if (ImGui::IsKeyPressed(key, true)) {
          out->keys_repeated |= RAYIMGUI_KEY_BIT(k);
        }
      }
    }
    if (out->mouse_available) {
      for (unsigned k = 0; k < 3; ++k) {
        if (ImGui::IsMouseDown(k)) {
          out->mouse_down |= 1u << k;
        }
        if (ImGui::IsMouseClicked(k)) {
          out->mouse_clicked |= 1u << k;
        }
        if (ImGui::IsMouseReleased(k)) {
          out->mouse_released |= 1u << k;
        }
      }
    }
  });
}
// The original input entry point retains its visible-image contract.
static int32_t input(uint64_t h, rayimgui_input_v1* out, rayimgui_error_v1* e) {
  return read_input(h, out, e, false);
}

static int32_t window_input(uint64_t h, rayimgui_input_v1* out, rayimgui_error_v1* e) {
  return read_input(h, out, e, true);
}

// Copy small edit notifications into a bounded queue. Consumers drain the queue
// while idle, where they can safely apply changes outside the draw callback.
static int32_t event_push(uint64_t h, const rayimgui_event_v1* event,
                          rayimgui_error_v1* e) {
  return boundary(e, [&] {
    auto& s = session(h, 1);
    structure(event);
    require(event->count <= 4 &&
                (event->phase == RAYIMGUI_BEGIN || event->phase == RAYIMGUI_UPDATE ||
                 event->phase == RAYIMGUI_COMMIT || event->phase == RAYIMGUI_CANCEL),
            RAYIMGUI_INVALID,
            "Invalid event payload or phase");
    for (uint32_t i = 0; i < event->count; ++i) {
      require(std::isfinite(event->values[i]),
              RAYIMGUI_INVALID,
              "Non-finite event payload");
    }
    require(
        s.events.size() < 1024, RAYIMGUI_LIMIT, "Event queue full; poll between steps");
    s.events.push_back(*event);
  });
}

static int32_t event_poll(uint64_t h, rayimgui_event_v1* out, rayimgui_error_v1* e) {
  return boundary(e, [&] {
    auto& s = session(h, 0);
    structure(out);
    require(!s.events.empty(), RAYIMGUI_EMPTY, "No pending events");
    *out = s.events.front();
    s.events.pop_front();
  });
}

const rayimgui_api_v1* api() {
  static const rayimgui_api_v1 table = {
      {sizeof(rayimgui_api_v1),
       RAYIMGUI_ABI_MAJOR,
       RAYIMGUI_ABI_MINOR,
       0,
       RAYIMGUI_CAP_HEADLESS | RAYIMGUI_CAP_DOCKING | RAYIMGUI_CAP_GIZMO |
           RAYIMGUI_CAP_RGBA8 | RAYIMGUI_CAP_WIDGETS | RAYIMGUI_CAP_EVENTS |
           RAYIMGUI_CAP_INPUT | (RAYIMGUI_NATIVE ? RAYIMGUI_CAP_NATIVE : 0)},
      open_session,
      close_session,
      register_callback,
      unregister_callback,
      step,
      request_close,
      texture_create,
      texture_update,
      texture_destroy,
      widget,
      gizmo,
      viewport,
      event_push,
      event_poll,
      input,
      window_input};
  return &table;
}
}
