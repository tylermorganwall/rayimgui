#ifndef RAYIMGUI_GLFW_RUNTIME_H
#define RAYIMGUI_GLFW_RUNTIME_H
#include <glfwr/glfwr_api.h>

namespace rayimgui {
// R_init_rayimgui resolves the table before any editor or OS callback can run.
extern const glfwr_api_v1* glfw;
}
#endif
