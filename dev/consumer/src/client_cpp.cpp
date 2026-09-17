#define R_NO_REMAP
#include <Rinternals.h>
#include "editor_client.h"
#include <exception>
#include <cstdio>
extern "C" SEXP consumer_run_impl(SEXP, SEXP, SEXP, SEXP, rimgui_draw_ui_v1);
extern "C" int32_t cpp_draw(const rimgui_api_v1* api, rimgui_session_handle session,
                            void* userdata, rimgui_error_v1* error) noexcept {
  try {
    return editor_draw(api, session, userdata, error);
  } catch (const std::exception& x) {
    if (error && error->struct_size >= sizeof(*error) && error->message &&
        error->capacity) {
      std::snprintf(error->message, error->capacity, "%s", x.what());
    }
    return RIMGUI_CALLBACK_ERROR;
  } catch (...) {
    return RIMGUI_CALLBACK_ERROR;
  }
}
extern "C" SEXP consumer_run_cpp(SEXP h, SEXP n, SEXP headless, SEXP fail) {
  // All R allocation and unwind handling lives in the C frame below.
  return consumer_run_impl(h, n, headless, fail, cpp_draw);
}
