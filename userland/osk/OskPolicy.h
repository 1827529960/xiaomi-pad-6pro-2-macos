// SPDX-License-Identifier: BSD-2-Clause-Patent
// From yzddmr6/onepluspad-2pro-macos userland/osk (c5dee36).
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

// Policy for automatically showing macOS's Accessibility Keyboard when neither
// the magnetic cover nor an external physical keyboard is attached.
enum OskAction {
    OSK_NONE = 0,
    OSK_SHOW = 1,
    OSK_HIDE = 2,
};

typedef struct {
    bool initialized;
    bool coverAttached;
    unsigned externalCount;
    bool lastHasKeyboard;
} OskPolicy;

typedef struct {
    enum OskAction action;
    bool hasKeyboard;
    const char *reason;
} OskDecision;

static inline void osk_init(OskPolicy *p) {
    memset(p, 0, sizeof(*p));
}

static inline bool osk_streq(const char *a, const char *b) {
    return a && b && strcmp(a, b) == 0;
}

// USB HID Usage Tables 1.4: Generic Desktop Page (0x01), Keyboard (0x06).
#define OSK_HID_PAGE_GENERIC_DESKTOP 0x01u
#define OSK_HID_USAGE_GD_KEYBOARD 0x06u

// Classify an IOHIDDevice as an external physical keyboard. The keyboard of the tablet's own cover stays published while the
// cover is off (package/KeyboardCover.cpp) and does not say Built-In, so its class tells it apart; whether the cover is on is its
// property OSK_COVER_KEY instead. Software keyboards must not hide the on-screen keyboard, and composite non-keyboard HID devices
// (BLE styluses, mice, gamepads or consumer remotes, whose PrimaryUsage is not Generic Desktop / Keyboard) must not either just
// because they carry a secondary keyboard collection in DeviceUsagePairs.
#define OSK_COVER_CLASS "ShengKeyboardCover"
#define OSK_COVER_KEY "keyboard-cover-attached"
static inline bool osk_is_external_keyboard(bool builtIn,
                                            const char *ioClass,
                                            const char *transport,
                                            uint32_t primaryUsagePage,
                                            uint32_t primaryUsage) {
    if (builtIn || osk_streq(ioClass, OSK_COVER_CLASS)) return false;
    if (primaryUsagePage != OSK_HID_PAGE_GENERIC_DESKTOP || primaryUsage != OSK_HID_USAGE_GD_KEYBOARD) return false;
    return !osk_streq(transport, "Virtual");
}

// Without a physical keyboard the on-screen keyboard is the only way to type, at the login window too, so it comes
// back whenever it is closed. With one, it hides when the keyboard arrives and is otherwise the user's to open.
static inline OskDecision osk_evaluate(OskPolicy *p,
                                       bool coverAttached,
                                       unsigned externalCount,
                                       bool oskEnabled,
                                       bool switchControlActive) {
    p->coverAttached = coverAttached;
    p->externalCount = externalCount;
    const bool hasKeyboard = coverAttached || externalCount > 0;
    OskDecision out = {OSK_NONE, hasKeyboard, "unchanged"};
    const bool wasInit = p->initialized;
    const bool changed = !wasInit || (hasKeyboard != p->lastHasKeyboard);
    p->initialized = true;
    p->lastHasKeyboard = hasKeyboard;

    // Never interfere when Switch Control is active.
    if (switchControlActive) {
        if (changed) out.reason = "switch-control-active";
        return out;
    }

    if (!hasKeyboard) {
        if (oskEnabled) {
            if (changed) out.reason = wasInit ? "already-shown" : "startup-already-shown";
            return out;
        }
        out.action = OSK_SHOW;
        out.reason = !wasInit ? "startup-no-keyboard" : changed ? "keyboard-removed" : "closed-without-keyboard";
        return out;
    }

    if (!changed) return out;
    if (!oskEnabled) {
        out.reason = wasInit ? "already-hidden" : "startup-already-hidden";
        return out;
    }
    out.action = OSK_HIDE;
    out.reason = wasInit ? "keyboard-present" : "startup-keyboard-present";
    return out;
}

#ifdef __cplusplus
}
#endif
