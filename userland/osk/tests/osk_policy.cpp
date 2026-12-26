// SPDX-License-Identifier: BSD-2-Clause-Patent
// Host tests for unixnu-osk automatic Accessibility Keyboard policy and HID keyboard classification.
#include "../OskPolicy.h"
#include <cassert>
#include <cstdio>
#include <cstring>

static void testDeviceClassification() {
    const char *const usb = "AppleUserHIDDevice";
    // Non-keyboard HID devices and boundary usages are ignored.
    assert(!osk_is_external_keyboard(false, usb, "USB", 1u, 2u));
    assert(!osk_is_external_keyboard(false, usb, "USB", 0u, 0u));
    assert(!osk_is_external_keyboard(false, usb, "USB", 0u, 6u));
    assert(!osk_is_external_keyboard(false, usb, "USB", 1u, 0u));
    assert(!osk_is_external_keyboard(false, usb, "USB", 1u, 7u));   // Keypad (not Keyboard)
    assert(!osk_is_external_keyboard(false, usb, "USB", 2u, 6u));   // Non-Generic-Desktop page
    assert(!osk_is_external_keyboard(false, usb, "USB", 6u, 1u));   // Swapped page/usage

    // The tablet's own cover, published whether it is on or off and without Built-In, never counts as external.
    assert(!osk_is_external_keyboard(false, "ShengKeyboardCover", "I2C", 1u, 6u));
    assert(!osk_is_external_keyboard(false, "ShengKeyboardCover", "", 1u, 6u));
    // Built-In wins over transport.
    assert(!osk_is_external_keyboard(true, usb, "SPI", 1u, 6u));
    assert(!osk_is_external_keyboard(true, usb, "Bluetooth", 1u, 6u));
    // Software/virtual keyboards never suppress OSK.
    assert(!osk_is_external_keyboard(false, usb, "Virtual", 1u, 6u));

    // Mice, pointers, gamepads, consumer remotes, digitizers.
    assert(!osk_is_external_keyboard(false, usb, "Bluetooth Low Energy", 1u, 2u));
    assert(!osk_is_external_keyboard(false, usb, "Bluetooth Low Energy", 1u, 1u));
    assert(!osk_is_external_keyboard(false, usb, "Bluetooth", 1u, 5u));
    assert(!osk_is_external_keyboard(false, usb, "Bluetooth Low Energy", 12u, 1u));
    assert(!osk_is_external_keyboard(false, usb, "USB", 13u, 2u));

    // Real external USB and Bluetooth keyboards count; a missing class name or transport does not hide them.
    assert(osk_is_external_keyboard(false, usb, "USB", 1u, 6u));
    assert(osk_is_external_keyboard(false, usb, "Bluetooth Low Energy", 1u, 6u));
    assert(osk_is_external_keyboard(false, "", "", 1u, 6u));
}

static void testStartupAndCoverTransitions() {
    // Boot with cover attached and seeded OSK enabled -> hides OSK immediately.
    OskPolicy p;
    osk_init(&p);
    OskDecision d = osk_evaluate(&p, true, 0, true, false);
    assert(d.action == OSK_HIDE && d.hasKeyboard);
    assert(std::strcmp(d.reason, "startup-keyboard-present") == 0);

    // Duplicate attached notification does not override manual user toggle (user opened OSK manually).
    d = osk_evaluate(&p, true, 0, true, false);
    assert(d.action == OSK_NONE && std::strcmp(d.reason, "unchanged") == 0);

    // Cover detaches while OSK is currently off -> shows OSK.
    d = osk_evaluate(&p, false, 0, false, false);
    assert(d.action == OSK_SHOW && !d.hasKeyboard);
    assert(std::strcmp(d.reason, "keyboard-removed") == 0);

    // Closed by the user with no physical keyboard -> shown again (the only way to type, also at the login window).
    d = osk_evaluate(&p, false, 0, false, false);
    assert(d.action == OSK_SHOW && !d.hasKeyboard);
    assert(std::strcmp(d.reason, "closed-without-keyboard") == 0);

    // The OSK reported on again after that -> nothing to do.
    d = osk_evaluate(&p, false, 0, true, false);
    assert(d.action == OSK_NONE && std::strcmp(d.reason, "unchanged") == 0);

    // Cover re-attaches while OSK is on -> hides OSK.
    d = osk_evaluate(&p, true, 0, true, false);
    assert(d.action == OSK_HIDE && d.hasKeyboard);
    assert(std::strcmp(d.reason, "keyboard-present") == 0);

    // Boot with no cover and OSK off -> shows OSK on startup.
    osk_init(&p);
    d = osk_evaluate(&p, false, 0, false, false);
    assert(d.action == OSK_SHOW && !d.hasKeyboard);
    assert(std::strcmp(d.reason, "startup-no-keyboard") == 0);

    // Boot with no cover and OSK already on -> leaves it alone.
    osk_init(&p);
    d = osk_evaluate(&p, false, 0, true, false);
    assert(d.action == OSK_NONE && !d.hasKeyboard);
    assert(std::strcmp(d.reason, "startup-already-shown") == 0);
}

static void testExternalKeyboardInteraction() {
    OskPolicy p;
    osk_init(&p);

    // Start detached with no external keyboard -> OSK shown.
    OskDecision d = osk_evaluate(&p, false, 0, false, false);
    assert(d.action == OSK_SHOW);

    // Plug in USB keyboard -> hides OSK.
    d = osk_evaluate(&p, false, 1, true, false);
    assert(d.action == OSK_HIDE && d.hasKeyboard);

    // Attach cover while USB keyboard is still plugged -> still has keyboard, no-op.
    d = osk_evaluate(&p, true, 1, false, false);
    assert(d.action == OSK_NONE && d.hasKeyboard);

    // Detach cover while USB keyboard remains plugged -> stays hidden!
    d = osk_evaluate(&p, false, 1, false, false);
    assert(d.action == OSK_NONE && d.hasKeyboard);

    // With a keyboard, closing the OSK and opening it by hand are both left alone.
    d = osk_evaluate(&p, false, 1, true, false);
    assert(d.action == OSK_NONE && d.hasKeyboard);
    d = osk_evaluate(&p, false, 1, false, false);
    assert(d.action == OSK_NONE && d.hasKeyboard);

    // Unplug USB keyboard with cover detached -> shows OSK.
    d = osk_evaluate(&p, false, 0, false, false);
    assert(d.action == OSK_SHOW && !d.hasKeyboard);
}

static void testSwitchControl() {
    // Switch Control must never be clobbered on startup, attach, or detach.
    OskPolicy p;
    osk_init(&p);
    OskDecision d = osk_evaluate(&p, false, 0, false, true);
    assert(d.action == OSK_NONE && std::strcmp(d.reason, "switch-control-active") == 0);
    d = osk_evaluate(&p, true, 0, true, true);
    assert(d.action == OSK_NONE && std::strcmp(d.reason, "switch-control-active") == 0);

    // Once Switch Control is turned off, subsequent keyboard transitions resume normal OSK handling.
    d = osk_evaluate(&p, false, 0, false, false);
    assert(d.action == OSK_SHOW && std::strcmp(d.reason, "keyboard-removed") == 0);
}

int main() {
    testDeviceClassification();
    testStartupAndCoverTransitions();
    testExternalKeyboardInteraction();
    testSwitchControl();
    std::puts("osk policy PASS");
    return 0;
}
