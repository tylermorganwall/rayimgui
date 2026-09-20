#include "internal.h"
#include "imgui_internal.h"
#include "ImGuizmo.h"
#include "editor_client.h"
#include <cstring>
#include <cstdio>
#include <limits>
#include <cmath>

namespace rayimgui {
struct TestState {
  int calls = 0, mode = 0;
  uint64_t callback = 0;
};
struct Order {
  int* position;
  int* output;
  int value;
  bool live = true;
};
struct EditorInput {
  char text[32]{};
  int32_t year = 2026, fast = 0;
  ImVec2 text_at, year_at, fast_at;
  uint64_t texture = 0;
  rayimgui_input_v1 input{sizeof(input)};
};
static int32_t editor_input_draw(const rayimgui_api_v1* a, uint64_t h, void* data,
                                 rayimgui_error_v1* error) {
  auto& s = *static_cast<EditorInput*>(data);
  rayimgui_item_v1 item{sizeof(item)};
  auto w = editor_widget(RAYIMGUI_WINDOW_BEGIN, 800, "Input regression");
  w.width = 400;
  w.height = 400;
  w.x = 0;
  w.y = 0;
  w.options = RAYIMGUI_WINDOW_POSITION | RAYIMGUI_WINDOW_VIEWPORT;
#define DRAW_INPUT()                                                                   \
  do {                                                                                 \
    int status = a->widget(h, &w, &item, error);                                       \
    if (status)                                                                        \
      return status;                                                                   \
  } while (0)
  DRAW_INPUT();
  auto position = []() {
    auto p = ImGui::GetItemRectMin();
    return ImVec2(p.x + 12, p.y + 8);
  };
  w = editor_widget(RAYIMGUI_INPUT_TEXT, 801, "Text");
  w.text = s.text;
  w.text_capacity = sizeof(s.text);
  DRAW_INPUT();
  s.text_at = position();
  w = editor_widget(RAYIMGUI_INT, 802, "Year");
  w.integers = &s.year;
  w.count = 1;
  w.speed = 1;
  w.minimum = 1;
  w.maximum = 9999;
  DRAW_INPUT();
  s.year_at = position();
  w = editor_widget(RAYIMGUI_CHECKBOX, 803, "Fast preview");
  w.integers = &s.fast;
  w.count = 1;
  DRAW_INPUT();
  s.fast_at = position();
  w = editor_widget(RAYIMGUI_IMAGE, 804, "");
  w.texture = s.texture;
  w.width = 200;
  w.height = 100;
  DRAW_INPUT();
  int status = a->input(h, &s.input, error);
  if (status) {
    return status;
  }
  w = editor_widget(RAYIMGUI_WINDOW_END, 0, "");
  DRAW_INPUT();
#undef DRAW_INPUT
  return 0;
}

struct AngleTest {
  double elevation = 45, azimuth = 90;
  uint32_t elevation_flags = 0, azimuth_flags = 0;
  ImVec2 quarter_center, circle_center, number_center;
  float quarter_radius = 0, circle_radius = 0;
  bool disabled = false, clipped = false;
};
static int32_t angle_draw(const rayimgui_api_v1* api, uint64_t session, void* data,
                          rayimgui_error_v1* error) {
  auto& state = *static_cast<AngleTest*>(data);
  auto w = editor_widget(RAYIMGUI_WINDOW_BEGIN, 850, "Angle controls");
  w.width = 420;
  w.height = 300;
  w.x = w.y = 0;
  w.options = RAYIMGUI_WINDOW_POSITION;
  rayimgui_item_v1 item{sizeof(item)};
  auto status = api->widget(session, &w, &item, error);
  if (status) {
    return status;
  }
  ImGui::BeginDisabled(state.disabled);
  if (state.clipped) {
    ImGui::SetCursorPosY(5000);
  }
  auto origin = ImGui::GetCursorScreenPos();
  origin.y += ImGui::GetFrameHeightWithSpacing();
  const float margin = 1.6f * ImGui::GetFontSize();
  state.quarter_radius = 180 - 2 * margin;
  state.quarter_center =
      ImVec2(origin.x + margin, origin.y + margin + state.quarter_radius);
  state.number_center = ImVec2(state.quarter_center.x + .42f * state.quarter_radius,
                               state.quarter_center.y - .38f * state.quarter_radius);
  w = editor_widget(RAYIMGUI_ANGLE, 851, "Elevation (degrees)");
  w.options = RAYIMGUI_ANGLE_QUARTER;
  w.numbers = &state.elevation;
  w.count = 1;
  w.minimum = -90;
  w.maximum = 90;
  w.width = w.height = 180;
  status = api->widget(session, &w, &item, error);
  state.elevation_flags = item.flags;
  if (status) {
    ImGui::EndDisabled();
    return status;
  }
  ImGui::SameLine();
  origin = ImGui::GetCursorScreenPos();
  origin.y += ImGui::GetFrameHeightWithSpacing();
  state.circle_center = ImVec2(origin.x + 90, origin.y + 90);
  state.circle_radius = 90 - margin;
  w.id = 852;
  w.label = "Azimuth (degrees)";
  w.label_length = 17;
  w.options = 0;
  w.numbers = &state.azimuth;
  w.minimum = 0;
  w.maximum = 360;
  status = api->widget(session, &w, &item, error);
  state.azimuth_flags = item.flags;
  ImGui::EndDisabled();
  if (status) {
    return status;
  }
  w = editor_widget(RAYIMGUI_WINDOW_END, 0, "");
  return api->widget(session, &w, &item, error);
}

struct ImageVisibility {
  uint64_t texture = 0;
  bool collapsed = false, clipped = false;
  uint32_t window_flags = 0, image_flags = 0;
  int indices = 0, viewport_status = 0, overlay_indices = 0;
  bool overlay_cursor_unchanged = false, overlay_viewport_unchanged = false;
  bool overlay_rect_matches = false;
  uint32_t overlay_flags = 0;
  bool focus = false, text_input = false, active_widget = false;
  int input_status = 0;
  rayimgui_input_v1 input{sizeof(input)};
  rayimgui_viewport_v1 viewport{sizeof(viewport)};
};
static int32_t visibility_draw(const rayimgui_api_v1* a, uint64_t h, void* data,
                               rayimgui_error_v1* error) {
  auto& state = *static_cast<ImageVisibility*>(data);
  ImGui::SetNextWindowCollapsed(state.collapsed);
  auto w = editor_widget(RAYIMGUI_WINDOW_BEGIN, 701, "Image visibility");
  w.width = 300;
  w.height = 200;
  w.options = RAYIMGUI_WINDOW_VIEWPORT;
  rayimgui_item_v1 item{sizeof(item)};
  auto status = a->widget(h, &w, &item, error);
  if (status) {
    return status;
  }
  state.window_flags = item.flags;
  if (state.focus) {
    ImGui::SetWindowFocus();
  }
  if (state.clipped) {
    ImGui::SetCursorPosY(5000);
  }
  auto* draw = ImGui::GetWindowDrawList();
  int before = draw->IdxBuffer.Size;
  // Deliberately submit an image even when Begin returned hidden. The
  // provider must not bypass clipping or publish a phantom viewport.
  w = editor_widget(RAYIMGUI_IMAGE, 702, "");
  w.texture = state.texture;
  w.width = 128;
  w.height = 96;
  status = a->widget(h, &w, &item, error);
  if (status) {
    return status;
  }
  state.image_flags = item.flags;
  state.indices = draw->IdxBuffer.Size - before;
  rayimgui_viewport_v1 viewport{sizeof(viewport)};
  state.viewport_status = a->viewport(h, &viewport, error);
  state.viewport = viewport;
  const auto cursor = ImGui::GetCursorScreenPos();
  const int overlay_begin = draw->IdxBuffer.Size;
  const int vertex_begin = draw->VtxBuffer.Size;
  w = editor_widget(RAYIMGUI_IMAGE_OVERLAY, 703, "");
  w.texture = state.texture;
  w.fraction = .5;
  status = a->widget(h, &w, &item, error);
  if (status) {
    return status;
  }
  state.overlay_flags = item.flags;
  state.overlay_indices = draw->IdxBuffer.Size - overlay_begin;
  const auto after_cursor = ImGui::GetCursorScreenPos();
  state.overlay_cursor_unchanged =
      cursor.x == after_cursor.x && cursor.y == after_cursor.y;
  rayimgui_viewport_v1 after_viewport{sizeof(after_viewport)};
  const auto after_status = a->viewport(h, &after_viewport, error);
  state.overlay_viewport_unchanged =
      after_status == state.viewport_status &&
      std::memcmp(&viewport, &after_viewport, sizeof(viewport)) == 0;
  state.overlay_rect_matches = false;
  if (draw->VtxBuffer.Size == vertex_begin + 4) {
    const auto& first = draw->VtxBuffer[vertex_begin].pos;
    const auto& last = draw->VtxBuffer[vertex_begin + 2].pos;
    state.overlay_rect_matches = first.x == viewport.x && first.y == viewport.y &&
                                 last.x == viewport.x + viewport.width &&
                                 last.y == viewport.y + viewport.height;
  }
  ImGui::GetIO().WantTextInput = state.text_input;
  if (state.active_widget) {
    ImGui::SetActiveID(ImGui::GetID("Numeric field"), ImGui::GetCurrentWindow());
  }
  state.input_status = a->input(h, &state.input, error);
  if (state.active_widget) {
    ImGui::ClearActiveID();
  }
  w = editor_widget(RAYIMGUI_WINDOW_END, 0, "");
  return a->widget(h, &w, &item, error);
}

static int32_t ordered_draw(const rayimgui_api_v1*, uint64_t, void* data,
                            rayimgui_error_v1*) {
  auto& state = *static_cast<Order*>(data);
  if (!state.live || *state.position >= 4) {
    return RAYIMGUI_CALLBACK_ERROR;
  }
  state.output[(*state.position)++] = state.value;
  return RAYIMGUI_OK;
}

static int32_t test_draw(const rayimgui_api_v1* a, uint64_t h, void* data,
                         rayimgui_error_v1* error) {
  auto& s = *static_cast<TestState*>(data);
  ++s.calls;
  if (s.mode == 1) {
    return RAYIMGUI_CALLBACK_ERROR;
  }
  if (s.mode == 2) {
    throw std::runtime_error("deliberate consumer failure");
  }
  if (s.mode == 3) {
    IM_ASSERT(false);
  }
  rayimgui_widget_v1 w = editor_widget(RAYIMGUI_WINDOW_BEGIN, 700, "Test");
  rayimgui_item_v1 item{sizeof(item)};
  auto status = a->widget(h, &w, &item, error);
  if (status) {
    return status;
  }
  if (s.mode == 4) {
    return RAYIMGUI_OK; // Deliberate unmatched Begin.
  }
  w = editor_widget(RAYIMGUI_TEXT, 0, "A bounded native frame");
  status = a->widget(h, &w, &item, error);
  if (status) {
    return status;
  }
  w = editor_widget(RAYIMGUI_WINDOW_END, 0, "");
  status = a->widget(h, &w, &item, error);
  if (status) {
    return status;
  }
  if (a->unregister_callback(h, &s.callback, error) != RAYIMGUI_PHASE) {
    return RAYIMGUI_INTERNAL;
  }
  rayimgui_step_v1 step{sizeof(step)};
  if (a->step(h, &step, error) != RAYIMGUI_PHASE) {
    return RAYIMGUI_INTERNAL;
  }
  rayimgui_event_v1 event{sizeof(event), RAYIMGUI_COMMIT, 42, 7, 1, {3.0, 0, 0, 0}};
  return a->event_push(h, &event, error);
}

struct ColorTest {
  float rgb_height = 0, hdr_height = 0;
  double rgb[3]{.2, .4, .6};
};
static int32_t color_draw(const rayimgui_api_v1* a, uint64_t h, void* data,
                          rayimgui_error_v1* error) {
  auto& state = *static_cast<ColorTest*>(data);
  rayimgui_item_v1 item{sizeof(item)};
  auto w = editor_widget(RAYIMGUI_WINDOW_BEGIN, 900, "Color options");
  w.width = 400;
  w.height = 300;
  auto status = a->widget(h, &w, &item, error);
  if (status) {
    return status;
  }
  for (int i = 0; i < 2; ++i) {
    const float before = ImGui::GetCursorPosY();
    w = editor_widget(RAYIMGUI_COLOR, 901 + i, i ? "Emission" : "Reflectance");
    w.numbers = state.rgb;
    w.count = 3;
    w.fraction = 2.5;
    w.options = i ? 0 : RAYIMGUI_COLOR_RGB;
    status = a->widget(h, &w, &item, error);
    if (status) {
      return status;
    }
    if (w.fraction != 2.5) {
      return RAYIMGUI_INTERNAL;
    }
    (i ? state.hdr_height : state.rgb_height) = ImGui::GetCursorPosY() - before;
  }
  w = editor_widget(RAYIMGUI_WINDOW_END, 0, "");
  return a->widget(h, &w, &item, error);
}
struct WorkspaceTest {
  ImVec2 positions[4], sizes[4], label;
  ImGuiID nodes[4]{};
  unsigned selections = 0;
};
static int32_t workspace_draw(const rayimgui_api_v1* api, uint64_t session, void* data,
                              rayimgui_error_v1* error) {
  auto& state = *static_cast<WorkspaceTest*>(data);
  const uint32_t slots[] = {RAYIMGUI_DOCK_LEFT,
                            RAYIMGUI_DOCK_CENTER,
                            RAYIMGUI_DOCK_RIGHT_TOP,
                            RAYIMGUI_DOCK_RIGHT_BOTTOM};
  for (unsigned i = 0; i < 4; ++i) {
    auto w = editor_widget(RAYIMGUI_WINDOW_BEGIN, 900 + i, "Workspace");
    w.options = slots[i];
    rayimgui_item_v1 item{sizeof(item)};
    int32_t status = api->widget(session, &w, &item, error);
    if (status) {
      return status;
    }
    state.positions[i] = ImGui::GetWindowPos();
    state.sizes[i] = ImGui::GetWindowSize();
    state.nodes[i] = ImGui::GetWindowDockID();
    if (i == 2 && (item.flags & RAYIMGUI_VISIBLE)) {
      w = editor_widget(RAYIMGUI_TREE_BEGIN, 950, "Selectable object");
      w.options = RAYIMGUI_TREE_LEAF | RAYIMGUI_TREE_SELECTED;
      status = api->widget(session, &w, &item, error);
      if (status) {
        return status;
      }
      state.selections += (item.flags & RAYIMGUI_CHANGED) != 0;
      state.label = ImGui::GetItemRectMin();
      state.label.x += 40;
      state.label.y += 8;
      w = editor_widget(RAYIMGUI_TREE_END, 0, "");
      status = api->widget(session, &w, &item, error);
      if (status) {
        return status;
      }
    }
    w = editor_widget(RAYIMGUI_WINDOW_END, 0, "");
    status = api->widget(session, &w, &item, error);
    if (status) {
      return status;
    }
  }
  return RAYIMGUI_OK;
}

int core_tests(char* message, size_t capacity) {
  int checks = 0;
  uint64_t h = 0;
  const auto* a = api();
  char buffer[128]{};
  rayimgui_error_v1 e{sizeof(e), 0, buffer, sizeof(buffer)};
#define CHECK(expr)                                                                    \
  do {                                                                                 \
    ++checks;                                                                          \
    if (!(expr)) {                                                                     \
      std::snprintf(message, capacity, "line %d: %s: %s", __LINE__, #expr, buffer);    \
      throw Failure(RAYIMGUI_INTERNAL, message);                                       \
    }                                                                                  \
  } while (0)
  try {
    CHECK(a->header.abi_major == RAYIMGUI_ABI_MAJOR &&
          a->header.abi_minor == RAYIMGUI_ABI_MINOR);
    CHECK(rayimgui_validate_api_v1(
              a, sizeof(a->header), sizeof(*a), RAYIMGUI_CAP_HEADLESS) == 0);
    rayimgui_api_header_v1 short_table{
        sizeof(short_table), 1, 0, 0, RAYIMGUI_CAP_HEADLESS};
    CHECK(rayimgui_validate_api_v1(&short_table, sizeof(short_table), sizeof(*a), 0) ==
          RAYIMGUI_ABI);
    short_table.struct_size = sizeof(*a);
    short_table.abi_major = 2;
    CHECK(rayimgui_validate_api_v1(&short_table, sizeof(short_table), sizeof(*a), 0) ==
          RAYIMGUI_ABI);
    CHECK(rayimgui_validate_api_v1(nullptr, 0, sizeof(*a), 0) == RAYIMGUI_ABI);
    CHECK(rayimgui_validate_api_v1(a, 4, sizeof(*a), 0) == RAYIMGUI_ABI);
    rayimgui_api_v1 older = *a;
    older.header.abi_minor = 0;
    older.header.struct_size = RAYIMGUI_MEMBER_SIZE(event_poll);
    CHECK(rayimgui_validate_api_v1(
              &older, sizeof(older.header), RAYIMGUI_MEMBER_SIZE(step), 0) == 0);
    CHECK(rayimgui_validate_api_v1(&older,
                                   sizeof(older.header),
                                   RAYIMGUI_MEMBER_SIZE(input),
                                   RAYIMGUI_CAP_INPUT) == RAYIMGUI_ABI);
    CHECK(rayimgui_validate_api_v1(a, sizeof(a->header), sizeof(*a) + 8, 0) ==
          RAYIMGUI_ABI);
    rayimgui_session_desc_v1 desc{
        sizeof(desc), RAYIMGUI_HEADLESS, "Core test", 9, 800, 600};
    desc.struct_size = 4;
    CHECK(a->open(&desc, &h, &e) == RAYIMGUI_INVALID);
    desc.struct_size = sizeof(desc);
    desc.width = 0;
    CHECK(a->open(&desc, &h, &e) == RAYIMGUI_INVALID);
    desc.width = 800;
    inject_failure(1);
    CHECK(a->open(&desc, &h, &e) == RAYIMGUI_MEMORY);
    CHECK(h == 0);
    inject_failure(2);
    CHECK(a->open(&desc, &h, &e) == RAYIMGUI_BACKEND_INIT);
    CHECK(h == 0);
    CHECK(a->open(&desc, &h, &e) == 0);
    uint64_t other = 0;
    CHECK(a->open(&desc, &other, &e) == RAYIMGUI_BUSY);
    rayimgui_step_v1 result{sizeof(result)};
    CHECK(a->step(UINT64_MAX, &result, &e) == RAYIMGUI_STALE);
    rayimgui_widget_v1 w = editor_widget(RAYIMGUI_TEXT, 0, "wrong phase");
    rayimgui_item_v1 item{sizeof(item)};
    CHECK(a->widget(h, &w, &item, &e) == RAYIMGUI_PHASE);
    uint8_t pixels[20] = {255, 0, 0, 255, 0,   255, 0,   255, 0,   0,
                          0,   0, 0, 0,   255, 255, 255, 255, 255, 255};
    rayimgui_image_v1 image{sizeof(image),
                            2,
                            2,
                            RAYIMGUI_TOP_LEFT,
                            RAYIMGUI_RGBA,
                            RAYIMGUI_OPAQUE,
                            RAYIMGUI_DISPLAY_ENCODED,
                            12,
                            sizeof(pixels),
                            1,
                            pixels};
    uint64_t tex = 0;
    CHECK(a->texture_create(h, &image, &tex, &e) == 0);
    CHECK(test_texture(h, tex).pixels[0] == 255 &&
          test_texture(h, tex).pixels[10] == 255);
    image.buffer_length = 19;
    CHECK(a->texture_update(h, tex, &image, &e) == RAYIMGUI_INVALID);
    image.buffer_length = 20;
    image.row_stride = UINT64_MAX;
    CHECK(a->texture_update(h, tex, &image, &e) == RAYIMGUI_INVALID);
    image.row_stride = 12;
    image.width = UINT32_MAX;
    CHECK(a->texture_update(h, tex, &image, &e) == RAYIMGUI_INVALID);
    image.width = 2;
    image.row_stride = 7;
    CHECK(a->texture_update(h, tex, &image, &e) == RAYIMGUI_INVALID);
    image.row_stride = 12;
    image.pixels = nullptr;
    CHECK(a->texture_update(h, tex, &image, &e) == RAYIMGUI_INVALID);
    image.pixels = pixels;
    image.color_space = 99;
    CHECK(a->texture_update(h, tex, &image, &e) == RAYIMGUI_INVALID);
    image.color_space = 1;
    image.origin = RAYIMGUI_BOTTOM_LEFT;
    image.channels = RAYIMGUI_BGRA;
    ++image.version;
    CHECK(a->texture_update(h, tex, &image, &e) == 0);
    CHECK(test_texture(h, tex).pixels[0] == 255 &&
          test_texture(h, tex).pixels[2] == 0 && test_texture(h, tex).pixels[3] == 255);
    inject_failure(1);
    ++image.version;
    CHECK(a->texture_update(h, tex, &image, &e) == RAYIMGUI_MEMORY);
    CHECK(a->texture_update(h, tex, &image, &e) == 0);
    auto stale_tex = tex;
    CHECK(a->texture_destroy(h, &tex, &e) == 0);
    CHECK(tex == 0);
    CHECK(a->texture_destroy(h, &tex, &e) == 0);
    CHECK(a->texture_update(h, stale_tex, &image, &e) == RAYIMGUI_STALE);
    TestState state;
    rayimgui_callback_v1 cb{sizeof(cb), 1, test_draw, &state};
    CHECK(a->register_callback(h, &cb, &state.callback, &e) == 0);
    CHECK(a->step(h, &result, &e) == 0);
    CHECK(state.calls == 1 && result.frame == 1);
    rayimgui_event_v1 event{sizeof(event)};
    CHECK(a->event_poll(h, &event, &e) == 0);
    CHECK(event.application_id == 42 && event.values[0] == 3.0);
    CHECK(a->event_poll(h, &event, &e) == RAYIMGUI_EMPTY);
    auto stale_callback = state.callback;
    CHECK(a->unregister_callback(h, &state.callback, &e) == 0);
    CHECK(state.callback == 0);
    CHECK(a->unregister_callback(h, &state.callback, &e) == 0);
    CHECK(a->unregister_callback(h, &stale_callback, &e) == RAYIMGUI_STALE);
    CHECK(a->step(h, &result, &e) == 0);
    CHECK(state.calls == 1);
    int position = 0, order[4] = {};
    Order first{&position, order, 1}, second{&position, order, 2};
    uint64_t one = 0, two = 0;
    rayimgui_callback_v1 order_cb{sizeof(order_cb), 1, ordered_draw, &first};
    CHECK(a->register_callback(h, &order_cb, &one, &e) == 0);
    order_cb.userdata = &second;
    CHECK(a->register_callback(h, &order_cb, &two, &e) == 0);
    CHECK(a->step(h, &result, &e) == 0);
    CHECK(position == 2 && order[0] == 1 && order[1] == 2);
    CHECK(a->unregister_callback(h, &one, &e) == 0);
    first.live = false;
    CHECK(a->step(h, &result, &e) == 0);
    CHECK(position == 3 && order[2] == 2);
    CHECK(a->unregister_callback(h, &two, &e) == 0);
    second.live = false;
    CHECK(a->step(h, &result, &e) == 0);
    CHECK(position == 3);
    int32_t thread_result = 0;
    std::thread worker([&] {
      thread_result = a->step(h, &result, nullptr);
    });
    worker.join();
    CHECK(thread_result == RAYIMGUI_WRONG_THREAD);
    auto stale_session = h;
    CHECK(a->close(&h, &e) == 0);
    CHECK(h == 0);
    CHECK(a->close(&h, &e) == 0);
    CHECK(a->step(stale_session, &result, &e) == RAYIMGUI_STALE);
    for (int mode = 1; mode <= 4; ++mode) {
      CHECK(a->open(&desc, &h, &e) == 0);
      state = {};
      state.mode = mode;
      CHECK(a->register_callback(h, &cb, &state.callback, &e) == 0);
      CHECK(a->step(h, &result, &e) != 0);
      CHECK(a->step(h, &result, &e) == RAYIMGUI_INTERNAL);
      CHECK(a->close(&h, &e) == 0);
    }
    CHECK(a->open(&desc, &h, &e) == 0);
    inject_failure(3);
    CHECK(a->step(h, &result, &e) == RAYIMGUI_INTERNAL);
    CHECK(a->close(&h, &e) == 0);
    // RGB-only material controls do not add an unrelated intensity field.
    ColorTest colors;
    uint64_t color_callback = 0;
    CHECK(a->open(&desc, &h, &e) == 0);
    rayimgui_callback_v1 color_cb{sizeof(color_cb), 1, color_draw, &colors};
    CHECK(a->register_callback(h, &color_cb, &color_callback, &e) == 0);
    CHECK(a->step(h, &result, &e) == 0);
    CHECK(a->step(h, &result, &e) == 0);
    CHECK(colors.rgb_height > 0 && colors.hdr_height > colors.rgb_height);
    CHECK(std::abs(colors.rgb[0] - .2) < 1e-6 && std::abs(colors.rgb[2] - .6) < 1e-6);
    CHECK(a->close(&h, &e) == 0);
    // Full independent C editor constructs widgets, texture and ImGuizmo.
    for (int ortho = 0; ortho <= 1; ++ortho) {
      desc.width = 1100;
      desc.height = 760;
      CHECK(a->open(&desc, &h, &e) == 0);
      auto client = std::make_unique<editor_client>();
      editor_init(client.get(), a, h);
      client->orthographic = ortho;
      CHECK(editor_upload(client.get(), &e) == 0);
      rayimgui_callback_v1 client_cb{sizeof(client_cb), 1, editor_draw, client.get()};
      CHECK(a->register_callback(h, &client_cb, &client->callback, &e) == 0);
      for (int frame = 0; frame < 3; ++frame) {
        CHECK(a->step(h, &result, &e) == 0);
      }
      auto& v = client->last_viewport;
      float mx = v.x + v.width * 0.5f, my = v.y + v.height * 0.5f;
      ImGui::GetIO().AddMousePosEvent(mx, my);
      CHECK(a->step(h, &result, &e) == 0);
      ImGui::GetIO().AddMouseButtonEvent(0, true);
      CHECK(a->step(h, &result, &e) == 0);
      CHECK(client->last_gizmo_flags & RAYIMGUI_BEGIN);
      ImGui::GetIO().AddMousePosEvent(mx + 25, my);
      CHECK(a->step(h, &result, &e) == 0);
      std::snprintf(buffer,
                    sizeof(buffer),
                    "flags=%u x=%g owns=%u mouse=%g,%g active=%d",
                    client->last_gizmo_flags,
                    client->model[12],
                    client->last_viewport.widget_owns_mouse,
                    ImGui::GetIO().MousePos.x,
                    ImGui::GetIO().MousePos.y,
                    ImGui::IsAnyItemActive());
      CHECK(client->last_gizmo_flags & RAYIMGUI_UPDATE);
      CHECK(client->model[12] > 0);
      ImGui::GetIO().AddMouseButtonEvent(0, false);
      CHECK(a->step(h, &result, &e) == 0);
      CHECK(client->last_gizmo_flags & RAYIMGUI_COMMIT);
      editor_identity(client->model);
      ImGui::GetIO().AddMousePosEvent(mx, my);
      CHECK(a->step(h, &result, &e) == 0);
      ImGui::GetIO().AddMouseButtonEvent(0, true);
      CHECK(a->step(h, &result, &e) == 0);
      ImGui::GetIO().AddMousePosEvent(mx + 30, my);
      CHECK(a->step(h, &result, &e) == 0);
      ImGui::GetIO().AddKeyEvent(ImGuiKey_Escape, true);
      CHECK(a->step(h, &result, &e) == 0);
      CHECK(client->last_gizmo_flags & RAYIMGUI_CANCEL);
      CHECK(client->model[12] == 0);
      ImGui::GetIO().AddKeyEvent(ImGuiKey_Escape, false);
      ImGui::GetIO().AddMouseButtonEvent(0, false);
      CHECK(a->step(h, &result, &e) == 0);
      // Exercise actual scale handles, including a rotated local basis.
      client->operation = 2;
      for (int rotated = 0; rotated <= 1; ++rotated) {
        for (int axis = 0; axis < 3; ++axis) {
          const float cosine = rotated ? 0.8660254f : 1.f, sine = rotated ? 0.5f : 0.f;
          editor_identity(client->model);
          client->model[0] = cosine;
          client->model[1] = sine;
          client->model[4] = -sine;
          client->model[5] = cosine;
          const float dx = axis == 0 ? cosine : axis == 1 ? -sine : 1.f;
          const float dy = axis == 0 ? -sine : axis == 1 ? -cosine : 0.f;
          const float sx = mx + (axis == 2 ? 0.f : 35.f * dx);
          const float sy = my + (axis == 2 ? 0.f : 35.f * dy);
          ImGui::GetIO().AddMousePosEvent(sx, sy);
          CHECK(a->step(h, &result, &e) == 0);
          ImGui::GetIO().AddMouseButtonEvent(0, true);
          CHECK(a->step(h, &result, &e) == 0);
          CHECK(client->last_gizmo_flags & RAYIMGUI_BEGIN);
          ImGui::GetIO().AddMousePosEvent(sx + 25 * dx, sy + 25 * dy);
          CHECK(a->step(h, &result, &e) == 0);
          bool finite = true;
          for (float value : client->model) {
            finite = finite && std::isfinite(value);
          }
          std::snprintf(buffer,
                        sizeof(buffer),
                        "scale axis=%d ortho=%d rotated=%d diagonal=%g,%g,%g flags=%u",
                        axis,
                        ortho,
                        rotated,
                        client->model[0],
                        client->model[5],
                        client->model[10],
                        client->last_gizmo_flags);
          CHECK(finite);
          CHECK(client->last_gizmo_flags & RAYIMGUI_UPDATE);
          for (int column = 0; column < 3; ++column) {
            float length = 0;
            for (int row = 0; row < 3; ++row) {
              length +=
                  client->model[4 * column + row] * client->model[4 * column + row];
            }
            length = std::sqrt(length);
            CHECK((axis == 2 || column == axis) ? length > 1.2f
                                                : std::abs(length - 1.f) < 0.0001f);
          }
          CHECK(client->model[12] == 0 && client->model[13] == 0 &&
                client->model[14] == 0);
          ImGui::GetIO().AddMouseButtonEvent(0, false);
          CHECK(a->step(h, &result, &e) == 0);
          CHECK(client->last_gizmo_flags & RAYIMGUI_COMMIT);
        }
      }
      // These off-handle hits previously selected X and divided by zero.
      for (int side = -1; side <= 1; side += 2) {
        editor_identity(client->model);
        float original[16];
        std::memcpy(original, client->model, sizeof(original));
        const float px = mx + side * 44.75f, py = my + side * 59.75f;
        ImGui::GetIO().AddMousePosEvent(px, py);
        CHECK(a->step(h, &result, &e) == 0);
        ImGui::GetIO().AddMouseButtonEvent(0, true);
        CHECK(a->step(h, &result, &e) == 0);
        CHECK(!(client->last_gizmo_flags & RAYIMGUI_BEGIN));
        ImGui::GetIO().AddMousePosEvent(px + 20, py);
        CHECK(a->step(h, &result, &e) == 0);
        CHECK(std::memcmp(original, client->model, sizeof(original)) == 0);
        ImGui::GetIO().AddMouseButtonEvent(0, false);
        CHECK(a->step(h, &result, &e) == 0);
      }
      // Invalid library output cancels only the drag, without poisoning
      // the authoritative model, draw buffers, session or next drag.
      for (int failure = 4; failure <= 5; ++failure) {
        editor_identity(client->model);
        float original[16];
        std::memcpy(original, client->model, sizeof(original));
        ImGui::GetIO().AddMousePosEvent(mx, my);
        CHECK(a->step(h, &result, &e) == 0);
        ImGui::GetIO().AddMouseButtonEvent(0, true);
        CHECK(a->step(h, &result, &e) == 0);
        CHECK(client->last_gizmo_flags & RAYIMGUI_BEGIN);
        ImGui::GetIO().AddMousePosEvent(mx + 25, my);
        CHECK(a->step(h, &result, &e) == 0);
        CHECK(client->model[0] > 1);
        inject_failure(failure);
        CHECK(a->step(h, &result, &e) == 0);
        CHECK(client->last_gizmo_flags & RAYIMGUI_CANCEL);
        CHECK(!(client->last_gizmo_flags & (RAYIMGUI_ACTIVE | RAYIMGUI_COMMIT)));
        CHECK(std::memcmp(original, client->model, sizeof(original)) == 0);
        CHECK(a->step(h, &result, &e) == 0);
        ImGui::GetIO().AddMouseButtonEvent(0, false);
        CHECK(a->step(h, &result, &e) == 0);
      }
      auto* viewport_window = ImGui::FindWindowByName("Viewport###19");
      CHECK(viewport_window != nullptr);
      ImGui::SetWindowCollapsed("Viewport###19", true);
      CHECK(a->step(h, &result, &e) == 0);
      CHECK(viewport_window->Collapsed);
      CHECK(client->last_viewport.width == 0 && client->last_gizmo_flags == 0);
      const int hidden_indices = viewport_window->DrawList->IdxBuffer.Size;
      for (int selected : {0, 1, 0, 1}) {
        client->selected = selected;
        CHECK(a->step(h, &result, &e) == 0);
        CHECK(viewport_window->DrawList->IdxBuffer.Size == hidden_indices);
        CHECK(client->last_viewport.width == 0 && client->last_gizmo_flags == 0);
      }
      ImGui::SetWindowCollapsed("Viewport###19", false);
      CHECK(a->step(h, &result, &e) == 0);
      CHECK(client->last_viewport.width > 0);
      // Hiding the viewport during a drag must release capture. Reopening
      // with the button still held must not restart the old interaction.
      editor_identity(client->model);
      client->operation = 0;
      mx = client->last_viewport.x + client->last_viewport.width * .5f;
      my = client->last_viewport.y + client->last_viewport.height * .5f;
      ImGui::GetIO().AddMousePosEvent(mx, my);
      CHECK(a->step(h, &result, &e) == 0);
      ImGui::GetIO().AddMouseButtonEvent(0, true);
      CHECK(a->step(h, &result, &e) == 0);
      CHECK(client->last_gizmo_flags & RAYIMGUI_BEGIN);
      ImGui::GetIO().AddMousePosEvent(mx + 25, my);
      CHECK(a->step(h, &result, &e) == 0);
      CHECK(client->last_gizmo_flags & RAYIMGUI_UPDATE);
      float hidden_model[16];
      std::memcpy(hidden_model, client->model, sizeof(hidden_model));
      ImGui::SetWindowCollapsed("Viewport###19", true);
      CHECK(a->step(h, &result, &e) == 0);
      CHECK(!ImGuizmo::IsUsingAny());
      ImGui::SetWindowCollapsed("Viewport###19", false);
      ImGui::GetIO().AddMousePosEvent(mx + 60, my);
      CHECK(a->step(h, &result, &e) == 0);
      CHECK(!(client->last_gizmo_flags &
              (RAYIMGUI_BEGIN | RAYIMGUI_ACTIVE | RAYIMGUI_COMMIT)));
      CHECK(std::memcmp(hidden_model, client->model, sizeof(hidden_model)) == 0);
      ImGui::GetIO().AddMouseButtonEvent(0, false);
      CHECK(a->step(h, &result, &e) == 0);
      editor_identity(client->model);
      CHECK(a->unregister_callback(h, &client->callback, &e) == 0);
      // Column-major translation must move the asymmetric point right.
      int x0, y0, x1, y1;
      float point[4] = {0, 0, 0, 1};
      editor_project(client.get(), point, &x0, &y0);
      client->model[12] = 0.5f;
      editor_project(client.get(), point, &x1, &y1);
      CHECK(x1 > x0 && y1 == y0);
      editor_identity(client->model);
      client->model[0] = 0;
      client->model[1] = 1;
      client->model[4] = -1;
      client->model[5] = 0;
      float right[4] = {1, 0, 0, 1};
      editor_project(client.get(), right, &x1, &y1);
      CHECK(x1 == x0 && y1 < y0);
      CHECK(a->close(&h, &e) == 0);
    }
    CHECK(a->open(&desc, &h, &e) == 0);
    ImageVisibility visibility;
    CHECK(a->texture_create(h, &image, &visibility.texture, &e) == 0);
    rayimgui_callback_v1 visibility_cb{
        sizeof(visibility_cb), 1, visibility_draw, &visibility};
    CHECK(a->register_callback(h, &visibility_cb, &tex, &e) == 0);
    for (int mode : {0, 1, 2, 0}) {
      visibility.collapsed = mode == 1;
      visibility.clipped = mode == 2;
      for (int frame = 0; frame < 2; ++frame) {
        CHECK(a->step(h, &result, &e) == 0);
      }
      CHECK(bool(visibility.window_flags & RAYIMGUI_VISIBLE) == !visibility.collapsed);
      CHECK(bool(visibility.image_flags & RAYIMGUI_VISIBLE) == (mode == 0));
      CHECK((visibility.indices > 0) == (mode == 0));
      CHECK(visibility.overlay_indices == (mode == 0 ? 6 : 0));
      CHECK(bool(visibility.overlay_flags & RAYIMGUI_VISIBLE) == (mode == 0));
      CHECK(!(visibility.overlay_flags & (RAYIMGUI_ACTIVE | RAYIMGUI_CHANGED)));
      CHECK(visibility.overlay_cursor_unchanged);
      CHECK(visibility.overlay_viewport_unchanged);
      CHECK(visibility.overlay_rect_matches == (mode == 0));
      CHECK(visibility.viewport_status == (mode == 0 ? RAYIMGUI_OK : RAYIMGUI_PHASE));
      CHECK(visibility.input_status == (mode == 0 ? RAYIMGUI_OK : RAYIMGUI_PHASE));
    }
    visibility.focus = true;
    CHECK(a->step(h, &result, &e) == 0);
    ImGui::GetIO().AddKeyEvent(ImGuiKey_W, true);
    CHECK(a->step(h, &result, &e) == 0);
    CHECK(visibility.input.keyboard_available);
    CHECK(visibility.input.keys_down & RAYIMGUI_KEY_BIT(RAYIMGUI_KEY_W));
    CHECK(visibility.input.keys_pressed & RAYIMGUI_KEY_BIT(RAYIMGUI_KEY_W));
    CHECK(a->step(h, &result, &e) == 0);
    CHECK(!(visibility.input.keys_pressed & RAYIMGUI_KEY_BIT(RAYIMGUI_KEY_W)));
    visibility.text_input = true;
    CHECK(a->step(h, &result, &e) == 0);
    CHECK(!visibility.input.keyboard_available && !visibility.input.keys_down);
    visibility.text_input = false;
    visibility.active_widget = true;
    CHECK(a->step(h, &result, &e) == 0);
    CHECK(!visibility.input.keyboard_available && !visibility.input.keys_repeated);
    visibility.active_widget = false;
    visibility.focus = false;
    ImGui::FocusWindow(nullptr);
    CHECK(a->step(h, &result, &e) == 0);
    CHECK(!visibility.input.keyboard_available && !visibility.input.keys_down);
    ImGui::GetIO().AddKeyEvent(ImGuiKey_W, false);
    visibility.focus = true;
    CHECK(a->step(h, &result, &e) == 0);
    ImGui::GetIO().AddMousePosEvent(visibility.viewport.x + 40,
                                    visibility.viewport.y + 40);
    CHECK(a->step(h, &result, &e) == 0);
    ImGui::GetIO().AddMouseButtonEvent(1, true);
    CHECK(a->step(h, &result, &e) == 0);
    CHECK(visibility.input.mouse_available &&
          (visibility.input.mouse_clicked & RAYIMGUI_MOUSE_RIGHT));
    ImGui::GetIO().AddMouseButtonEvent(1, false);
    CHECK(a->step(h, &result, &e) == 0);
    CHECK(visibility.input.mouse_released & RAYIMGUI_MOUSE_RIGHT);
    CHECK(a->input(h, &visibility.input, &e) == RAYIMGUI_PHASE);
    CHECK(a->close(&h, &e) == 0);
    CHECK(a->open(&desc, &h, &e) == 0);
    EditorInput editor;
    CHECK(a->texture_create(h, &image, &editor.texture, &e) == 0);
    rayimgui_callback_v1 editor_cb{sizeof(editor_cb), 1, editor_input_draw, &editor};
    tex = 0;
    CHECK(a->register_callback(h, &editor_cb, &tex, &e) == 0);
    for (int frame = 0; frame < 3; ++frame) {
      CHECK(a->step(h, &result, &e) == 0);
    }
    auto click = [&](ImVec2 position) {
      ImGui::GetIO().AddMousePosEvent(position.x, position.y);
      CHECK(a->step(h, &result, &e) == 0);
      ImGui::GetIO().AddMouseButtonEvent(0, true);
      CHECK(a->step(h, &result, &e) == 0);
      ImGui::GetIO().AddMouseButtonEvent(0, false);
      CHECK(a->step(h, &result, &e) == 0);
      CHECK(a->step(h, &result, &e) == 0);
    };
    click(editor.text_at);
    ImGui::GetIO().AddKeyEvent(ImGuiKey_F, true);
    ImGui::GetIO().AddInputCharactersUTF8("af");
    CHECK(a->step(h, &result, &e) == 0);
    CHECK(std::strcmp(editor.text, "af") == 0);
    CHECK(!editor.input.keyboard_available && !editor.input.keys_pressed);
    ImGui::GetIO().AddKeyEvent(ImGuiKey_F, false);
    CHECK(a->step(h, &result, &e) == 0);
    // A real numeric drag, followed by direct keyboard entry in that field.
    ImGui::GetIO().AddMousePosEvent(editor.year_at.x, editor.year_at.y);
    CHECK(a->step(h, &result, &e) == 0);
    ImGui::GetIO().AddMouseButtonEvent(0, true);
    CHECK(a->step(h, &result, &e) == 0);
    ImGui::GetIO().AddMousePosEvent(editor.year_at.x + 50, editor.year_at.y);
    CHECK(a->step(h, &result, &e) == 0);
    ImGui::GetIO().AddMouseButtonEvent(0, false);
    CHECK(a->step(h, &result, &e) == 0);
    CHECK(editor.year > 2026);
    click(editor.year_at); // Second click at the same spot enters text mode.
    ImGui::GetIO().AddInputCharactersUTF8("2030");
    CHECK(a->step(h, &result, &e) == 0);
    ImGui::GetIO().AddKeyEvent(ImGuiKey_Enter, true);
    CHECK(a->step(h, &result, &e) == 0);
    ImGui::GetIO().AddKeyEvent(ImGuiKey_Enter, false);
    CHECK(a->step(h, &result, &e) == 0);
    CHECK(editor.year == 2030);
    click(editor.fast_at);
    CHECK(editor.fast == 1);
    click(ImVec2(350, 300));
    ImGui::GetIO().AddKeyEvent(ImGuiKey_F, true);
    CHECK(a->step(h, &result, &e) == 0);
    CHECK(editor.input.keyboard_available &&
          (editor.input.keys_pressed & RAYIMGUI_KEY_BIT(RAYIMGUI_KEY_F)));
    CHECK(std::strcmp(editor.text, "af") == 0);
    CHECK(a->close(&h, &e) == 0);
    // Exercise the actual arc/circle widgets with mouse and keyboard events.
    CHECK(a->open(&desc, &h, &e) == 0);
    AngleTest angles;
    rayimgui_callback_v1 angle_cb{sizeof(angle_cb), 1, angle_draw, &angles};
    uint64_t angle_id = 0;
    CHECK(a->register_callback(h, &angle_cb, &angle_id, &e) == 0);
    for (int frame = 0; frame < 3; ++frame) {
      CHECK(a->step(h, &result, &e) == 0);
    }
    CHECK(angles.elevation == 45 && angles.azimuth == 90);
    // ImGui rounds mouse coordinates to pixels; allow their angular resolution.
    auto quarter_point = [&](double degrees) {
      const double radians = degrees * 3.14159265358979323846 / 180;
      return ImVec2(angles.quarter_center.x + angles.quarter_radius * std::cos(radians),
                    angles.quarter_center.y -
                        angles.quarter_radius * std::sin(radians));
    };
    auto circle_point = [&](double degrees) {
      const double radians = degrees * 3.14159265358979323846 / 180;
      return ImVec2(angles.circle_center.x + angles.circle_radius * std::sin(radians),
                    angles.circle_center.y - angles.circle_radius * std::cos(radians));
    };
    auto move_mouse = [&](ImVec2 p) {
      ImGui::GetIO().AddMousePosEvent(p.x, p.y);
      CHECK(a->step(h, &result, &e) == 0);
    };
    move_mouse(quarter_point(45));
    ImGui::GetIO().AddMouseButtonEvent(0, true);
    CHECK(a->step(h, &result, &e) == 0);
    move_mouse(quarter_point(70));
    CHECK(std::abs(angles.elevation - 70) < .5);
    CHECK((angles.elevation_flags & (RAYIMGUI_ACTIVE | RAYIMGUI_CHANGED)) ==
          (RAYIMGUI_ACTIVE | RAYIMGUI_CHANGED));
    move_mouse(quarter_point(90));
    CHECK(std::abs(angles.elevation - 90) < .5);
    ImGui::GetIO().AddMouseButtonEvent(0, false);
    CHECK(a->step(h, &result, &e) == 0);
    CHECK((angles.elevation_flags & RAYIMGUI_COMMIT) &&
          !(angles.elevation_flags & RAYIMGUI_ACTIVE));
    move_mouse(circle_point(90));
    ImGui::GetIO().AddMouseButtonEvent(0, true);
    CHECK(a->step(h, &result, &e) == 0);
    for (double degrees : {180., 270., 359., 1.}) {
      move_mouse(circle_point(degrees));
      CHECK(std::abs(angles.azimuth - degrees) < 1);
      CHECK(angles.azimuth_flags & RAYIMGUI_ACTIVE);
    }
    ImGui::GetIO().AddMouseButtonEvent(0, false);
    CHECK(a->step(h, &result, &e) == 0);
    CHECK(angles.azimuth_flags & RAYIMGUI_COMMIT);
    click(angles.number_center);
    ImGui::GetIO().AddInputCharactersUTF8("-15");
    CHECK(a->step(h, &result, &e) == 0);
    CHECK(angles.elevation == -15 && (angles.elevation_flags & RAYIMGUI_ACTIVE));
    ImGui::GetIO().AddKeyEvent(ImGuiKey_Enter, true);
    CHECK(a->step(h, &result, &e) == 0);
    ImGui::GetIO().AddKeyEvent(ImGuiKey_Enter, false);
    CHECK(a->step(h, &result, &e) == 0);
    CHECK(angles.elevation == -15 && !(angles.elevation_flags & RAYIMGUI_ACTIVE));
    angles.disabled = true;
    click(quarter_point(20));
    CHECK(angles.elevation == -15 && !(angles.elevation_flags & RAYIMGUI_CHANGED));
    angles.disabled = false;
    angles.clipped = true;
    CHECK(a->step(h, &result, &e) == 0);
    CHECK(!(angles.elevation_flags & RAYIMGUI_VISIBLE));
    CHECK(a->close(&h, &e) == 0);
    // Verify the docked panel geometry and real tree-label selection input.
    auto workspace_desc = desc;
    workspace_desc.width = 1440;
    workspace_desc.height = 900;
    CHECK(a->open(&workspace_desc, &h, &e) == 0);
    WorkspaceTest workspace;
    rayimgui_callback_v1 workspace_cb{
        sizeof(workspace_cb), 1, workspace_draw, &workspace};
    uint64_t workspace_id = 0;
    CHECK(a->register_callback(h, &workspace_cb, &workspace_id, &e) == 0);
    for (int frame = 0; frame < 4; ++frame) {
      CHECK(a->step(h, &result, &e) == 0);
    }
    for (int i = 0; i < 4; ++i) {
      CHECK(workspace.nodes[i] != 0);
    }
    CHECK(workspace.positions[0].x < workspace.positions[1].x);
    CHECK(workspace.positions[1].x < workspace.positions[2].x);
    CHECK(workspace.positions[2].y < workspace.positions[3].y);
    CHECK(workspace.sizes[1].x > workspace.sizes[0].x);
    click(workspace.label);
    CHECK(workspace.selections == 1);
    CHECK(a->close(&h, &e) == 0);
    return checks;
  } catch (const std::exception& x) {
    if (h) {
      a->close(&h, nullptr);
    }
    if (!message[0]) {
      std::snprintf(message, capacity, "%s", x.what());
    }
    return -1;
  } catch (...) {
    if (h) {
      a->close(&h, nullptr);
    }
    std::snprintf(message, capacity, "Unknown test failure");
    return -1;
  }
#undef CHECK
}
}
