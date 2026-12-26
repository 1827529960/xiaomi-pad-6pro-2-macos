#!/usr/bin/env python3
"""Host checks of package/LiuqinSleep.h (the pins while the system sleeps, the power key's hold) and package/LidClamshell.h's lid messages and backlight."""
import os
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MAIN = r"""
#include <stdio.h>
#include <stdlib.h>
#include "LiuqinSleep.h"
#include "LidClamshell.h"
static unsigned checks;
static void check(bool ok, const char *what) {++checks; if (!ok) {fprintf(stderr, "FAIL: %s\n", what); exit(1);}}
// The presses macOS sees for a key held from 1000 to `up`, looked at every `step`: how long the reported one lasts, and how many there are.
static void press(uint64_t up, uint64_t step, uint64_t *length, unsigned *count) {
    uint64_t until = 0, began = 0;
    bool reported = false;
    *length = 0; *count = 0;
    for (uint64_t now = 0; now < 5000; now += step) {
        const bool next = lq_power_key_hold(now >= 1000 && now < up, reported, now, 420, &until);
        if (next && !reported) {began = now; ++*count;}
        if (!next && reported) *length = now - began;
        reported = next;
    }
    check(!reported && !until, "the key comes up");
}
int main(void) {
    unsigned usable = 0;
    for (uint32_t pin = 0; pin < 400; ++pin) {
        const bool secure = (pin >= 28 && pin <= 31) || (pin >= 36 && pin <= 39);
        check(lq_sleep_pin_usable(pin) == (pin < 210 && !secure), "secure and absent pins are never touched");
        usable += lq_sleep_pin_usable(pin);
        for (uint32_t cfg = 0; cfg < 256; ++cfg)
            check(lq_sleep_pin_masked(pin, cfg) == (pin != 10 && pin < 210 && !secure && (cfg & 1) && cfg >> 5 == 3),
                  "enabled interrupts of this processor go off, the lid's stays");
    }
    check(usable == 202, "eight secure pins");
    for (uint32_t cfg = 0; cfg < 4096; ++cfg) {
        const uint32_t shut = lq_sleep_lid_cfg(cfg, true), open = lq_sleep_lid_cfg(cfg, false);
        check((shut & 0xff) == 0x72, "closed: high level, to this processor, not yet enabled");
        check((open & 0xff) == 0x7e, "open: both edges, to this processor, not yet enabled");
        check((shut & ~0xffu) == (cfg & ~0xffu) && (open & ~0xffu) == (cfg & ~0xffu), "the other bits stay");
    }
    for (uint64_t step = 1; step <= 50; ++step)
        for (uint64_t up = 1050; up < 3000; up += 37) {
            uint64_t length; unsigned count;
            press(up, step, &length, &count);
            check(count == 1, "one press is reported once");
            check(length >= 420 && length >= up - 1000 - step, "a short press lasts long enough for loginwindow, a long one as long as it is");
            check(length <= (up - 1000 > 420 ? up - 1000 : 420) + 2 * step, "and not longer");
        }
    struct lid_clamshell lid = LID_CLAMSHELL_INIT;
    check(lid_clamshell_step(&lid, false) == LidClamshellNone, "an open lid at the start is not told");
    check(lid_clamshell_step(&lid, true) == LidClamshellClosed && lid_clamshell_step(&lid, true) == LidClamshellNone, "closed, told once");
    check(lid_clamshell_step(&lid, false) == LidClamshellOpened && lid_clamshell_step(&lid, false) == LidClamshellNone, "opened, told once");
    struct lid_clamshell shut = LID_CLAMSHELL_INIT;
    check(lid_clamshell_step(&shut, true) == LidClamshellClosed, "a closed lid at the start is told");
    // The ninth start: the display asked for darkness and, 3.5 s later, for light, 26 s before the system said that it was awake.
    check(lid_backlight_relit(0, 2047, true, false), "light asked for after darkness ends the hold of a sleep not reached");
    check(!lid_backlight_relit(2047, 1800, true, false), "a level that follows another lit one does not");
    check(!lid_backlight_relit(2047, 0, true, false) && !lid_backlight_relit(0, 0, true, false), "darkness does not");
    check(!lid_backlight_relit(0, 2047, false, false), "nothing is held while the system is awake");
    check(!lid_backlight_relit(0, 2047, true, true), "a wake that waits for the display is left alone");
    printf("sleep: PASS (%u checks)\n", checks);
    return 0;
}
"""
with tempfile.TemporaryDirectory() as folder:
    source = Path(folder) / 'main.c'
    source.write_text(MAIN)
    subprocess.run([os.environ.get('CC') or 'cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined', '-I',
                    str(ROOT / 'package'), str(source), '-o', folder + '/t'], check=True)
    subprocess.run([folder + '/t'], check=True)
