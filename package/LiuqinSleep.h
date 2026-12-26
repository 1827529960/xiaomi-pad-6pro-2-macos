// SPDX-License-Identifier: BSD-2-Clause-Patent
// What wakes the tablet from macOS's system sleep, and what macOS is told about the power key: the logic LiuqinSleep.cpp and
// ButtonProbe.cpp apply. No register access here: scripts/check-sleep.py compiles it on a host.
// The tablet's facts (its own Android devicetree, sm8475-xiaomi-liuqin.dts, and jcs66/unixnu-liuqin-ipados27, whose power key wake ran
// on this model): the lid's hall sensor is TLMM GPIO 10, low while the cover is closed; pins 28-31 and 36-39 belong to secure software
// and any access to them aborts; the pins share SPI 208 and the power key arrives on the SPMI arbiter's SPI 481.
#ifndef LIUQIN_SLEEP_H
#define LIUQIN_SLEEP_H
#include <stdint.h>
#ifndef __cplusplus
#include <stdbool.h>
#endif

#define LQ_SLEEP_PINS 210u
#define LQ_SLEEP_LID_PIN 10u
#define LQ_SLEEP_PIN_INTID (32u + 208u)
#define LQ_SLEEP_POWER_INTID (32u + 481u)
// A pin's INTR_CFG: bit 0 enable, 1 polarity high, 3:2 detection (0 level, 3 both edges), 4 raw status, 7:5 target (3 this processor).
#define LQ_SLEEP_CFG_MASK 0xffu
#define LQ_SLEEP_CFG_LID (3u << 5 | 1u << 4 | 1u << 1)

static inline bool lq_sleep_pin_usable(uint32_t pin)
{
    return pin < LQ_SLEEP_PINS && !(pin >= 28 && pin <= 31) && !(pin >= 36 && pin <= 39);
}

// Whether the pin's interrupt is turned off while asleep: every enabled one of this processor, so that only the lid raises the line.
static inline bool lq_sleep_pin_masked(uint32_t pin, uint32_t cfg)
{
    return pin != LQ_SLEEP_LID_PIN && lq_sleep_pin_usable(pin) && (cfg & 1u) && ((cfg >> 5) & 7u) == 3u;
}

// The lid pin's INTR_CFG while asleep, still disabled (bit 0). Closed: high level, so that a lid opened before the wait began counts.
// Open: both edges, so that it wakes when it is opened after being closed.
static inline uint32_t lq_sleep_lid_cfg(uint32_t cfg, bool closed)
{
    return (cfg & ~LQ_SLEEP_CFG_MASK) | LQ_SLEEP_CFG_LID | (closed ? 0u : 3u << 2);
}

// The power key as reported to macOS. Its loginwindow ignores a press shorter than 350 ms, so a short one is held for `hold` ticks.
// *until: when the reported press may end, 0 without one.
static inline bool lq_power_key_hold(bool pressed, bool reported, uint64_t now, uint64_t hold, uint64_t *until)
{
    if (pressed) {
        if (!reported) *until = now + hold;
        return true;
    }
    if (*until && now < *until) return true;
    *until = 0;
    return false;
}
#endif
