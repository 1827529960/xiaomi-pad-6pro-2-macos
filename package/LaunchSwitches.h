/* SPDX-License-Identifier: MIT */
/* Whether launchd's list of switched-off services (disabled.plist) already has what the start-up policy asks for: shared by
 * BootWatchdogPolicy.c and scripts/check-launch-switches.py. macOS keeps the owner's own choices in that file, Remote Login among them;
 * writing it anew at every start undid them. */
#ifndef LAUNCH_SWITCHES_H
#define LAUNCH_SWITCHES_H

#ifdef KERNEL
#include <sys/systm.h>
#else
#include <string.h>
#endif

static inline const char *launch_switches_find(const char *at, const char *end, const char *what, size_t length) {
    for (; at < end && (size_t)(end - at) >= length; ++at)
        if (!memcmp(at, what, length)) return at;
    return 0;
}

/* `want` is the policy's own text, <key>label</key><true/>... without spaces; `have` the file, `length` bytes, as launchd wrote it. */
static inline int launch_switches_kept(const char *have, size_t length, const char *want) {
    const char *const end = have + length, *const stop = want + strlen(want);
    if (length < 5 || memcmp(have, "<?xml", 5) || !launch_switches_find(have, end, "</plist>", 8)) return 0;
    for (const char *key = want; (key = launch_switches_find(key, stop, "<key>", 5));) {
        const char *value = launch_switches_find(key, stop, "</key>", 6);
        if (!value) return 0;
        value += 6;
        const char *at = launch_switches_find(have, end, key, (size_t)(value - key));
        if (!at) return 0;
        at += value - key;
        while (at < end && (*at == ' ' || *at == '\t' || *at == '\n' || *at == '\r')) ++at;
        const char *close = launch_switches_find(value, stop, "/>", 2);
        if (!close) return 0;
        const size_t size = (size_t)(close + 2 - value);
        if ((size_t)(end - at) < size || memcmp(at, value, size)) return 0;
        key = value;
    }
    return 1;
}

#endif
