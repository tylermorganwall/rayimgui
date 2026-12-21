// Developer-only native event test. Compile outside the package, load from R.
#define GL_SILENCE_DEPRECATION
#import <Cocoa/Cocoa.h>
#import <objc/runtime.h>
#define R_NO_REMAP
#include <R.h>
#include <Rinternals.h>
#include <R_ext/Rdynload.h>
#include "rayimgui/rayimgui_api.h"
#include <cstring>
#include <stdexcept>
#include <string>
#include <thread>
#include <chrono>

static IMP originalInterpret = nullptr;
static unsigned interpretations = 0;
static void countInterpret(id view, SEL selector, NSArray* events) {
  ++interpretations;
  reinterpret_cast<void (*)(id, SEL, NSArray*)>(originalInterpret)(
      view, selector, events);
}

struct State {
  char text[32]{};
  int32_t number = 2026, fast = 0;
  unsigned presses = 0;
  bool textActive = false;
  rayimgui_texture_handle texture = 0;
  rayimgui_viewport_v1 viewport{sizeof(viewport)};
};
static int32_t draw(const rayimgui_api_v1* api, uint64_t session, void* data,
                    rayimgui_error_v1* error) {
  State& state = *static_cast<State*>(data);
  rayimgui_item_v1 item{sizeof(item)};
  auto widget = [&](uint32_t kind, uint64_t id, const char* label) {
    rayimgui_widget_v1 w{};
    w.struct_size = sizeof(w);
    w.kind = kind;
    w.id = id;
    w.label = label;
    w.label_length = std::strlen(label);
    return w;
  };
#define DRAW()                                                                         \
  do {                                                                                 \
    int status = api->widget(session, &w, &item, error);                               \
    if (status)                                                                        \
      return status;                                                                   \
  } while (0)
  auto w = widget(RAYIMGUI_WINDOW_BEGIN, 1, "Controls");
  w.width = 260;
  w.height = 240;
  w.x = 0;
  w.y = 0;
  w.options = RAYIMGUI_WINDOW_POSITION;
  DRAW();
  w = widget(RAYIMGUI_INPUT_TEXT, 2, "Text");
  w.text = state.text;
  w.text_capacity = sizeof(state.text);
  DRAW();
  state.textActive = (item.flags & RAYIMGUI_ACTIVE) != 0;
  w = widget(RAYIMGUI_INT, 3, "Year");
  w.integers = &state.number;
  w.count = 1;
  w.minimum = 1;
  w.maximum = 9999;
  w.speed = 1;
  DRAW();
  w = widget(RAYIMGUI_CHECKBOX, 4, "Fast");
  w.integers = &state.fast;
  w.count = 1;
  DRAW();
  w = widget(RAYIMGUI_WINDOW_END, 0, "");
  DRAW();
  w = widget(RAYIMGUI_WINDOW_BEGIN, 5, "Image");
  w.width = 260;
  w.height = 240;
  w.x = 270;
  w.y = 0;
  w.options = RAYIMGUI_WINDOW_POSITION | RAYIMGUI_WINDOW_VIEWPORT;
  DRAW();
  w = widget(RAYIMGUI_IMAGE, 6, "");
  w.texture = state.texture;
  w.width = 200;
  w.height = 150;
  DRAW();
  if (item.flags & RAYIMGUI_VISIBLE) {
    rayimgui_input_v1 input{sizeof(input)};
    int status = api->viewport(session, &state.viewport, error);
    if (status) return status;
    status = api->input(session, &input, error);
    if (status) return status;
    if (input.keys_pressed & RAYIMGUI_KEY_BIT(RAYIMGUI_KEY_F)) {
      ++state.presses;
    }
  }
  w = widget(RAYIMGUI_WINDOW_END, 0, "");
  DRAW();
#undef DRAW
  return 0;
}

static void check(bool value, const char* message) {
  if (!value) {
    throw std::runtime_error(message);
  }
}

