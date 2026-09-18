#include <R.h>
#include <Rinternals.h>
#include <R_ext/Rdynload.h>
#include <R_ext/Visibility.h>
#include "rayimgui/rayimgui_r.h"
extern SEXP consumer_run_c(SEXP, SEXP, SEXP, SEXP);
extern SEXP consumer_run_cpp(SEXP, SEXP, SEXP, SEXP);
extern SEXP consumer_validate(SEXP);
static SEXP consumer_getter(SEXP handle) {
  const rayimgui_api_v1* table = NULL;
  if (rayimgui_api_from_R_v1(handle, sizeof(*table), 0, &table)) {
    Rf_error("Invalid API handle");
  }
  /* Test the separate hard-dependency getter only after explicit acquisition. */
  rayimgui_get_api_v1_fn getter =
      (rayimgui_get_api_v1_fn)R_GetCCallable("rayimgui", "rayimgui_get_api_v1");
  return Rf_ScalarLogical(getter(1) == table && getter(2) == NULL);
}

void attribute_visible R_init_rayimguiconsumer(DllInfo* dll) {
  static const R_CallMethodDef methods[] = {
      {"consumer_run_c", (DL_FUNC)&consumer_run_c, 4},
      {"consumer_run_cpp", (DL_FUNC)&consumer_run_cpp, 4},
      {"consumer_validate", (DL_FUNC)&consumer_validate, 1},
      {"consumer_getter", (DL_FUNC)&consumer_getter, 1},
      {NULL, NULL, 0}};
  R_registerRoutines(dll, NULL, methods, NULL, NULL);
  R_useDynamicSymbols(dll, FALSE);
  R_forceSymbols(dll, TRUE);
}
