#ifndef RAYIMGUI_GLFW_CLIPBOARD_H
#define RAYIMGUI_GLFW_CLIPBOARD_H

#include "glfw_runtime.h"
#include "imgui.h"

namespace rayimgui {
inline void install_clipboard(GLFWwindow* window) {
  auto& io = ImGui::GetPlatformIO();
  io.Platform_ClipboardUserData = window;
  io.Platform_GetClipboardTextFn = [](ImGuiContext*) {
    auto* target = static_cast<GLFWwindow*>(ImGui::GetPlatformIO().Platform_ClipboardUserData);
    // GLFW owns the UTF-8 buffer until the next clipboard operation.
    const char* text = glfw->glfwGetClipboardString(target);
    return text ? text : "";
  };
  io.Platform_SetClipboardTextFn = [](ImGuiContext*, const char* text) {
    auto* target = static_cast<GLFWwindow*>(ImGui::GetPlatformIO().Platform_ClipboardUserData);
    glfw->glfwSetClipboardString(target, text);
  };
}

inline void remove_clipboard() {
  auto& io = ImGui::GetPlatformIO();
  io.Platform_GetClipboardTextFn = nullptr;
  io.Platform_SetClipboardTextFn = nullptr;
  io.Platform_ClipboardUserData = nullptr;
}
}
#endif
