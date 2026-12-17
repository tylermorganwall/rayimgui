// Window-session activation for R processes without a Dock icon or menu bar.
#import <Cocoa/Cocoa.h>

static BOOL changedActivationPolicy = NO;

int rayimgui_cocoa_prepare(void) {
  @autoreleasepool {
    if ([NSApp activationPolicy] != NSApplicationActivationPolicyProhibited) {
      return 1;
    }
    changedActivationPolicy =
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    return changedActivationPolicy;
  }
}

void rayimgui_cocoa_restore(void) {
  @autoreleasepool {
    // Restore only our own change, and leave subsequent host changes alone.
    if (changedActivationPolicy &&
        [NSApp activationPolicy] == NSApplicationActivationPolicyAccessory) {
      [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
    }
    changedActivationPolicy = NO;
  }
}
