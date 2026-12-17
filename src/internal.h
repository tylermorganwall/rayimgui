#ifndef RAYIMGUI_INTERNAL_H
#define RAYIMGUI_INTERNAL_H
#include "rayimgui/rayimgui_api.h"
#include "build_config.h"
// Keep the vendor diagnostic settings local to Dear ImGui.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#endif
#include "imgui.h"
#include "imgui_internal.h"
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif
#include <chrono>
#include <memory>
#include <string>
#include <vector>
#include <deque>
#include <map>
#include <thread>
#include <stdexcept>

namespace rayimgui {
struct Failure : std::exception {
  int32_t code;
  const char* message;
  Failure(int32_t code_, const char* message_) : code(code_), message(message_) {
  }
  const char* what() const noexcept override {
    return message;
  }
};
inline void require(bool condition, int32_t code, const char* message) {
  if (!condition) {
    throw Failure(code, message);
  }
}

// Own the normalized CPU pixels and the backend texture identifier together.
struct Texture {
  uint32_t width = 0, height = 0;
  uint64_t version = 0;
  std::vector<uint8_t> pixels;
  unsigned int gpu = 0;
};
// Backend implementations borrow the host graphics context for each operation.
// leave() and shutdown() must remain safe during failure cleanup.
struct Backend {
  virtual ~Backend() = default;
  virtual void open(const std::string&, uint32_t, uint32_t, bool) = 0;
  virtual void begin() = 0;
  virtual void present() = 0;
  virtual void leave() noexcept = 0;
  virtual bool closing() const = 0;
  virtual bool focused() const = 0;
  virtual void upload(Texture&, bool) = 0;
  virtual void destroy(Texture&) noexcept = 0;
  virtual void shutdown() noexcept = 0;
};
std::unique_ptr<Backend> none_backend();
#if RAYIMGUI_NATIVE
std::unique_ptr<Backend> glfw_backend();
#endif
// The descriptor is copied, but its userdata remains owned by the consumer.
struct Callback {
  uint64_t id;
  rayimgui_callback_v1 desc;
};
struct Scope {
  uint32_t kind;
  bool active;
};
struct FilePickerEntry {
  std::string name;
  bool directory = false;
};
struct FilePickerState {
  std::string directory, selected, error;
  char location[4096]{};
  bool show_hidden = false;
  std::vector<FilePickerEntry> entries;
};
// One execution-thread session owns all provider resources. A poisoned frame
// may be closed, but cannot dispatch more callbacks or accept further edits.
struct Session {
  uint64_t id = 0, frame = 0;
  bool dispatch = false, close_requested = false, poisoned = false, headless = false;
  ImGuiContext* context = nullptr;
  std::unique_ptr<Backend> backend;
  std::vector<Callback> callbacks;
  std::vector<Scope> scopes;
  std::map<uint64_t, Texture> textures;
  std::deque<rayimgui_event_v1> events;
  rayimgui_viewport_v1 viewport{};
  ImGuiID viewport_window = 0;
  // Transient input ownership, refreshed by the last viewport input query.
  bool viewport_input_queried = false, viewport_keyboard_available = false;
  ImGuiID dockspace = 0, dock_slots[5]{};
  bool dock_layout_ready = false;
  bool history_shortcuts = false;
  bool escape_closes = false;
  FilePickerState file_picker;
  bool has_viewport = false, gizmo_active = false, gizmo_drawn = false;
  uint64_t gizmo_id = 0;
  // Keep a value snapshot for cancellation, never a borrowed model pointer.
  float gizmo_start[16]{};
  std::chrono::steady_clock::time_point previous;
};
void initialize();
void teardown() noexcept;
const rayimgui_api_v1* api();
int32_t error(rayimgui_error_v1*, int32_t, const char*) noexcept;
// Private developer fault injection, deliberately absent from the public ABI.
void inject_failure(int32_t point);
bool take_failure(int32_t point);
void fault(int32_t point);
int core_tests(char*, size_t);
const Texture& test_texture(uint64_t session, uint64_t texture);
struct Demo;
Demo* demo_create();
void demo_destroy(Demo*) noexcept;
int32_t demo_prepare(Demo*, rayimgui_session_handle, rayimgui_error_v1*);
int32_t demo_update(Demo*, rayimgui_error_v1*);
}
#endif
