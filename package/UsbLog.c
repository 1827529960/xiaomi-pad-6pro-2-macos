// SPDX-License-Identifier: BSD-2-Clause-Patent
// usb=4: the kernel's messages on a serial port of the USB cable, in place of Apple's USB stack, for starts that stop before anything on
// the tablet can show its log. UsbProbe.cpp starts it once the controller has power, clocks and its PHY; the USB side is
// drivers/QcomXnuUsbDebug (polled, no interrupts), and UsbLogSession.h says what goes over the port.
#include <IOKit/IOLib.h>
#include <kern/processor.h>
#include <kern/thread.h>
#include "UsbLog.h"
#include "UsbLogSession.h"

enum {Cpus = 8, Pollers = 2, PollMs = 2};

extern struct usb_log_messages *msgbufp;
extern char boot_progress_panic_text[2048] __attribute__((weak_import));
extern int boot_reset_bootloader(char *, unsigned) __attribute__((weak_import));

static uint8_t port_context[DWC3_CONTEXT_BYTES] __attribute__((aligned(DWC3_CONTEXT_ALIGNMENT)));
static struct usb_log session;
static unsigned session_busy;

static uint32_t port_read(void *core, uint32_t offset) {return ((volatile uint32_t *)core)[offset / 4];}
static void port_write(void *core, uint32_t offset, uint32_t value) {
    ((volatile uint32_t *)core)[offset / 4] = value;
    __asm__ volatile("dsb sy" ::: "memory");
}
static void port_delay(void *core, uint32_t us) {(void)core; IODelay(us);}
static void port_barrier(void *core) {(void)core; __asm__ volatile("dsb sy" ::: "memory");}
// Written back before the controller reads, dropped before the CPU does: right whether or not the bus is coherent for this master.
static void port_sync(void *core, void *cpu, size_t bytes, enum dwc3_sync_direction direction) {
    (void)core; (void)direction;
    const uintptr_t end = (uintptr_t)cpu + bytes;
    __asm__ volatile("dsb sy" ::: "memory");
    for (uintptr_t at = (uintptr_t)cpu & ~(uintptr_t)63; at < end; at += 64) __asm__ volatile("dc civac, %0" :: "r"(at) : "memory");
    __asm__ volatile("dsb sy" ::: "memory");
}

// Two threads on two CPUs take turns. A panic stops one CPU with its interrupts masked, and a thread that went to sleep there never
// wakes: its timer is that CPU's. The other thread then still sends what the panic said.
static void poller(void *cpu, wait_result_t result) {
    (void)result;
    thread_set_thread_name(current_thread(), "liuqin_usb_log");
    thread_bind(cpu_to_processor((int)(uintptr_t)cpu));
    for (;;) {
        IOSleep(PollMs);
        if (__atomic_exchange_n(&session_busy, 1u, __ATOMIC_ACQUIRE)) continue;
        usb_log_poll(&session);
        __atomic_store_n(&session_busy, 0u, __ATOMIC_RELEASE);
    }
}

void liuqin_usb_log_start(volatile uint32_t *core, void *dma, uint64_t dma_address) {
    static const struct dwc3_identity identity = {0x1209, 0x0001, "UniXNU", "liuqin kernel log", "LIUQINLOG"};
    const struct dwc3_platform platform = {(void *)(uintptr_t)core, port_read, port_write, port_delay, port_sync, port_barrier, NULL};
    session.port = (struct dwc3 *)(void *)port_context;
    session.messages = &msgbufp;
    if (&boot_progress_panic_text) {session.panic_text = boot_progress_panic_text; session.panic_room = sizeof boot_progress_panic_text;}
    if (&boot_reset_bootloader) session.restart = boot_reset_bootloader;
    int rc = dwc3_init(port_context, sizeof port_context, &platform, &identity, dma, dma_address, UsbLogDmaBytes);
    if (!rc) rc = dwc3_start(session.port);
    unsigned started = 0;
    for (int cpu = 0; !rc && cpu < Cpus && started < Pollers; ++cpu) {
        const processor_t p = cpu_to_processor(cpu);
        thread_t thread;
        // A thread bound to a CPU that is not up would never run.
        if (p == PROCESSOR_NULL || p->state < PROCESSOR_IDLE ||
            kernel_thread_start(poller, (void *)(uintptr_t)cpu, &thread) != KERN_SUCCESS) continue;
        thread_deallocate(thread);
        ++started;
    }
    IOLog("[usb log] controller %08x, start %d, %u threads\n", core[0xc120 / 4], rc, started);
}
