#include "internal.h"
#include "glfw_runtime.h"
#include "glfw_clipboard.h"
#include "backends/imgui_impl_opengl3.h"
#include "renderer_diagnostics.h"
#ifdef __APPLE__
// This backend deliberately targets Apple's OpenGL 3.2 core profile.
#ifndef GL_SILENCE_DEPRECATION
#define GL_SILENCE_DEPRECATION
#endif
#include <OpenGL/gl3.h>
#include <pthread.h>
extern "C" int rayimgui_cocoa_prepare(void);
extern "C" void rayimgui_cocoa_restore(void);
#else
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include <GL/gl.h>
#endif
#ifndef GL_FRAMEBUFFER_SRGB
#define GL_FRAMEBUFFER_SRGB 0x8DB9
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#ifndef GL_UNPACK_ROW_LENGTH
#define GL_UNPACK_ROW_LENGTH 0x0CF2
#endif
#include <array>
#include <cstdio>
#include <algorithm>
#include <cstring>
#include <cstdarg>

static thread_local char renderer_message[1024];
rayimgui_gl_proc rayimgui_gl_get_proc(const char* name) noexcept {
  return rayimgui::glfw->glfwGetProcAddress(name);
}

void rayimgui_renderer_diagnostic(const char* format, ...) noexcept {
  va_list args;
  va_start(args, format);
  std::vsnprintf(renderer_message, sizeof(renderer_message), format, args);
  va_end(args);
}

