// SPDX-License-Identifier: BSD-2-Clause-Patent
// Starts en0 (ShengEthernet.cpp) at the point where this tablet's macOS needs it: after the BSD layer is there and the first round of
// matching is over, and before WindowServer, whose TimeSync clock takes its identity from en0's address. The kernel calls the entry
// at the end of its network start-up (patches/xnu-12377/liuqin-desktop-diag.patch, boot argument ethernet=1), which must not wait.
#include <IOKit/IOLib.h>
#include <IOKit/IOPlatformExpert.h>
#include <IOKit/IOService.h>
#include <kern/thread.h>

extern "C" void sheng_ethernet_probe(void);
extern "C" volatile int sheng_ethernet_state;

namespace {
void worker(void *, wait_result_t)
{
    mach_timespec_t timeout = {30, 0};
    IOService *bsd = IOService::waitForService(IOService::resourceMatching("IOBSD"), &timeout);
    IOService *platform = IOService::getPlatform();
    const IOReturn quiet = platform ? platform->waitQuiet(30ULL * NSEC_PER_SEC) : kIOReturnNotReady;
    IOLog("LIUQIN ETHERNET: BSD %s, first matching %s (%x)\n", bsd ? "ready" : "not ready after 30 s",
          quiet == kIOReturnSuccess ? "finished" : "still busy", quiet);
    sheng_ethernet_probe();
    for (unsigned waited = 0; !sheng_ethernet_state && waited < 30000; waited += 100) IOSleep(100);
    IOLog("LIUQIN ETHERNET: en0 controller %s (%d)\n", sheng_ethernet_state == 1 ? "started" : "NOT started", sheng_ethernet_state);
    thread_terminate(current_thread());
}
}  // namespace

extern "C" void liuqin_identity_ethernet_start(void)
{
    thread_t thread = nullptr;
    if (kernel_thread_start(worker, nullptr, &thread) == KERN_SUCCESS) thread_deallocate(thread);
    else IOLog("LIUQIN ETHERNET: no thread for en0\n");
}
