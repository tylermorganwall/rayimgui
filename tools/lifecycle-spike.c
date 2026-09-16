/* R-loaded lifecycle proof, before the public ABI or editor controls. */
#include <R.h>
#include <Rinternals.h>
#include <R_ext/Rdynload.h>
#include <R_ext/Visibility.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#ifdef __APPLE__
#include <pthread.h>
#endif
static SEXP spike(void) {
    int pass;
#ifdef __APPLE__
    if (!pthread_main_np()) Rf_error("Cocoa requires the process main thread");
    glfwInitHint(GLFW_COCOA_CHDIR_RESOURCES, GLFW_FALSE);
    glfwInitHint(GLFW_COCOA_MENUBAR, GLFW_FALSE);
    glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_COCOA);
#endif
    for (pass = 0; pass < 2; ++pass) {
        if (!glfwInit()) Rf_error("GLFW initialization failed");
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
        GLFWwindow *window = glfwCreateWindow(640, 400, "rimgui lifecycle test", NULL, NULL);
        if (!window) { glfwTerminate(); Rf_error("Native window creation failed"); }
        GLFWwindow *previous = glfwGetCurrentContext();
        glfwMakeContextCurrent(window);
        double end = glfwGetTime() + 0.3;
        while (glfwGetTime() < end && !glfwWindowShouldClose(window)) {
            glfwPollEvents();
            glfwSwapBuffers(window);
            glfwWaitEventsTimeout(0.01);
        }
        glfwSetWindowSize(window, 720, 450);
        glfwPollEvents();
        glfwMakeContextCurrent(previous);
        glfwDestroyWindow(window);
        glfwTerminate();
    }
    return Rf_ScalarLogical(1);
}
void attribute_visible R_init_spike(DllInfo *dll) {
    static const R_CallMethodDef methods[] = {{"spike", (DL_FUNC) &spike, 0}, {NULL, NULL, 0}};
    R_registerRoutines(dll, NULL, methods, NULL, NULL);
    R_useDynamicSymbols(dll, FALSE);
    R_forceSymbols(dll, TRUE);
}
