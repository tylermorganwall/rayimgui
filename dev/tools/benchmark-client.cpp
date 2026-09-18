#define R_NO_REMAP
#include <R.h>
#include <Rinternals.h>
#include <R_ext/Rdynload.h>
#include <R_ext/Visibility.h>
#include "rayimgui/rayimgui_r.h"
#include <chrono>
#include <vector>
#include <cstring>
#include <stdexcept>
#include <cstdio>

static volatile uint64_t sink = 0;
static int32_t dispatch(const rayimgui_api_v1*, uint64_t, void*, rayimgui_error_v1*) {
  sink = sink + 1;
  return RAYIMGUI_OK;
}

static double elapsed(std::chrono::steady_clock::time_point begin) {
  return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() -
                                                   begin)
      .count();
}

static int benchmark(const rayimgui_api_v1* api, bool native, double* result,
                     char* message, size_t capacity) {
  uint64_t session = 0, texture = 0;
  rayimgui_error_v1 error{sizeof(error), 0, message, static_cast<uint32_t>(capacity)};
  try {
    rayimgui_session_desc_v1 desc{sizeof(desc),
                                native ? RAYIMGUI_HIDDEN : RAYIMGUI_HEADLESS,
                                "Benchmark",
                                9,
                                640,
                                480};
    if (api->open(&desc, &session, &error)) {
      throw std::runtime_error(message);
    }
    std::vector<uint8_t> pixels(512 * 512 * 4, 127);
    rayimgui_image_v1 image{sizeof(image),
                          512,
                          512,
                          RAYIMGUI_TOP_LEFT,
                          RAYIMGUI_RGBA,
                          RAYIMGUI_OPAQUE,
                          RAYIMGUI_DISPLAY_ENCODED,
                          2048,
                          pixels.size(),
                          1,
                          pixels.data()};
    if (api->texture_create(session, &image, &texture, &error)) {
      throw std::runtime_error(message);
    }
    for (int sample = 0; sample < 31; ++sample) {
      rayimgui_draw_ui_v1 volatile callback = dispatch;
      auto begin = std::chrono::steady_clock::now();
      for (int i = 0; i < 100000; ++i) {
        callback(api, session, nullptr, &error);
      }
      result[sample] = elapsed(begin) / 100000;
      begin = std::chrono::steady_clock::now();
      for (int i = 0; i < 100; ++i) {
        std::vector<uint8_t> copy(pixels);
        sink = sink + copy.back();
      }
      result[31 + sample] = elapsed(begin) / 100;
      begin = std::chrono::steady_clock::now();
      for (int i = 0; i < 10; ++i) {
        ++image.version;
        if (api->texture_update(session, texture, &image, &error)) {
          throw std::runtime_error(message);
        }
      }
      result[62 + sample] = elapsed(begin) / 10;
    }
    api->close(&session, nullptr);
    return 0;
  } catch (const std::exception& x) {
    api->close(&session, nullptr);
    std::snprintf(message, capacity, "%s", x.what());
    return 1;
  } catch (...) {
    api->close(&session, nullptr);
    std::snprintf(message, capacity, "Benchmark failed");
    return 1;
  }
}
extern "C" SEXP run_benchmark(SEXP handle, SEXP native) {
  const rayimgui_api_v1* api = nullptr;
  double samples[93];
  char error[512]{};
  if (rayimgui_api_from_R_v1(handle, sizeof(*api), RAYIMGUI_CAP_RGBA8, &api)) {
    Rf_error("Invalid benchmark API");
  }
  if (benchmark(api, Rf_asLogical(native) == TRUE, samples, error, sizeof(error))) {
    Rf_error("%s", error);
  }
  SEXP out = PROTECT(Rf_allocMatrix(REALSXP, 31, 3));
  std::memcpy(REAL(out), samples, sizeof(samples));
  UNPROTECT(1);
  return out;
}
extern "C" void attribute_visible R_init_benchmark(DllInfo* dll) {
  static const R_CallMethodDef methods[] = {
      {"run_benchmark", (DL_FUNC)&run_benchmark, 2}, {nullptr, nullptr, 0}};
  R_registerRoutines(dll, nullptr, methods, nullptr, nullptr);
  R_useDynamicSymbols(dll, FALSE);
  R_forceSymbols(dll, TRUE);
}
