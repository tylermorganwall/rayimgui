#ifndef RIMGUI_INTERNAL_H
#define RIMGUI_INTERNAL_H
#include "rimgui/rimgui_api.h"
#include "build_config.h"
#include "imgui.h"
#include <chrono>
#include <memory>
#include <string>
#include <vector>
#include <deque>
#include <map>
#include <thread>
#include <stdexcept>

namespace rimgui {
struct Failure : std::exception {
    int32_t code;
    const char *message;
    Failure(int32_t code_, const char *message_) : code(code_), message(message_) {}
    const char *what() const noexcept override { return message; }
};
inline void require(bool condition, int32_t code, const char *message) {
    if (!condition) throw Failure(code, message);
}
struct Texture {
    uint32_t width = 0, height = 0;
    uint64_t version = 0;
    std::vector<uint8_t> pixels;
    unsigned int gpu = 0;
};
struct Backend {
    virtual ~Backend() = default;
    virtual void open(const std::string &, uint32_t, uint32_t, bool) = 0;
    virtual void begin() = 0;
    virtual void present() = 0;
    virtual void leave() noexcept = 0;
    virtual bool closing() const = 0;
    virtual bool focused() const = 0;
    virtual void upload(Texture &, bool) = 0;
    virtual void destroy(Texture &) noexcept = 0;
    virtual void shutdown() noexcept = 0;
};
std::unique_ptr<Backend> none_backend();
#if RIMGUI_NATIVE
std::unique_ptr<Backend> glfw_backend();
#endif
struct Callback { uint64_t id; rimgui_callback_v1 desc; };
struct Scope { uint32_t kind; bool active; };
struct Session {
    uint64_t id = 0, frame = 0;
    bool dispatch = false, close_requested = false, poisoned = false, headless = false;
    ImGuiContext *context = nullptr;
    std::unique_ptr<Backend> backend;
    std::vector<Callback> callbacks;
    std::vector<Scope> scopes;
    std::map<uint64_t, Texture> textures;
    std::deque<rimgui_event_v1> events;
    rimgui_viewport_v1 viewport{};
    bool has_viewport = false, gizmo_active = false, gizmo_drawn = false;
    uint64_t gizmo_id = 0;
    float gizmo_start[16]{};
    std::chrono::steady_clock::time_point previous;
};
void initialize();
void teardown() noexcept;
const rimgui_api_v1 *api();
int32_t error(rimgui_error_v1 *, int32_t, const char *) noexcept;
// Private developer fault injection, deliberately absent from the public ABI.
void inject_failure(int32_t point);
bool take_failure(int32_t point);
void fault(int32_t point);
int core_tests(char *, size_t);
const Texture &test_texture(uint64_t session, uint64_t texture);
struct Demo;
Demo *demo_create();
void demo_destroy(Demo *) noexcept;
int32_t demo_prepare(Demo *, rimgui_session_handle, rimgui_error_v1 *);
int32_t demo_update(Demo *, rimgui_error_v1 *);
}
#endif
