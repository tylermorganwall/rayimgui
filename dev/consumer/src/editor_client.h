/* Copyright (c) 2026 Tyler Morgan-Wall. MIT; rayimgui/LICENSE.protocol.
 * Reusable C-only demonstration client. Owns all editor state and pixels.
 * No R, ImGui, GLFW, C++ or provider link dependency.
 */
#ifndef RAYIMGUI_EDITOR_CLIENT_H
#define RAYIMGUI_EDITOR_CLIENT_H
#include "rayimgui/rayimgui_api.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

typedef struct editor_client {
  const rayimgui_api_v1* api;
  rayimgui_session_handle session;
  rayimgui_callback_handle callback;
  rayimgui_texture_handle texture;
  int32_t operation, mode, orthographic, paused, samples, selected, disabled;
  double roughness, color[3], intensity, exposure, sun[2], position[3];
  char path[256];
  float model[16], view[16], projection[16];
  uint8_t pixels[320 * 240 * 4];
  uint64_t version;
  uint64_t image_hash;
  uint32_t last_gizmo_flags;
  rayimgui_viewport_v1 last_viewport;
} editor_client;

static void editor_identity(float* m) {
  int i;
  for (i = 0; i < 16; ++i) {
    m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
  }
}
// Bound rasterization work so extreme transforms cannot stall a GUI frame.
static void editor_line(editor_client* c, int x0, int y0, int x1, int y1, uint8_t red,
                        uint8_t green, uint8_t blue) {
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0),
      sy = y0 < y1 ? 1 : -1, err = dx + dy, i;
  for (i = 0; i < 2048; ++i) {
    if (x0 >= 0 && x0 < 320 && y0 >= 0 && y0 < 240) {
      int p = 4 * (y0 * 320 + x0);
      c->pixels[p] = red;
      c->pixels[p + 1] = green;
      c->pixels[p + 2] = blue;
    }
    if (x0 == x1 && y0 == y1) {
      break;
    }
    {
      int e = 2 * err;
      if (e >= dy) {
        err += dy;
        x0 += sx;
      }
      if (e <= dx) {
        err += dx;
        y0 += sy;
      }
    }
  }
}
// Apply column-major model, view, and projection matrices before converting
// clipped coordinates to image pixels.
static void editor_project(editor_client* c, const float* v, int* x, int* y) {
  float world[4] = {0}, view[4] = {0}, clip[4] = {0};
  int row, col;
  for (row = 0; row < 4; ++row) {
    for (col = 0; col < 4; ++col) {
      world[row] += c->model[col * 4 + row] * v[col];
    }
  }
  for (row = 0; row < 4; ++row) {
    for (col = 0; col < 4; ++col) {
      view[row] += c->view[col * 4 + row] * world[col];
    }
  }
  for (row = 0; row < 4; ++row) {
    for (col = 0; col < 4; ++col) {
      clip[row] += c->projection[col * 4 + row] * view[col];
    }
  }
  if (fabsf(clip[3]) < 0.001f) {
    *x = *y = -100;
    return;
  }
  *x = (int)(160 + 160 * fmaxf(-4, fminf(4, clip[0] / clip[3])));
  *y = (int)(120 - 120 * fmaxf(-4, fminf(4, clip[1] / clip[3])));
}
// Hash visible state to avoid regenerating and uploading an unchanged preview.
static int32_t editor_upload(editor_client* c, rayimgui_error_v1* error) {
  /* An asymmetric test object, drawn by the consumer with its full matrix. */
  static const float vertices[5][4] = {{-0.8f, -0.4f, 0, 1},
                                       {0.9f, -0.4f, 0, 1},
                                       {0.9f, 0.3f, 0, 1},
                                       {-0.3f, 0.9f, 0, 1},
                                       {-0.8f, 0.3f, 0, 1}};
  int i, x, y;
  uint64_t hash = UINT64_C(1469598103934665603);
  const unsigned char* bytes = (const unsigned char*)c->model;
  size_t k;
  for (k = 0; k < sizeof(c->model); ++k) {
    hash = (hash ^ bytes[k]) * UINT64_C(1099511628211);
  }
  bytes = (const unsigned char*)c->color;
  for (k = 0; k < sizeof(c->color); ++k) {
    hash = (hash ^ bytes[k]) * UINT64_C(1099511628211);
  }
  hash = (hash ^ (uint64_t)c->orthographic) * UINT64_C(1099511628211);
  if (c->texture && hash == c->image_hash) {
    return RAYIMGUI_OK;
  }
  editor_identity(c->projection);
  if (c->orthographic) {
    c->projection[0] = 0.5f;
    c->projection[5] = 2.0f / 3.0f;
    c->projection[10] = -2.0f / 99.9f;
    c->projection[14] = -100.1f / 99.9f;
  } else {
    memset(c->projection, 0, sizeof(c->projection));
    c->projection[0] = 1.2990381f;
    c->projection[5] = 1.7320508f;
    c->projection[10] = -100.1f / 99.9f;
    c->projection[11] = -1;
    c->projection[14] = -20.0f / 99.9f;
  }
  for (y = 0; y < 240; ++y) {
    for (x = 0; x < 320; ++x) {
      int p = 4 * (y * 320 + x), shade = ((x / 20 + y / 20) % 2) ? 27 : 34;
      c->pixels[p] = (uint8_t)shade;
      c->pixels[p + 1] = (uint8_t)(shade + 4);
      c->pixels[p + 2] = (uint8_t)(shade + 9);
      c->pixels[p + 3] = 255;
    }
  }
  for (i = 0; i < 5; ++i) {
    int x0, y0, x1, y1;
    editor_project(c, vertices[i], &x0, &y0);
    editor_project(c, vertices[(i + 1) % 5], &x1, &y1);
    editor_line(c,
                x0,
                y0,
                x1,
                y1,
                (uint8_t)(c->color[0] * 255),
                (uint8_t)(c->color[1] * 255),
                (uint8_t)(c->color[2] * 255));
  }
  {
    int x0, y0, x1, y1;
    editor_project(c, vertices[0], &x0, &y0);
    editor_project(c, vertices[3], &x1, &y1);
    editor_line(c, x0, y0, x1, y1, 255, 170, 60);
  }
  {
    rayimgui_image_v1 image;
    memset(&image, 0, sizeof(image));
    image.struct_size = sizeof(image);
    image.width = 320;
    image.height = 240;
    image.origin = RAYIMGUI_TOP_LEFT;
    image.channels = RAYIMGUI_RGBA;
    image.alpha = RAYIMGUI_OPAQUE;
    image.color_space = RAYIMGUI_DISPLAY_ENCODED;
    image.row_stride = 320 * 4;
    image.buffer_length = sizeof(c->pixels);
    image.version = ++c->version;
    image.pixels = c->pixels;
    int32_t status =
        c->texture ? c->api->texture_update(c->session, c->texture, &image, error)
                   : c->api->texture_create(c->session, &image, &c->texture, error);
    if (status == RAYIMGUI_OK) {
      c->image_hash = hash;
    }
    return status;
  }
}

