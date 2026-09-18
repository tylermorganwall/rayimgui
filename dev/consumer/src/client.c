#define R_NO_REMAP
#include <R.h>
#include <Rinternals.h>
#include <R_ext/Utils.h>
#include "rayimgui/rayimgui_r.h"
#include "editor_client.h"
#include <stdio.h>

typedef struct consumer_run {
  const rayimgui_api_v1* api;
  rayimgui_session_handle session;
  editor_client* editor;
  rayimgui_draw_ui_v1 draw;
  int frames, headless, fail_callback, status;
  uint64_t completed;
  char message[512];
  rayimgui_error_v1 error;
} consumer_run;

static int32_t failing_draw(const rayimgui_api_v1* a, rayimgui_session_handle h, void* u,
                            rayimgui_error_v1* e) {
  (void)a;
  (void)h;
  (void)u;
  (void)e;
  return RAYIMGUI_CALLBACK_ERROR;
}
/* Close first: registered callbacks borrow the editor state freed below. */
static void consumer_cleanup(void* data, Rboolean jump) {
  consumer_run* run = (consumer_run*)data;
  (void)jump;
  if (run->session) {
    run->api->close(&run->session, NULL);
  }
  free(run->editor);
  run->editor = NULL;
}

static SEXP consumer_body(void* data) {
  consumer_run* run = (consumer_run*)data;
  rayimgui_session_desc_v1 desc;
  rayimgui_callback_v1 callback;
  rayimgui_step_v1 step;
  int i;
  memset(&desc, 0, sizeof(desc));
  desc.struct_size = sizeof(desc);
  desc.flags = run->headless ? RAYIMGUI_HEADLESS : 0;
  desc.width = 1100;
  desc.height = 760;
  desc.title = "Independent optional consumer";
  desc.title_length = 29;
  run->status = run->api->open(&desc, &run->session, &run->error);
  if (run->status == RAYIMGUI_BACKEND_NOT_BUILT || run->status == RAYIMGUI_BACKEND_INIT) {
    return R_NilValue;
  }
  if (run->status) {
    Rf_error("Consumer initialization [%d]: %s", run->status, run->message);
  }
  run->editor = (editor_client*)calloc(1, sizeof(editor_client));
  if (!run->editor) {
    Rf_error("Consumer allocation failed");
  }
  editor_init(run->editor, run->api, run->session);
  run->status = editor_upload(run->editor, &run->error);
  if (run->status) {
    Rf_error("Consumer image [%d]: %s", run->status, run->message);
  }
  callback.struct_size = sizeof(callback);
  callback.abi_major = 1;
  callback.draw_ui = run->fail_callback ? failing_draw : run->draw;
  callback.userdata = run->editor;
  run->status = run->api->register_callback(
      run->session, &callback, &run->editor->callback, &run->error);
  if (run->status) {
    Rf_error("Consumer callback setup failed");
  }
  memset(&step, 0, sizeof(step));
  step.struct_size = sizeof(step);
  for (i = 0; i < run->frames; ++i) {
    rayimgui_event_v1 event;
    run->status = run->api->step(run->session, &step, &run->error);
    if (run->status) {
      Rf_error("Consumer frame [%d]: %s", run->status, run->message);
    }
    run->completed = step.frame;
    R_CheckUserInterrupt();
    if (step.close_requested) {
      break;
    }
    memset(&event, 0, sizeof(event));
    event.struct_size = sizeof(event);
    while (run->api->event_poll(run->session, &event, &run->error) == RAYIMGUI_OK) {
      /* Coarse application commits belong here, after step unwinds. */
    }
    run->status = editor_upload(run->editor, &run->error);
    if (run->status) {
      Rf_error("Consumer image update failed");
    }
  }
  run->status =
      run->api->unregister_callback(run->session, &run->editor->callback, &run->error);
  if (run->status) {
    Rf_error("Consumer callback detach failed");
  }
  return R_NilValue;
}
SEXP consumer_run_impl(SEXP handle, SEXP frames, SEXP headless, SEXP fail,
                       rayimgui_draw_ui_v1 draw) {
  consumer_run run;
  SEXP continuation, result, names;
  const char* labels[] = {"path", "frames", "status", "reason"};
  int i;
  memset(&run, 0, sizeof(run));
  run.draw = draw;
  run.error.struct_size = sizeof(run.error);
  run.error.message = run.message;
  run.error.capacity = sizeof(run.message);
  run.frames = Rf_asInteger(frames);
  run.headless = Rf_asLogical(headless);
  run.fail_callback = Rf_asLogical(fail);
  if (run.frames < 1 || run.frames == NA_INTEGER || run.headless == NA_LOGICAL ||
      run.fail_callback == NA_LOGICAL) {
    Rf_error("Invalid consumer arguments");
  }
  run.status =
      rayimgui_api_from_R_v1(handle,
                           sizeof(rayimgui_api_v1),
                           RAYIMGUI_CAP_WIDGETS | RAYIMGUI_CAP_GIZMO | RAYIMGUI_CAP_RGBA8,
                           &run.api);
  if (run.status) {
    snprintf(run.message, sizeof(run.message), "abi_incompatible");
  } else {
    continuation = PROTECT(R_MakeUnwindCont());
    R_UnwindProtect(consumer_body, &run, consumer_cleanup, &run, continuation);
    UNPROTECT(1);
  }
  result = PROTECT(Rf_allocVector(VECSXP, 4));
  names = PROTECT(Rf_allocVector(STRSXP, 4));
  for (i = 0; i < 4; ++i) {
    SET_STRING_ELT(names, i, Rf_mkChar(labels[i]));
  }
  Rf_setAttrib(result, R_NamesSymbol, names);
  SET_VECTOR_ELT(result, 0, Rf_mkString(run.status ? "unavailable" : "imgui"));
  SET_VECTOR_ELT(result, 1, Rf_ScalarReal((double)run.completed));
  SET_VECTOR_ELT(result, 2, Rf_ScalarInteger(run.status));
  SET_VECTOR_ELT(result, 3, Rf_mkString(run.message));
  UNPROTECT(2);
  return result;
}
SEXP consumer_run_c(SEXP handle, SEXP frames, SEXP headless, SEXP fail) {
  return consumer_run_impl(handle, frames, headless, fail, editor_draw);
}
SEXP consumer_validate(SEXP handle) {
  const rayimgui_api_v1* api = NULL;
  return Rf_ScalarInteger(
      rayimgui_api_from_R_v1(handle, sizeof(rayimgui_api_v1), RAYIMGUI_CAP_WIDGETS, &api));
}
