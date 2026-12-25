// SPDX-License-Identifier: BSD-2-Clause-Patent
// usb=4: what the Metal plugin says about itself, as lines of the kernel log. It tells the driver every step it reaches and why a device
// failed, and the driver only keeps them in memory (NativeAdrenoPublish.cpp): without a desktop nobody could read them.
#include <IOKit/IOLib.h>
#include <kern/thread.h>
#include <pexpert/pexpert.h>
#include "NativeAdrenoPluginReports.inc"   // NativeAdrenoMetalDiag and NativeAdrenoClientText, cut out of that file by the build script

extern "C" NativeAdrenoMetalDiag native_adreno_metal_diag;
extern "C" NativeAdrenoClientText native_adreno_client_text[8];

namespace {
struct Line {char last[64], shown[64];};

// The text arrives one character at a time: it is whole once two looks agree.
void show(const char *who, const char *text, Line &line)
{
    char now[sizeof line.last];
    strlcpy(now, text, sizeof now);
    if (now[0] && !strcmp(now, line.last) && strcmp(now, line.shown)) {
        IOLog("LIUQIN METAL: %s: %s\n", who, now);
        strlcpy(line.shown, now, sizeof line.shown);
    }
    strlcpy(line.last, now, sizeof line.last);
}

void watch(void *, wait_result_t)
{
    static Line lines[2 + 8];
    const NativeAdrenoMetalDiag &diag = native_adreno_metal_diag;
    constexpr uint32_t Kept = sizeof diag.marks / sizeof diag.marks[0];
    for (uint32_t seen = 0;; IOSleep(100)) {
        const uint32_t total = diag.marks_total;
        if (total - seen > Kept) {
            IOLog("LIUQIN METAL: %u steps not shown\n", total - seen - Kept);
            seen = total - Kept;
        }
        for (; seen != total; ++seen) IOLog("LIUQIN METAL: plugin step %04x\n", diag.marks[seen % Kept]);
        show("plugin", diag.report, lines[0]);
        show("WindowServer", diag.report2, lines[1]);
        for (unsigned i = 0; i < 8; ++i) show(native_adreno_client_text[i].name, native_adreno_client_text[i].text, lines[2 + i]);
    }
}
} // namespace

extern "C" void liuqin_metal_log_start(void)
{
    unsigned usb = 0;
    thread_t thread;
    if (!PE_parse_boot_argn("usb", &usb, sizeof(usb)) || usb != 4) return;
    if (kernel_thread_start(watch, nullptr, &thread) == KERN_SUCCESS) thread_deallocate(thread);
}
