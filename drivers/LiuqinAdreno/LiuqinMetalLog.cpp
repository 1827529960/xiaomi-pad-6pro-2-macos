// SPDX-License-Identifier: BSD-2-Clause-Patent
// usb=4: what the Metal plugin says about itself, as lines of the kernel log. It tells the driver every step it reaches and why a device
// failed, and the driver only keeps them in memory (NativeAdrenoPublish.cpp): without a desktop nobody could read them.
#include <IOKit/IOLib.h>
#include <kern/thread.h>
#include <pexpert/pexpert.h>
#include "NativeAdrenoPluginReports.inc"   // NativeAdrenoMetalDiag and NativeAdrenoClientText, cut out of that file by the build script

extern "C" NativeAdrenoMetalDiag native_adreno_metal_diag;
extern "C" NativeAdrenoClientText native_adreno_client_text[8];
extern "C" volatile uint32_t native_liuqin_gpu_stats[8], native_gpu_dcvs[15];   // PongAdrenoPlatform.cpp
extern "C" volatile uint32_t native_cpufreq_gov[9] __attribute__((weak_import));   // CpuFreqProbe.cpp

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
    uint32_t frameSteps = 0, atSpeed = 0, speeds = 0;
    for (uint32_t seen = 0, looks = 0;; IOSleep(100)) {
        const uint32_t total = diag.marks_total;
        if (total - seen > Kept) {
            IOLog("LIUQIN METAL: %u steps not shown\n", total - seen - Kept);
            seen = total - Kept;
        }
        for (; seen != total; ++seen) {
            // Two steps come with every frame (GpuScanoutClient.h): offered and copied. The first few show the path, the rest are noise.
            const uint32_t step = diag.marks[seen % Kept];
            if ((step == 0x6730 || step == 0x6731) && ++frameSteps > 8) continue;
            IOLog("LIUQIN METAL: plugin step %04x\n", step);
        }
        // Every two seconds in which frames came: at what clock and how busy the GPU ran, to read the frame times by.
        if (++looks >= 20) {
            looks = 0;
            if (total != atSpeed) IOLog("LIUQIN METAL: gpu %u MHz, mean %u MHz, busy %u%%, %u level changes, %u refused\n",
                                        native_liuqin_gpu_stats[4], native_gpu_dcvs[5], native_gpu_dcvs[4], native_gpu_dcvs[2],
                                        native_gpu_dcvs[3]);
            // The processor's three clusters, over the last ten seconds: what they draw follows the clock they are held at.
            const volatile uint32_t *cpu = &native_cpufreq_gov ? native_cpufreq_gov : nullptr;
            if (total != atSpeed && cpu && ++speeds % 5 == 0)
                IOLog("LIUQIN METAL: cpu mean %u, %u, %u MHz, busiest core %u%%, %u%%, %u%%\n", cpu[1], cpu[4], cpu[7], cpu[2], cpu[5], cpu[8]);
            atSpeed = total;
        }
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
