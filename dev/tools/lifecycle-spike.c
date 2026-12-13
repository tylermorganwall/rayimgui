#define R_NO_REMAP
#include <Rinternals.h>
#include <R_ext/Visibility.h>
#include <glfwr/glfwr_r.h>
#include <rayimgui/rayimgui_api.h>

static SEXP spike(void) {
    const glfwr_api_v1* glfw = glfwr_api_get_v1();
    rayimgui_get_api_v1_fn getter = (rayimgui_get_api_v1_fn)
        R_GetCCallable("rayimgui", "rayimgui_get_api_v1");
    const rayimgui_api_v1* editor = getter(1);
    if (!glfw->acquire(GLFW_ANY_PLATFORM)) Rf_error("Host GLFW initialization failed");

    glfw->glfwDefaultWindowHints();
    glfw->glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    GLFWwindow* host = glfw->glfwCreateWindow(160, 120, "host", NULL, NULL);
    glfw->glfwDefaultWindowHints();
    if (!host) {
        glfw->release();
        Rf_error("Host window creation failed");
    }
    GLFWwindow* previous = glfw->glfwGetCurrentContext();
    glfw->glfwMakeContextCurrent(host);
    char message[512] = "";
    rayimgui_error_v1 error = {sizeof(error), 0, message, sizeof(message)};
    rayimgui_session_desc_v1 desc = {sizeof(desc), RAYIMGUI_HIDDEN, "editor", 6, 160, 120};
    int ok = 1;
    for (int pass = 0; pass < 2 && ok; ++pass) {
        rayimgui_session_handle session = 0;
        rayimgui_step_v1 step = {sizeof(step)};
        ok = editor->open(&desc, &session, &error) == RAYIMGUI_OK;
        if (ok) {
            ok = glfw->glfwGetCurrentContext() == host &&
                 editor->step(session, &step, &error) == RAYIMGUI_OK &&
                 glfw->glfwGetCurrentContext() == host;
            if (editor->close(&session, &error) != RAYIMGUI_OK) ok = 0;
        }
        ok = ok && glfw->glfwGetCurrentContext() == host;
    }
    if (glfw->glfwGetCurrentContext() == host) {
        glfw->glfwSwapBuffers(host);
        glfw->glfwMakeContextCurrent(previous);
        glfw->glfwDestroyWindow(host);
    }
    glfw->release();
    if (!ok) Rf_error("Shared GLFW window or context failed: %s", message);
    return Rf_ScalarLogical(1);
}

void attribute_visible R_init_spike(DllInfo* dll) {
    static const R_CallMethodDef methods[] = {{"spike", (DL_FUNC)&spike, 0}, {NULL, NULL, 0}};
    R_registerRoutines(dll, NULL, methods, NULL, NULL);
    R_useDynamicSymbols(dll, FALSE);
    R_forceSymbols(dll, TRUE);
}
