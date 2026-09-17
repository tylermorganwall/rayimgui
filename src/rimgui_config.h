#ifndef RIMGUI_CONFIG_H
#define RIMGUI_CONFIG_H
// These failures stay inside provider C++ boundaries, never OS callbacks.
void rimgui_assert_failed(const char* expression, const char* file, int line);
#define IM_ASSERT(expr)                                                                \
  ((expr) ? (void)0 : rimgui_assert_failed(#expr, __FILE__, __LINE__))
#define IMGUI_DISABLE_FILE_FUNCTIONS
#define IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS
#define IMGUI_DISABLE_WIN32_DEFAULT_CLIPBOARD_FUNCTIONS
#define IMGUI_DISABLE_WIN32_DEFAULT_IME_FUNCTIONS
#define IMGUI_DISABLE_DEBUG_TOOLS
#define IMGUI_DISABLE_DEMO_WINDOWS
#endif
