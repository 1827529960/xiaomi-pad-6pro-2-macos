// SPDX-License-Identifier: BSD-2-Clause-Patent
// From yzddmr6/onepluspad-2pro-macos userland/osk (0.16.0, 99d7077).
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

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

// The touch keyboard's application, as far as it has been heard of.
enum OskTouchKeyboard {
    OSK_TOUCH_ABSENT,    // the system starts it only when a text first has the focus, so the daemon does
    OSK_TOUCH_STARTING,
    OSK_TOUCH_THERE,     // its HID device is
    OSK_TOUCH_FAILED,    // until its device is there after all
};

static inline bool osk_starts_touch(enum OskTouchKeyboard *touch, bool wanted) {
    if (!wanted || *touch != OSK_TOUCH_ABSENT) return false;
    *touch = OSK_TOUCH_STARTING;
    return true;
}

typedef struct {
    bool switchControl;  // it draws a keyboard of its own
    bool keyboard;       // the cover's or an external one
    bool loginOrLocked;  // no input method runs there, the system's keyboard does
    enum OskTouchKeyboard touchKeyboard;
} OskFacts;

enum OskState { OSK_LEAVE, OSK_ON, OSK_OFF };

typedef struct {
    enum OskState touch;   // TouchKeyboard.m
    enum OskState system;  // the Accessibility Keyboard
} OskTarget;

static inline OskTarget osk_target(OskFacts now) {
    OskTarget target = {OSK_LEAVE, OSK_LEAVE};
    if (now.switchControl) return target;
    if (now.keyboard) {
        target.touch = target.system = OSK_OFF;
    } else {
        if (!now.loginOrLocked) target.touch = OSK_ON;
        // Not while ours is starting: the system's would stand on the desktop after every login.
        target.system = now.loginOrLocked || now.touchKeyboard == OSK_TOUCH_FAILED ? OSK_ON : OSK_OFF;
    }
    return target;
}

// Whether the system's keyboard has to be switched. Where it is the only way to type it comes back whenever it is closed;
// otherwise it is closed once and is then the user's to open. LAST is what was wanted before.
static inline bool osk_switches(enum OskState *last, enum OskState wanted, bool enabled) {
    const bool changed = wanted != *last;
    *last = wanted;
    return wanted == OSK_ON ? !enabled : wanted == OSK_OFF && enabled && changed;
}

#ifdef __cplusplus
}
#endif