namespace rayimgui {
// OS callbacks only append bounded POD records. ImGui and allocations run after
// glfwPollEvents returns. Overflow is deferred as a provider error.
struct Input {
  int type, a, b;
  double x, y;
};
class Glfw final : public Backend {
  GLFWwindow *window = nullptr, *previous = nullptr;
  bool initialized = false, renderer = false, context_entered = false;
  std::array<Input, 2048> inputs{};
  size_t count = 0;
  bool overflow = false;
  static Glfw* self(GLFWwindow* w) noexcept {
    return static_cast<Glfw*>(glfw->glfwGetWindowUserPointer(w));
  }
  void push(Input input) noexcept {
    if (count < inputs.size()) {
      inputs[count++] = input;
    } else {
      overflow = true;
    }
  }
  static void key(GLFWwindow* w, int key, int, int action, int mods) noexcept {
    self(w)->push({1, key, action, static_cast<double>(mods), 0});
  }
  static void character(GLFWwindow* w, unsigned int c) noexcept {
    self(w)->push({2, static_cast<int>(c), 0, 0, 0});
  }
  static void button(GLFWwindow* w, int button, int action, int) noexcept {
    self(w)->push({3, button, action, 0, 0});
  }
  static void scroll(GLFWwindow* w, double x, double y) noexcept {
    self(w)->push({4, 0, 0, x, y});
  }
  static void focus(GLFWwindow* w, int focused) noexcept {
    self(w)->push({5, focused, 0, 0, 0});
  }
  static void cursor(GLFWwindow* w, double x, double y) noexcept {
    self(w)->push({6, 0, 0, x, y});
  }
  static void enter(GLFWwindow* w, int entered) noexcept {
    self(w)->push({7, entered, 0, 0, 0});
  }
  static ImGuiKey imgui_key(int k) {
    if (k >= GLFW_KEY_A && k <= GLFW_KEY_Z) {
      return static_cast<ImGuiKey>(ImGuiKey_A + k - GLFW_KEY_A);
    }
    if (k >= GLFW_KEY_0 && k <= GLFW_KEY_9) {
      return static_cast<ImGuiKey>(ImGuiKey_0 + k - GLFW_KEY_0);
    }
    if (k >= GLFW_KEY_F1 && k <= GLFW_KEY_F12) {
      return static_cast<ImGuiKey>(ImGuiKey_F1 + k - GLFW_KEY_F1);
    }
    if (k >= GLFW_KEY_KP_0 && k <= GLFW_KEY_KP_9) {
      return static_cast<ImGuiKey>(ImGuiKey_Keypad0 + k - GLFW_KEY_KP_0);
    }
    switch (k) {
    case GLFW_KEY_TAB:
      return ImGuiKey_Tab;
    case GLFW_KEY_LEFT:
      return ImGuiKey_LeftArrow;
    case GLFW_KEY_RIGHT:
      return ImGuiKey_RightArrow;
    case GLFW_KEY_UP:
      return ImGuiKey_UpArrow;
    case GLFW_KEY_DOWN:
      return ImGuiKey_DownArrow;
    case GLFW_KEY_PAGE_UP:
      return ImGuiKey_PageUp;
    case GLFW_KEY_PAGE_DOWN:
      return ImGuiKey_PageDown;
    case GLFW_KEY_HOME:
      return ImGuiKey_Home;
    case GLFW_KEY_END:
      return ImGuiKey_End;
    case GLFW_KEY_INSERT:
      return ImGuiKey_Insert;
    case GLFW_KEY_DELETE:
      return ImGuiKey_Delete;
    case GLFW_KEY_BACKSPACE:
      return ImGuiKey_Backspace;
    case GLFW_KEY_SPACE:
      return ImGuiKey_Space;
    case GLFW_KEY_ENTER:
      return ImGuiKey_Enter;
    case GLFW_KEY_ESCAPE:
      return ImGuiKey_Escape;
    case GLFW_KEY_LEFT_CONTROL:
      return ImGuiKey_LeftCtrl;
    case GLFW_KEY_RIGHT_CONTROL:
      return ImGuiKey_RightCtrl;
    case GLFW_KEY_LEFT_SHIFT:
      return ImGuiKey_LeftShift;
    case GLFW_KEY_RIGHT_SHIFT:
      return ImGuiKey_RightShift;
    case GLFW_KEY_LEFT_ALT:
      return ImGuiKey_LeftAlt;
    case GLFW_KEY_RIGHT_ALT:
      return ImGuiKey_RightAlt;
    case GLFW_KEY_LEFT_SUPER:
      return ImGuiKey_LeftSuper;
    case GLFW_KEY_RIGHT_SUPER:
      return ImGuiKey_RightSuper;
    case GLFW_KEY_APOSTROPHE:
      return ImGuiKey_Apostrophe;
    case GLFW_KEY_COMMA:
      return ImGuiKey_Comma;
    case GLFW_KEY_MINUS:
      return ImGuiKey_Minus;
    case GLFW_KEY_PERIOD:
      return ImGuiKey_Period;
    case GLFW_KEY_SLASH:
      return ImGuiKey_Slash;
    case GLFW_KEY_SEMICOLON:
      return ImGuiKey_Semicolon;
    case GLFW_KEY_EQUAL:
      return ImGuiKey_Equal;
    case GLFW_KEY_LEFT_BRACKET:
      return ImGuiKey_LeftBracket;
    case GLFW_KEY_RIGHT_BRACKET:
      return ImGuiKey_RightBracket;
    case GLFW_KEY_BACKSLASH:
      return ImGuiKey_Backslash;
    case GLFW_KEY_GRAVE_ACCENT:
      return ImGuiKey_GraveAccent;
    case GLFW_KEY_KP_ENTER:
      return ImGuiKey_KeypadEnter;
    case GLFW_KEY_KP_DECIMAL:
      return ImGuiKey_KeypadDecimal;
    case GLFW_KEY_KP_ADD:
      return ImGuiKey_KeypadAdd;
    case GLFW_KEY_KP_SUBTRACT:
      return ImGuiKey_KeypadSubtract;
    case GLFW_KEY_KP_MULTIPLY:
      return ImGuiKey_KeypadMultiply;
    case GLFW_KEY_KP_DIVIDE:
      return ImGuiKey_KeypadDivide;
    default:
      return ImGuiKey_None;
    }
  }
  void enter_context() {
    if (!context_entered) {
      previous = glfw->glfwGetCurrentContext();
      glfw->glfwMakeContextCurrent(window);
      context_entered = true;
    }
  }
  struct Context {
    Glfw& b;
    bool was_entered;
    explicit Context(Glfw& backend) : b(backend), was_entered(b.context_entered) {
      b.enter_context();
    }
    ~Context() {
      if (!was_entered) {
        b.leave();
      }
    }
  };

public:
  ~Glfw() override {
    shutdown();
  }
  void open(const std::string& title, uint32_t width, uint32_t height,
            bool hidden) override {
#ifdef __APPLE__
    require(pthread_main_np() != 0,
            RAYIMGUI_WRONG_THREAD,
            "Cocoa requires R to execute on the process main thread");
    const int platform = GLFW_PLATFORM_COCOA;
#elif defined(_WIN32)
    const int platform = GLFW_PLATFORM_WIN32;
#else
    const int platform = GLFW_PLATFORM_X11;
#endif
    require(glfw->acquire(platform) == GLFW_TRUE,
            RAYIMGUI_BACKEND_INIT,
            "GLFW could not initialize the native display");
    initialized = true;
#ifdef __APPLE__
    if (!hidden) {
      require(rayimgui_cocoa_prepare(),
              RAYIMGUI_BACKEND_INIT,
              "Cocoa could not enable native window activation");
    }
#endif
    glfw->glfwDefaultWindowHints();
    glfw->glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfw->glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfw->glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfw->glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    glfw->glfwWindowHint(GLFW_VISIBLE, hidden ? GLFW_FALSE : GLFW_TRUE);
    glfw->glfwWindowHint(GLFW_FOCUS_ON_SHOW, GLFW_FALSE);
    window = glfw->glfwCreateWindow(static_cast<int>(width),
                              static_cast<int>(height),
                              title.c_str(),
                              nullptr,
                              nullptr);
    glfw->glfwDefaultWindowHints();
    require(window, RAYIMGUI_BACKEND_INIT, "GLFW could not create an OpenGL 3.2 window");
    enter_context();
    // Host controls pacing; swap cannot block indefinitely on display sync.
    glfw->glfwSwapInterval(0);
    renderer =
        ImGui_ImplOpenGL3_Init(take_failure(4) ? "#version 999" : "#version 150");
    require(renderer,
            RAYIMGUI_BACKEND_INIT,
            "Dear ImGui OpenGL3 renderer initialization failed");
    renderer_message[0] = 0;
    require(ImGui_ImplOpenGL3_CreateDeviceObjects(),
            RAYIMGUI_BACKEND_INIT,
            renderer_message[0] ? renderer_message
                                : "OpenGL3 device object creation failed");
    glfw->glfwSetWindowUserPointer(window, this);
    glfw->glfwSetKeyCallback(window, key);
    install_clipboard(window);
#ifdef __APPLE__
    // EndFrame reports the active text field before the next Cocoa event.
    // Sampling WantTextInput before NewFrame lags the click by one poll.
    auto& platform_io = ImGui::GetPlatformIO();
    platform_io.Platform_ImeUserData = window;
    platform_io.Platform_SetImeDataFn =
        [](ImGuiContext*, ImGuiViewport*, ImGuiPlatformImeData* data) {
          auto* target = static_cast<GLFWwindow*>(ImGui::GetPlatformIO().Platform_ImeUserData);
          glfw->glfwSetCharCallback(target, data->WantVisible ? character : nullptr);
        };
#else
    glfw->glfwSetCharCallback(window, character);
#endif
    glfw->glfwSetMouseButtonCallback(window, button);
    glfw->glfwSetScrollCallback(window, scroll);
    glfw->glfwSetWindowFocusCallback(window, focus);
    glfw->glfwSetCursorPosCallback(window, cursor);
    glfw->glfwSetCursorEnterCallback(window, enter);
    ImGui::GetIO().BackendPlatformName = "rayimgui_glfw_queue";
    ImGui::GetIO().ConfigMacOSXBehaviors =
#ifdef __APPLE__
        true;
#else
        false;
#endif
    leave();
  }
  // Replay queued OS events on the execution thread before starting the frame.
  void begin() override {
    enter_context();
    glfw->glfwPollEvents();
    require(!overflow,
            RAYIMGUI_LIMIT,
            "Native input queue overflow; close and reopen the session");
    auto& io = ImGui::GetIO();
    for (size_t i = 0; i < count; ++i) {
      auto& v = inputs[i];
      switch (v.type) {
      case 1: {
        if (v.b == GLFW_REPEAT) {
          break;
        }
        auto k = imgui_key(v.a);
        if (k != ImGuiKey_None) {
          io.AddKeyEvent(k, v.b == GLFW_PRESS);
        }
        int mods = static_cast<int>(v.x);
        io.AddKeyEvent(ImGuiMod_Ctrl, (mods & GLFW_MOD_CONTROL) != 0);
        io.AddKeyEvent(ImGuiMod_Shift, (mods & GLFW_MOD_SHIFT) != 0);
        io.AddKeyEvent(ImGuiMod_Alt, (mods & GLFW_MOD_ALT) != 0);
        io.AddKeyEvent(ImGuiMod_Super, (mods & GLFW_MOD_SUPER) != 0);
        break;
      }
      case 2:
        if (v.a > 0) {
          io.AddInputCharacter(static_cast<unsigned int>(v.a));
        }
        break;
      case 3:
        if (v.a >= 0 && v.a < 5) {
          io.AddMouseButtonEvent(v.a, v.b == GLFW_PRESS);
        }
        break;
      case 4:
        io.AddMouseWheelEvent(static_cast<float>(v.x), static_cast<float>(v.y));
        break;
      case 5:
        io.AddFocusEvent(v.a != 0);
        if (!v.a) {
          for (int j = 0; j < 5; ++j) {
            io.AddMouseButtonEvent(j, false);
          }
        }
        break;
      case 6:
        io.AddMousePosEvent(static_cast<float>(v.x), static_cast<float>(v.y));
        break;
      case 7:
        if (!v.a && !ImGui::IsAnyMouseDown()) {
          io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
        }
        break;
      }
    }
    count = 0;
    // Polling also catches a release outside the window and focus changes.
    for (int b = 0; b < 5; ++b) {
      io.AddMouseButtonEvent(b,
                             focused() && glfw->glfwGetMouseButton(window, b) == GLFW_PRESS);
    }
    int w, h, fw, fh;
    glfw->glfwGetWindowSize(window, &w, &h);
    glfw->glfwGetFramebufferSize(window, &fw, &fh);
    io.DisplaySize = ImVec2(static_cast<float>(w), static_cast<float>(h));
    io.DisplayFramebufferScale =
        ImVec2(w ? static_cast<float>(fw) / w : 1, h ? static_cast<float>(fh) / h : 1);
    ImGui_ImplOpenGL3_NewFrame();
  }
  void present() override {
    int w, h;
    glfw->glfwGetFramebufferSize(window, &w, &h);
    if (w <= 0 || h <= 0) {
      return;
    }
    glViewport(0, 0, w, h);
    glDisable(GL_FRAMEBUFFER_SRGB);
    glClearColor(0.06f, 0.07f, 0.09f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    require(glGetError() == GL_NO_ERROR, RAYIMGUI_INTERNAL, "OpenGL presentation failed");
    glfw->glfwSwapBuffers(window);
  }
  void leave() noexcept override {
    if (context_entered) {
      glfw->glfwMakeContextCurrent(previous);
      previous = nullptr;
      context_entered = false;
    }
  }
  bool closing() const override {
    return window && glfw->glfwWindowShouldClose(window);
  }
  bool focused() const override {
    return window && glfw->glfwGetWindowAttrib(window, GLFW_FOCUSED);
  }
  // Texture uploads temporarily borrow the GL context and pixel-unpack state.
  // Restore both so the host renderer can continue using its own settings.
  void upload(Texture& t, bool resized) override {
    Context context(*this);
    GLint binding = 0, alignment = 0, row_length = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &binding);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignment);
    glGetIntegerv(GL_UNPACK_ROW_LENGTH, &row_length);
    if (!t.gpu) {
      glGenTextures(1, &t.gpu);
    }
    glBindTexture(GL_TEXTURE_2D, t.gpu);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    if (resized) {
      glTexImage2D(GL_TEXTURE_2D,
                   0,
                   GL_RGBA,
                   static_cast<int>(t.width),
                   static_cast<int>(t.height),
                   0,
                   GL_RGBA,
                   GL_UNSIGNED_BYTE,
                   t.pixels.data());
    } else {
      glTexSubImage2D(GL_TEXTURE_2D,
                      0,
                      0,
                      0,
                      static_cast<int>(t.width),
                      static_cast<int>(t.height),
                      GL_RGBA,
                      GL_UNSIGNED_BYTE,
                      t.pixels.data());
    }
    auto failure = glGetError();
    glPixelStorei(GL_UNPACK_ALIGNMENT, alignment);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, row_length);
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(binding));
    require(failure == GL_NO_ERROR, RAYIMGUI_INTERNAL, "OpenGL image upload failed");
  }
  void destroy(Texture& t) noexcept override {
    if (t.gpu && window) {
      Context context(*this);
      glDeleteTextures(1, &t.gpu);
      t.gpu = 0;
    }
  }
  void shutdown() noexcept override {
    if (window) {
      remove_clipboard();
#ifdef __APPLE__
      auto& platform_io = ImGui::GetPlatformIO();
      platform_io.Platform_SetImeDataFn = nullptr;
      platform_io.Platform_ImeUserData = nullptr;
#endif
      enter_context();
      if (renderer) {
        try {
          ImGui_ImplOpenGL3_Shutdown();
        } catch (...) {
        }
        renderer = false;
      }
      leave();
      glfw->glfwDestroyWindow(window);
      window = nullptr;
    }
    if (initialized) {
      glfw->release();
      initialized = false;
    }
#ifdef __APPLE__
    rayimgui_cocoa_restore();
#endif
  }
};
std::unique_ptr<Backend> glfw_backend() {
  return std::make_unique<Glfw>();
}
}
