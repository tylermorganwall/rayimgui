// Standalone test using the bundled ImGui and a fake glfwr table (see GUI-CHECKLIST.md).
#include "glfw_clipboard.h"
#include <cassert>
#include <cstring>
#include <stdexcept>
#include <string>

[[noreturn]] void rayimgui_assert_failed(const char* expression, const char*, int) {
  throw std::runtime_error(expression);
}

static glfwr_api_v1 provider{};
namespace rayimgui {
const glfwr_api_v1* glfw = &provider;
}

struct GLFWwindow {};
static GLFWwindow* active;
static std::string clipboard;
static int reads, writes;

static void session(GLFWwindow* window, bool mac) {
  active = window;
  ImGui::CreateContext();
  auto& io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.ConfigMacOSXBehaviors = mac;
  io.DisplaySize = ImVec2(640, 480);
  io.Fonts->Build();
  rayimgui::install_clipboard(window);

  char field[128] = "caf\xc3\xa9 \xe6\x9d\xb1";
  const std::string original = field;
  auto frame = [&](bool focus = false) {
    ImGui::NewFrame();
    ImGui::Begin("Test");
    if (focus) {
      ImGui::SetKeyboardFocusHere();
    }
    ImGui::InputText("Text", field, sizeof(field));
    ImGui::End();
    ImGui::EndFrame();
  };
  auto shortcut = [&](ImGuiKey modifier, ImGuiKey key) {
    io.AddKeyEvent(modifier, true);
    io.AddKeyEvent(key, true);
    frame();
    io.AddKeyEvent(key, false);
    io.AddKeyEvent(modifier, false);
    frame();
  };
  frame(true);
  frame();
  reads = writes = 0;
  const auto command = mac ? ImGuiMod_Super : ImGuiMod_Ctrl;
  shortcut(command, ImGuiKey_A);
  const auto other = mac ? ImGuiMod_Ctrl : ImGuiMod_Super;
  shortcut(other, ImGuiKey_C);
  assert(writes == 0);
  shortcut(command, ImGuiKey_C);
  assert(writes == 1 && clipboard == original);

  clipboard = "\xce\xbb \xe9\x9b\xaa";
  shortcut(other, ImGuiKey_V);
  assert(reads == 0 && original == field);
  shortcut(command, ImGuiKey_V);
  assert(reads == 1 && clipboard == field);
  clipboard.clear(); // Simulate unavailable or non-text clipboard data.
  shortcut(command, ImGuiKey_V);
  assert(reads == 2 && std::strcmp(field, "\xce\xbb \xe9\x9b\xaa") == 0);

  rayimgui::remove_clipboard();
  active = nullptr;
  auto& platform = ImGui::GetPlatformIO();
  assert(!platform.Platform_GetClipboardTextFn && !platform.Platform_SetClipboardTextFn);
  assert(!platform.Platform_ClipboardUserData);
  ImGui::SetClipboardText("closed");
  ImGui::GetClipboardText();
  assert(reads == 2 && writes == 1);
  ImGui::DestroyContext();
}

int main() {
  provider.glfwGetClipboardString = [](GLFWwindow* window) {
    assert(window && window == active);
    ++reads;
    return clipboard.empty() ? nullptr : clipboard.c_str();
  };
  provider.glfwSetClipboardString = [](GLFWwindow* window, const char* text) {
    assert(window && window == active);
    ++writes;
    clipboard = text;
  };
  GLFWwindow first, second;
  for (bool mac : {false, true}) {
    session(&first, mac);
    session(&second, mac);
  }
}
