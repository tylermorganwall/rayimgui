#ifndef RIMGUI_RENDERER_DIAGNOSTICS_H
#define RIMGUI_RENDERER_DIAGNOSTICS_H
void rimgui_renderer_diagnostic(const char *format, ...) noexcept;
typedef void (*rimgui_gl_proc)(void);
rimgui_gl_proc rimgui_gl_get_proc(const char *name) noexcept;
#endif