static rayimgui_widget_v1 editor_widget(uint32_t kind, uint64_t id, const char* label) {
  rayimgui_widget_v1 w;
  memset(&w, 0, sizeof(w));
  w.struct_size = sizeof(w);
  w.kind = kind;
  w.id = id;
  w.label = label;
  w.label_length = (uint32_t)strlen(label);
  w.speed = 0.01;
  return w;
}
// This callback uses only the C protocol and caller-owned state. Rendering and
// texture uploads happen after the provider returns to the idle phase.
static int32_t editor_draw(const rayimgui_api_v1* api, rayimgui_session_handle session,
                           void* userdata, rayimgui_error_v1* error) {
  editor_client* c = (editor_client*)userdata;
  rayimgui_widget_v1 w;
  rayimgui_item_v1 item = {sizeof(item), 0};
  rayimgui_viewport_v1 viewport;
  int32_t status;
  uint32_t flags;
  static const char* operations[] = {"Translate", "Rotate", "Scale"};
  static const uint32_t lengths[] = {9, 6, 5};
#define DRAW()                                                                         \
  do {                                                                                 \
    status = api->widget(session, &w, &item, error);                                   \
    if (status)                                                                        \
      return status;                                                                   \
  } while (0)
#define SIMPLE(kind, id, label)                                                        \
  do {                                                                                 \
    w = editor_widget(kind, id, label);                                                \
    DRAW();                                                                            \
  } while (0)
  c->last_gizmo_flags = 0;
  memset(&c->last_viewport, 0, sizeof(c->last_viewport));
  c->last_viewport.struct_size = sizeof(c->last_viewport);
  w = editor_widget(RAYIMGUI_WINDOW_BEGIN, 1, "Scene and render");
  w.width = 340;
  w.height = 690;
  w.options = RAYIMGUI_WINDOW_MENU_BAR | RAYIMGUI_WINDOW_POSITION;
  w.x = 12;
  w.y = 12;
  DRAW();
  if (item.flags & RAYIMGUI_VISIBLE) {
    SIMPLE(RAYIMGUI_MENU_BAR_BEGIN, 2, "");
    if (item.flags & RAYIMGUI_VISIBLE) {
      SIMPLE(RAYIMGUI_MENU_BEGIN, 3, "Editor");
      if (item.flags & RAYIMGUI_VISIBLE) {
        SIMPLE(RAYIMGUI_MENU_ITEM, 4, "Close");
        if (item.flags & RAYIMGUI_CHANGED) {
          api->request_close(session, error);
        }
      }
      SIMPLE(RAYIMGUI_MENU_END, 0, "");
    }
    SIMPLE(RAYIMGUI_MENU_BAR_END, 0, "");
    SIMPLE(RAYIMGUI_TEXT, 0, "Native CPU image and transform editor");
    SIMPLE(RAYIMGUI_TREE_BEGIN, 5, "Scene");
    if (item.flags & RAYIMGUI_VISIBLE) {
      SIMPLE(RAYIMGUI_TEXT, 0, "Asymmetric five-sided test object");
      w = editor_widget(RAYIMGUI_CHECKBOX, 6, "Selected");
      w.integers = &c->selected;
      w.count = 1;
      DRAW();
    }
    SIMPLE(RAYIMGUI_TREE_END, 0, "");
    w = editor_widget(RAYIMGUI_COMBO, 7, "Gizmo");
    w.integers = &c->operation;
    w.count = 1;
    w.choices = operations;
    w.choice_lengths = lengths;
    w.choice_count = 3;
    DRAW();
    w = editor_widget(RAYIMGUI_CHECKBOX, 8, "World space");
    w.integers = &c->mode;
    w.count = 1;
    DRAW();
    w = editor_widget(RAYIMGUI_CHECKBOX, 9, "Orthographic camera");
    w.integers = &c->orthographic;
    w.count = 1;
    DRAW();
    SIMPLE(RAYIMGUI_SEPARATOR, 0, "");
    SIMPLE(RAYIMGUI_TEXT, 0, "Material");
    w = editor_widget(RAYIMGUI_COLOR, 10, "Base color");
    w.numbers = c->color;
    w.count = 3;
    w.fraction = c->intensity;
    DRAW();
    c->intensity = w.fraction;
    w = editor_widget(RAYIMGUI_DOUBLE, 11, "Roughness");
    w.numbers = &c->roughness;
    w.count = 1;
    w.minimum = 0;
    w.maximum = 1;
    DRAW();
    SIMPLE(RAYIMGUI_SEPARATOR, 0, "");
    SIMPLE(RAYIMGUI_TEXT, 0, "Environment (consumer-owned state)");
    w = editor_widget(RAYIMGUI_DOUBLE, 12, "Sun elevation / azimuth");
    w.numbers = c->sun;
    w.count = 2;
    w.speed = 0.1;
    DRAW();
    flags = item.flags;
    if (flags & (RAYIMGUI_BEGIN | RAYIMGUI_UPDATE | RAYIMGUI_COMMIT)) {
      rayimgui_event_v1 event;
      memset(&event, 0, sizeof(event));
      event.struct_size = sizeof(event);
      event.phase = (flags & RAYIMGUI_COMMIT)  ? RAYIMGUI_COMMIT
                    : (flags & RAYIMGUI_BEGIN) ? RAYIMGUI_BEGIN
                                             : RAYIMGUI_UPDATE;
      event.application_id = 12;
      event.command = 1;
      event.count = 2;
      event.values[0] = c->sun[0];
      event.values[1] = c->sun[1];
      status = api->event_push(session, &event, error);
      if (status) {
        return status;
      }
    }
    w = editor_widget(RAYIMGUI_INPUT_TEXT, 13, "Environment path");
    w.text = c->path;
    w.text_capacity = sizeof(c->path);
    DRAW();
    SIMPLE(RAYIMGUI_TOOLTIP, 0, "Editing a path does not launch a shell or load a file.");
    w = editor_widget(RAYIMGUI_DOUBLE, 14, "Exposure");
    w.numbers = &c->exposure;
    w.count = 1;
    w.speed = 0.05;
    DRAW();
    w = editor_widget(RAYIMGUI_INT, 15, "Samples");
    w.integers = &c->samples;
    w.count = 1;
    w.minimum = 1;
    w.maximum = 4096;
    w.speed = 1;
    DRAW();
    w = editor_widget(RAYIMGUI_CHECKBOX, 16, "Pause");
    w.integers = &c->paused;
    w.count = 1;
    DRAW();
    w = editor_widget(RAYIMGUI_PROGRESS, 17, "Editor ready");
    w.fraction = 1;
    w.width = 240;
    w.height = 18;
    DRAW();
    SIMPLE(RAYIMGUI_BUTTON, 18, "Reset transform");
    if (item.flags & RAYIMGUI_CHANGED) {
      editor_identity(c->model);
    }
  }
  SIMPLE(RAYIMGUI_WINDOW_END, 0, "");
  w = editor_widget(RAYIMGUI_WINDOW_BEGIN, 19, "Viewport");
  w.width = 720;
  w.height = 620;
  w.options = RAYIMGUI_WINDOW_POSITION;
  w.x = 365;
  w.y = 12;
  DRAW();
  if (item.flags & RAYIMGUI_VISIBLE) {
    SIMPLE(RAYIMGUI_TEXT,
           0,
           "Drag axes or rings. Escape cancels. Matrix stays authoritative.");
    w = editor_widget(RAYIMGUI_IMAGE, 20, "");
    w.texture = c->texture;
    w.height = 480;
    DRAW();
    if (item.flags & RAYIMGUI_VISIBLE) {
      memset(&viewport, 0, sizeof(viewport));
      viewport.struct_size = sizeof(viewport);
      status = api->viewport(session, &viewport, error);
      if (status) {
        return status;
      }
      if (c->selected) {
        rayimgui_gizmo_v1 gizmo;
        memset(&gizmo, 0, sizeof(gizmo));
        gizmo.struct_size = sizeof(gizmo);
        gizmo.operation = (uint32_t)c->operation + 1;
        gizmo.mode = c->mode ? RAYIMGUI_WORLD : RAYIMGUI_LOCAL;
        gizmo.projection = c->orthographic ? RAYIMGUI_ORTHOGRAPHIC : RAYIMGUI_PERSPECTIVE;
        gizmo.id = 100;
        gizmo.view = c->view;
        gizmo.projection_matrix = c->projection;
        gizmo.model = c->model;
        gizmo.viewport = &viewport;
        status = api->gizmo(session, &gizmo, &item, error);
        if (status) {
          return status;
        }
        c->last_gizmo_flags = item.flags;
      }
      c->last_viewport.struct_size = sizeof(c->last_viewport);
      status = api->viewport(session, &c->last_viewport, error);
      if (status) {
        return status;
      }
    }
  }
  SIMPLE(RAYIMGUI_WINDOW_END, 0, "");
#undef DRAW
#undef SIMPLE
  return RAYIMGUI_OK;
}

static void editor_init(editor_client* c, const rayimgui_api_v1* api,
                        rayimgui_session_handle session) {
  memset(c, 0, sizeof(*c));
  c->api = api;
  c->session = session;
  c->color[0] = 0.3;
  c->color[1] = 0.8;
  c->color[2] = 1;
  c->intensity = 1;
  c->roughness = 0.4;
  c->samples = 64;
  c->selected = 1;
  c->sun[0] = 30;
  c->sun[1] = 180;
  editor_identity(c->model);
  editor_identity(c->view);
  c->view[14] = -3;
}
#endif
