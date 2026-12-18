#define R_NO_REMAP
#include <R.h>
#include <Rinternals.h>
#include <R_ext/Rdynload.h>
#include <R_ext/Visibility.h>
#include <R_ext/Utils.h>
#include "internal.h"
#include "glfw_runtime.h"
#include <glfwr/glfwr_r.h>
#include <cstdio>
#include <cstring>

namespace rayimgui {
const glfwr_api_v1* glfw = nullptr;
}

extern "C" {
static const rayimgui_api_v1* get_api_v1(uint32_t major) {
  return major == 1 ? rayimgui::api() : nullptr;
}

static SEXP acquire(SEXP major) {
  if (TYPEOF(major) != INTSXP || XLENGTH(major) != 1 || INTEGER(major)[0] != 1) {
    Rf_error("Unsupported rayimgui ABI major (available: 1)");
  }
  SEXP ptr = PROTECT(R_MakeExternalPtr(const_cast<rayimgui_api_v1*>(rayimgui::api()),
                                       Rf_install("rayimgui.api.v1"),
                                       R_NilValue));
  SEXP cls = PROTECT(Rf_mkString("rayimgui_api_v1"));
  Rf_setAttrib(ptr, R_ClassSymbol, cls);
  UNPROTECT(2);
  return ptr;
}

static SEXP release(SEXP ptr) {
  if (TYPEOF(ptr) != EXTPTRSXP ||
      R_ExternalPtrTag(ptr) != Rf_install("rayimgui.api.v1")) {
    Rf_error("Invalid rayimgui API handle");
  }
  R_ClearExternalPtr(ptr);
  return R_NilValue;
}

static SEXP shutdown(SEXP handles) {
  rayimgui::teardown();
  for (R_xlen_t i = 0; i < XLENGTH(handles); ++i) {
    SEXP ptr = VECTOR_ELT(handles, i);
    if (TYPEOF(ptr) == EXTPTRSXP) {
      R_ClearExternalPtr(ptr);
    }
  }
  return R_NilValue;
}

static SEXP info(void) {
  const char* names[] = {"abi_major",
                         "abi_minor",
                         "backend",
                         "native",
                         "headless",
                         "docking",
                         "multi_viewport",
                         "native_wayland",
                         "imgui",
                         "imguizmo",
                         "glfw",
                         "configure_choice",
                         "abi_frozen"};
  SEXP result = PROTECT(Rf_allocVector(VECSXP, 13));
  SEXP n = PROTECT(Rf_allocVector(STRSXP, 13));
  for (int i = 0; i < 13; ++i) {
    SET_STRING_ELT(n, i, Rf_mkChar(names[i]));
  }
  Rf_setAttrib(result, R_NamesSymbol, n);
  SET_VECTOR_ELT(result, 0, Rf_ScalarInteger(RAYIMGUI_ABI_MAJOR));
  SET_VECTOR_ELT(result, 1, Rf_ScalarInteger(RAYIMGUI_ABI_MINOR));
  SET_VECTOR_ELT(result, 2, Rf_mkString(RAYIMGUI_BACKEND));
  SET_VECTOR_ELT(result, 3, Rf_ScalarLogical(RAYIMGUI_NATIVE));
  SET_VECTOR_ELT(result, 4, Rf_ScalarLogical(1));
  SET_VECTOR_ELT(result, 5, Rf_ScalarLogical(1));
  SET_VECTOR_ELT(result, 6, Rf_ScalarLogical(0));
  SET_VECTOR_ELT(result, 7, Rf_ScalarLogical(0));
  SET_VECTOR_ELT(result, 8, Rf_mkString("1.91.9b-docking"));
  SET_VECTOR_ELT(result, 9, Rf_mkString("2310acda820d7383d4c4884b7945ada92cd16a47"));
  int major, minor, patch;
  char version[48];
  rayimgui::glfw->glfwGetVersion(&major, &minor, &patch);
  if (patch)
    std::snprintf(version, sizeof(version), "%d.%d.%d", major, minor, patch);
  else
    std::snprintf(version, sizeof(version), "%d.%d", major, minor);
  SET_VECTOR_ELT(result, 10, Rf_mkString(version));
  SET_VECTOR_ELT(result, 11, Rf_mkString(RAYIMGUI_CONFIGURE_CHOICE));
  SET_VECTOR_ELT(result, 12, Rf_ScalarLogical(0));
  UNPROTECT(2);
  return result;
}

struct Run {
  uint64_t session = 0;
  rayimgui::Demo* demo = nullptr;
  int frames = 0, headless = 0, hidden = 0;
  char message[512]{};
  rayimgui_error_v1 error{sizeof(rayimgui_error_v1), 0, message, sizeof(message)};
};
// Close the session before deleting callback userdata, including on R interrupts.
static void run_cleanup(void* data, Rboolean) {
  auto* run = static_cast<Run*>(data);
  if (run->session) {
    rayimgui::api()->close(&run->session, nullptr);
  }
  rayimgui::demo_destroy(run->demo);
  run->demo = nullptr;
}
// Native callbacks finish before R checks for interrupts or allocates results.
static SEXP run_body(void* data) {
  auto* run = static_cast<Run*>(data);
  auto api = rayimgui::api();
  rayimgui_session_desc_v1 desc{
      sizeof(desc),
      static_cast<uint32_t>((run->headless ? RAYIMGUI_HEADLESS : 0) |
                            (run->hidden ? RAYIMGUI_HIDDEN : 0)),
      "rayimgui native editor",
      20,
      1100,
      760};
  int32_t status = api->open(&desc, &run->session, &run->error);
  if (status) {
    Rf_error("rayimgui initialization [%d]: %s", status, run->message);
  }
  // Exceptions are converted before entering any R allocation/error API.
  try {
    run->demo = rayimgui::demo_create();
    status = rayimgui::demo_prepare(run->demo, run->session, &run->error);
  } catch (...) {
    status = RAYIMGUI_MEMORY;
  }
  if (status) {
    Rf_error("rayimgui demo setup [%d]: %s", status, run->message);
  }
  rayimgui_step_v1 step{sizeof(step)};
  for (int i = 0; i < run->frames; ++i) {
    status = api->step(run->session, &step, &run->error);
    if (status) {
      Rf_error("rayimgui frame [%d]: %s", status, run->message);
    }
    R_CheckUserInterrupt();
    if (step.close_requested) {
      break;
    }
    status = rayimgui::demo_update(run->demo, &run->error);
    if (status) {
      Rf_error("rayimgui image [%d]: %s", status, run->message);
    }
    if (!run->headless) {
      std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
  }
  return Rf_ScalarReal(static_cast<double>(step.frame));
}
// R errors can jump past C++ destructors; R_UnwindProtect owns native cleanup.
static SEXP demo(SEXP headless, SEXP frames, SEXP hidden) {
  Run run;
  run.headless = Rf_asLogical(headless);
  run.hidden = Rf_asLogical(hidden);
  run.frames = Rf_asInteger(frames);
  if (run.headless == NA_LOGICAL || run.hidden == NA_LOGICAL ||
      run.frames == NA_INTEGER || run.frames < 1) {
    Rf_error("Invalid demo arguments");
  }
  SEXP continuation = PROTECT(R_MakeUnwindCont());
  SEXP result = R_UnwindProtect(run_body, &run, run_cleanup, &run, continuation);
  UNPROTECT(1);
  return result;
}

static SEXP probe(void) {
  uint64_t handle = 0;
  char message[512];
  rayimgui_error_v1 error{sizeof(error), 0, message, sizeof(message)};
  rayimgui_session_desc_v1 desc{sizeof(desc), RAYIMGUI_HIDDEN, "rayimgui probe", 12, 64, 64};
  int32_t status = rayimgui::api()->open(&desc, &handle, &error);
  if (!status) {
    rayimgui::api()->close(&handle, nullptr);
  }
  SEXP result = PROTECT(Rf_allocVector(VECSXP, 2));
  SET_VECTOR_ELT(result, 0, Rf_ScalarInteger(status));
  SET_VECTOR_ELT(result, 1, Rf_mkString(message));
  UNPROTECT(1);
  return result;
}

static SEXP test_core(SEXP fixture_path) {
  if (TYPEOF(fixture_path) != STRSXP || XLENGTH(fixture_path) != 1 ||
      STRING_ELT(fixture_path, 0) == NA_STRING) {
    Rf_error("Expected a file picker fixture path");
  }
  const char* path = Rf_translateCharUTF8(STRING_ELT(fixture_path, 0));
  char message[512]{};
  int count = rayimgui::core_tests(message, sizeof(message), path);
  if (count < 0) {
    Rf_error("Native core tests: %s", message);
  }
  return Rf_ScalarInteger(count);
}

static SEXP test_native(void) {
  const auto* api = rayimgui::api();
  uint64_t session = 0;
  char buffer[512]{};
  rayimgui_error_v1 error{sizeof(error), 0, buffer, sizeof(buffer)};
  rayimgui_session_desc_v1 desc{sizeof(desc), RAYIMGUI_HIDDEN, "Fault test", 10, 320, 240};
  for (int point : {2, 4}) {
    rayimgui::inject_failure(point);
    int status = api->open(&desc, &session, &error);
    if (status != RAYIMGUI_BACKEND_INIT || session) {
      if (session) {
        api->close(&session, nullptr);
      }
      Rf_error("Native initialization fault %d did not clean up: %s", point, buffer);
    }
    status = api->open(&desc, &session, &error);
    if (status) {
      Rf_error("Reopen after initialization fault failed: %s", buffer);
    }
    rayimgui_step_v1 step{sizeof(step)};
    rayimgui::inject_failure(3);
    status = api->step(session, &step, &error);
    api->close(&session, nullptr);
    if (status != RAYIMGUI_INTERNAL) {
      Rf_error("Presentation fault did not propagate");
    }
  }
  return Rf_ScalarLogical(TRUE);
}

void attribute_visible R_init_rayimgui(DllInfo* dll) {
  static const R_CallMethodDef methods[] = {
      {"rayimgui_acquire", (DL_FUNC)&acquire, 1},
      {"rayimgui_release", (DL_FUNC)&release, 1},
      {"rayimgui_shutdown", (DL_FUNC)&shutdown, 1},
      {"rayimgui_info", (DL_FUNC)&info, 0},
      {"rayimgui_demo", (DL_FUNC)&demo, 3},
      {"rayimgui_probe", (DL_FUNC)&probe, 0},
      {"rayimgui_test_core", (DL_FUNC)&test_core, 1},
      {"rayimgui_test_native", (DL_FUNC)&test_native, 0},
      {nullptr, nullptr, 0}};
  rayimgui::glfw = glfwr_api_get_v1();
  rayimgui::initialize();
  R_registerRoutines(dll, nullptr, methods, nullptr, nullptr);
  R_useDynamicSymbols(dll, FALSE);
  R_forceSymbols(dll, TRUE);
  R_RegisterCCallable("rayimgui", "rayimgui_get_api_v1", (DL_FUNC)&get_api_v1);
}
}