extern "C" SEXP cocoa_input_test() {
  auto get = reinterpret_cast<rayimgui_get_api_v1_fn>(
      R_GetCCallable("rayimgui", "rayimgui_get_api_v1"));
  const auto* api = get(1);
  uint64_t session = 0, callback = 0;
  char buffer[512]{};
  rayimgui_error_v1 error{sizeof(error), 0, buffer, sizeof(buffer)};
  std::string failure;
  NSWindow* other = nil;
  Class viewClass = Nil;
  bool interactiveChecked = false;
  @autoreleasepool {
    [NSApplication sharedApplication];
    // Check AppKit directly. Virtual machines can have an Aqua session
    // without the accelerated core profile required by GLFW.
    NSOpenGLPixelFormatAttribute attrs[] = {
        NSOpenGLPFAAccelerated, NSOpenGLPFADoubleBuffer, NSOpenGLPFAOpenGLProfile,
        NSOpenGLProfileVersion3_2Core, 0};
    NSOpenGLPixelFormat* format = [[NSOpenGLPixelFormat alloc] initWithAttributes:attrs];
    NSOpenGLContext* probe = format ? [[NSOpenGLContext alloc] initWithFormat:format
                                                                shareContext:nil] : nil;
    [format release];
    if (!probe) {
      Rprintf("SKIP: AppKit has no accelerated OpenGL 3.2 core context on this host.\n");
      return Rf_ScalarLogical(0);
    }
    [probe release];
    const auto original = [NSApp activationPolicy];
    // Match an RStudio/terminal child process which has no application UI.
    [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
    id originalDelegate = [NSApp delegate];
    NSMenu* originalMenu = [NSApp mainMenu];
    id pressAndHold = [[NSUserDefaults standardUserDefaults]
        objectForKey:@"ApplePressAndHoldEnabled"];
    try {
      rayimgui_session_desc_v1 desc{
          sizeof(desc), RAYIMGUI_HIDDEN, "Input regression", 16, 540, 260};
      check(api->open(&desc, &session, &error) == 0, buffer);
      check([NSApp activationPolicy] == NSApplicationActivationPolicyProhibited,
            "Hidden probe changed activation policy");
      api->close(&session, &error);
      desc.flags = 0;
      check(api->open(&desc, &session, &error) == 0, buffer);
      check([NSApp activationPolicy] == NSApplicationActivationPolicyAccessory,
            "Visible window cannot activate");
      NSWindow* window = nil;
      for (NSWindow* candidate in [NSApp windows]) {
        if ([[candidate title] isEqualToString:@"Input regression"]) {
          window = candidate;
        }
      }
      check(window != nil, "Native window missing");
      viewClass = [[window contentView] class];
      Method method =
          class_getInstanceMethod(viewClass, @selector(interpretKeyEvents:));
      originalInterpret = method_getImplementation(method);
      interpretations = 0;
      class_replaceMethod(viewClass,
                          @selector(interpretKeyEvents:),
                          (IMP)countInterpret,
                          method_getTypeEncoding(method));
      State state;
      uint8_t pixels[16]{};
      rayimgui_image_v1 image{};
      image.struct_size = sizeof(image);
      image.width = 2;
      image.height = 2;
      image.origin = RAYIMGUI_TOP_LEFT;
      image.channels = RAYIMGUI_RGBA;
      image.alpha = RAYIMGUI_OPAQUE;
      image.color_space = RAYIMGUI_DISPLAY_ENCODED;
      image.row_stride = 8;
      image.buffer_length = sizeof(pixels);
      image.version = 1;
      image.pixels = pixels;
      check(api->texture_create(session, &image, &state.texture, &error) == 0, buffer);
      rayimgui_callback_v1 cb{sizeof(cb), 1, draw, &state};
      check(api->register_callback(session, &cb, &callback, &error) == 0, buffer);
      rayimgui_step_v1 step{sizeof(step)};
      auto frame = [&]() {
        check(api->step(session, &step, &error) == 0, buffer);
      };
      auto mouse = [&](NSEventType type, double x, double y) {
        NSEvent* event =
            [NSEvent mouseEventWithType:type
                               location:NSMakePoint(x, NSHeight(window.contentView.bounds) - y)
                          modifierFlags:0
                              timestamp:[NSProcessInfo processInfo].systemUptime
                           windowNumber:window.windowNumber
                                context:nil
                            eventNumber:0
                             clickCount:1
                               pressure:1];
        [window sendEvent:event];
        frame();
      };
      auto click = [&](double x, double y) {
        mouse(NSEventTypeMouseMoved, x, y);
        mouse(NSEventTypeLeftMouseDown, x, y);
        mouse(NSEventTypeLeftMouseUp, x, y);
        frame();
      };
      auto key = [&](NSString* text, unsigned short code, bool down) {
        NSEvent* event =
            [NSEvent keyEventWithType:down ? NSEventTypeKeyDown : NSEventTypeKeyUp
                                   location:NSZeroPoint
                              modifierFlags:0
                                  timestamp:[NSProcessInfo processInfo].systemUptime
                               windowNumber:window.windowNumber
                                    context:nil
                                 characters:text
                charactersIgnoringModifiers:text
                                  isARepeat:NO
                                    keyCode:code];
        // GLFW drains the AppKit queue and establishes the current event.
        [NSApp postEvent:event atStart:NO];
        frame();
      };
      for (int i = 0; i < 4; ++i) {
        frame();
      }
      other = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 64, 64)
                                          styleMask:NSWindowStyleMaskTitled
                                            backing:NSBackingStoreBuffered
                                              defer:NO];
      [other setReleasedWhenClosed:NO];
      [other makeKeyAndOrderFront:nil];
      click(320, 80);
      for (int i = 0; i < 50; ++i) {
        if ([NSApp isActive] && [window isKeyWindow] && step.focused) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        frame();
      }
      interactiveChecked = [NSApp isActive];
      if (interactiveChecked) {
        check([window isKeyWindow] && step.focused, "Click did not focus the GLFW window");
        check(window.firstResponder == window.contentView,
              "GLFW content view did not become first responder");
      }
      // Test Cocoa's viewport text policy even on a runner denied activation.
      NSEvent* held = [NSEvent keyEventWithType:NSEventTypeKeyDown
                                       location:NSZeroPoint
                                  modifierFlags:0
                                      timestamp:0
                                   windowNumber:window.windowNumber
                                        context:nil
                                     characters:@"a"
                    charactersIgnoringModifiers:@"a"
                                      isARepeat:YES
                                        keyCode:0];
      for (int i = 0; i < 20; ++i) {
        [[window contentView] keyDown:held];
      }
      check(interpretations == 0, "Movement keys entered Cocoa text interpretation");
      [[window contentView] keyUp:held];
      frame();
      if (interactiveChecked) {
        click(320, 80);
        key(@"f", 3, true);
        key(@"f", 3, false);
        check(state.presses == 1, "F did not reach viewport input");
        check(!state.text[0], "Viewport shortcut typed into text editor");
        // No idle frame between releasing the mouse and typing the first key.
        mouse(NSEventTypeMouseMoved, 50, 36);
        mouse(NSEventTypeLeftMouseDown, 50, 36);
        mouse(NSEventTypeLeftMouseUp, 50, 36);
        check(state.textActive, "Click missed the ImGui text field");
        key(@"a", 0, true);
        key(@"a", 0, false);
        check(interpretations > 0, "Cocoa did not interpret the first text key");
        check(std::strcmp(state.text, "a") == 0,
              "Click then type did not edit text field");
        key(@"f", 3, true);
        key(@"f", 3, false);
        check(state.presses == 1 && std::strcmp(state.text, "af") == 0,
              "Text editing leaked F into viewport");
        // Numeric drags and checkboxes work independently of viewport focus.
        mouse(NSEventTypeMouseMoved, 50, 59);
        mouse(NSEventTypeLeftMouseDown, 50, 59);
        mouse(NSEventTypeLeftMouseDragged, 90, 59);
        mouse(NSEventTypeLeftMouseDragged, 120, 59);
        mouse(NSEventTypeLeftMouseUp, 120, 59);
        check(state.number > 2026, "Numeric date field did not drag");
        click(16, 81);
        check(state.fast == 1, "Fast checkbox did not toggle");
        click(320, 80);
        const auto before = interpretations;
        key(@"f", 3, true);
        key(@"f", 3, false);
        check(interpretations == before && state.presses == 2 &&
                  std::strcmp(state.text, "af") == 0,
              "Viewport shortcut entered text input after leaving the editor");
      } else {
        Rprintf(
            "SKIP: runner denied foreground activation; native click/type checks require an interactive desktop.\n");
      }
      class_replaceMethod(
          viewClass, @selector(interpretKeyEvents:), originalInterpret, "v@:@");
      viewClass = Nil;
      api->close(&session, &error);
      check([NSApp activationPolicy] == NSApplicationActivationPolicyProhibited,
            "Close did not restore activation policy");
      check([NSApp delegate] == originalDelegate && [NSApp mainMenu] == originalMenu,
            "Host delegate/menu changed");
      check([[NSUserDefaults standardUserDefaults]
                objectForKey:@"ApplePressAndHoldEnabled"] == pressAndHold,
            "Host keyboard preferences changed");
    } catch (const std::exception& e) {
      failure = e.what();
    }
    if (viewClass) {
      class_replaceMethod(
          viewClass, @selector(interpretKeyEvents:), originalInterpret, "v@:@");
    }
    if (session) {
      api->close(&session, nullptr);
    }
    if (other) {
      [other close];
      [other release];
    }
    [NSApp setActivationPolicy:original];
  }
  if (!failure.empty()) {
    Rf_error("Cocoa input: %s", failure.c_str());
  }
  Rprintf(
      "PASS: hidden/visible activation policy, restoration, host preferences, and movement text suppression\n");
  if (interactiveChecked) {
    Rprintf("PASS: Cocoa click, immediate text entry, viewport shortcuts, drag and toggle\n");
  }
  return Rf_ScalarLogical(interactiveChecked);
}
