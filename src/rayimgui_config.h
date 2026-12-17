#ifndef RAYIMGUI_CONFIG_H
#define RAYIMGUI_CONFIG_H
// Dear ImGui deliberately copies and clears its data structures bytewise.
#if defined(__GNUC__) && !defined(__clang__) && __GNUC__ >= 8
#pragma GCC diagnostic ignored "-Wclass-memaccess"
#endif

// These failures stay inside provider C++ boundaries, never OS callbacks.
[[noreturn]] void rayimgui_assert_failed(const char* expression, const char* file, int line);
#define IM_ASSERT(expr)                                                                \
  ((expr) ? (void)0 : rayimgui_assert_failed(#expr, __FILE__, __LINE__))
#define IMGUI_DISABLE_FILE_FUNCTIONS
#define IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS
#define IMGUI_DISABLE_WIN32_DEFAULT_CLIPBOARD_FUNCTIONS
#define IMGUI_DISABLE_WIN32_DEFAULT_IME_FUNCTIONS
#define IMGUI_DISABLE_DEBUG_TOOLS
#define IMGUI_DISABLE_DEMO_WINDOWS
#endif
