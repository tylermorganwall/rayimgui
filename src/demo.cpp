#include "internal.h"
#include "editor_client.h"
namespace rimgui {
struct Demo {
  editor_client client;
};
Demo* demo_create() {
  return new Demo();
}

void demo_destroy(Demo* demo) noexcept {
  delete demo;
}
// The public callback boundary reports exceptions as status codes to the host.
static int32_t draw_thunk(const rimgui_api_v1* table, uint64_t session, void* data,
                          rimgui_error_v1* err) noexcept {
  try {
    return editor_draw(table, session, data, err);
  } catch (const std::exception& x) {
    return error(err, RIMGUI_CALLBACK_ERROR, x.what());
  } catch (...) {
    return error(err, RIMGUI_CALLBACK_ERROR, "Demo callback failed");
  }
}

int32_t demo_prepare(Demo* demo, uint64_t session, rimgui_error_v1* err) {
  editor_init(&demo->client, api(), session);
  int32_t status = editor_upload(&demo->client, err);
  if (status) {
    return status;
  }
  rimgui_callback_v1 callback{sizeof(callback), 1, draw_thunk, &demo->client};
  return api()->register_callback(session, &callback, &demo->client.callback, err);
}
// Drain edit notifications and refresh the image only after callback dispatch.
int32_t demo_update(Demo* demo, rimgui_error_v1* err) {
  rimgui_event_v1 event{sizeof(event)};
  int32_t status;
  do {
    status = api()->event_poll(demo->client.session, &event, err);
  } while (status == RIMGUI_OK);
  if (status != RIMGUI_EMPTY) {
    return status;
  }
  return editor_upload(&demo->client, err);
}
}
