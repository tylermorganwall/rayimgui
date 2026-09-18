#ifndef RAYIMGUI_RENDERER_DIAGNOSTICS_H
#define RAYIMGUI_RENDERER_DIAGNOSTICS_H
void rayimgui_renderer_diagnostic(const char* format, ...) noexcept;
typedef void (*rayimgui_gl_proc)(void);
rayimgui_gl_proc rayimgui_gl_get_proc(const char* name) noexcept;
#endif
