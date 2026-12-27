#!/usr/bin/env python3
"""Host check of the start screen: what BootScreen.h draws, how the kernel goes on where the firmware stopped, and when the display
driver's own methods (patches/gopframebuffer/0003) let macOS have the panel.

--preview FILE writes what the code itself drew, turned the way the tablet is held (needs Pillow)."""
import argparse
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SCREEN = ROOT / 'firmware/Platforms/Xiaomi/liuqinPkg/Drivers/BootScreenDxe'
PATCH = ROOT / 'patches/gopframebuffer/0003-hold-the-start-screen.patch'

DRAW = r"""
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#define PE_parse_boot_argn(name, out, size) (*(out) = argument, 1)
static uint32_t argument;
#include "BootScreen.c"
enum {STRIDE = BS_HEIGHT + 8, GUARD = 0x12345678};
static unsigned pixels[STRIDE * BS_WIDTH + 64];
int main(int count, char **names) {
	const struct bs_panel p = {pixels, STRIDE};
	for (unsigned i = 0; i < sizeof pixels / 4; ++i) pixels[i] = GUARD;
	assert(bs_shown(&p) == -1);
	// Off, or another panel: nothing is touched.
	assert(!liuqin_boot_screen_begin(pixels, STRIDE, BS_HEIGHT, BS_WIDTH));
	argument = 1;
	assert(!liuqin_boot_screen_begin(pixels, STRIDE, BS_WIDTH, BS_HEIGHT) && pixels[0] == GUARD);
	bs_draw(&p);
	assert(bs_shown(&p) == 0);
	// 10 s of firmware, then the kernel: never back, never over its part.
	unsigned at = 0, before = 0;
	for (int i = 0; i < 200; ++i) {before = at; at = bs_step(&p, at, BS_FIRMWARE, 50); assert(at >= before && at <= BS_FIRMWARE);}
	const int firmware = bs_shown(&p);
	assert(firmware == (int)(at >> 8) && firmware > BS_BAR_WIDTH / 4);
	assert(liuqin_boot_screen_begin(pixels, STRIDE, BS_HEIGHT, BS_WIDTH) && bs_shown(&p) == firmware);
	for (int i = 0; i < 180; ++i) liuqin_boot_screen_step(100, false);
	const int kernel = bs_shown(&p);
	assert(kernel > firmware + BS_BAR_WIDTH / 4 && kernel <= BS_KERNEL >> 8);
	if (count > 1) {FILE *f = fopen(names[1], "wb"); fwrite(pixels, 4, STRIDE * BS_WIDTH, f); fclose(f);}
	for (int i = 0; i < 6000; ++i) liuqin_boot_screen_step(100, false);
	assert(bs_shown(&p) == BS_KERNEL >> 8);
	liuqin_boot_screen_step(100, true);
	assert(bs_shown(&p) == BS_BAR_WIDTH);
	// Only the 1800 columns of the picture were written, and it stands in the middle.
	for (unsigned x = 0; x < BS_WIDTH; ++x) for (unsigned y = BS_HEIGHT; y < STRIDE; ++y) assert(pixels[x * STRIDE + y] == GUARD);
	for (unsigned i = STRIDE * BS_WIDTH; i < sizeof pixels / 4; ++i) assert(pixels[i] == GUARD);
	assert(BS_LOGO_X * 2 + BS_LOGO_WIDTH - BS_WIDTH <= 1 && BS_LOGO_X * 2 + BS_LOGO_WIDTH - BS_WIDTH >= -1);
	// Without the firmware's picture the kernel draws its own.
	for (unsigned i = 0; i < STRIDE * BS_WIDTH; ++i) pixels[i] = 0;
	assert(liuqin_boot_screen_begin(pixels, STRIDE, BS_HEIGHT, BS_WIDTH) && bs_shown(&p) == 0);
	printf("PASS: the picture, and the bar from %d to %d of %d columns\n", firmware, kernel, BS_BAR_WIDTH);
}
"""

HOLD = r"""
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
typedef uint64_t addr64_t; typedef int IOReturn;
enum {kIOReturnSuccess, kIOReturnError, kIODirectionOut, kIOMapAnywhere = 1, kIOMapReadOnly = 2, kIOMapCopybackCache = 4};
#define OSSafeReleaseNULL(p) do {if (p) {(p)->release(); (p) = nullptr;}} while (0)
#define IOLog(...) snprintf(logged, sizeof logged, __VA_ARGS__)
static char logged[200];
struct OSObject {int refs = 1; void retain() {++refs;} void release() {assert(--refs > 0 || true);} };
struct IOMemoryMap : OSObject {uint64_t at, length; uint64_t getVirtualAddress() {return at;} uint64_t getLength() {return length;}
	uint64_t getPhysicalAddress() {return 0xb8000000;}};
struct IOMemoryDescriptor : OSObject {
	std::vector<unsigned char> bytes; int wired = 0; bool refuse = false; IOMemoryMap view;
	IOReturn prepare(int) {if (refuse) return kIOReturnError; ++wired; return kIOReturnSuccess;}
	void complete() {assert(--wired >= 0);}
	IOMemoryMap *map(int) {assert(wired); view.at = (uint64_t)bytes.data(); view.length = bytes.size(); return &view;}
};
struct IOTimerEventSource : OSObject {
	typedef void (*Action)(OSObject *, IOTimerEventSource *); uint32_t ms = 0;
	static IOTimerEventSource *timerEventSource(OSObject *, Action) {static IOTimerEventSource one; one.ms = 0; return &one;}
	void setTimeoutMS(uint32_t v) {ms = v;} void cancelTimeout() {ms = 0;}
};
struct IOWorkLoop {IOReturn addEventSource(IOTimerEventSource *) {return 0;} void removeEventSource(IOTimerEventSource *) {}};
struct PE_Video {uint64_t v_baseAddr, v_rowBytes, v_width, v_height;};
static int PE_current_console(PE_Video *v) {*v = {0xb8000000, 1800 * 4, 1800, 2880}; return 0;}
static void flush_dcache64(addr64_t, unsigned, bool) {}
static bool native_legacy_prepare_scanout() {return true;}
static int native_legacy_turned = 1, shown; static const void *shownFrom; static unsigned steps; static bool full, available = true;
static uint8_t *halfTable() {return nullptr;}
static int copy(volatile void *, uint64_t, uint64_t, uint32_t w, uint32_t h, const void *from, uint64_t, uint64_t, const uint32_t *, const uint32_t *,
	int, const uint8_t *, uint32_t) {assert(w == 2880 && h == 1800); ++shown; shownFrom = from; return 1;}
static int (*native_legacy_blit_turned)(volatile void *, uint64_t, uint64_t, uint32_t, uint32_t, const void *, uint64_t, uint64_t, const uint32_t *,
	const uint32_t *, int, const uint8_t *, uint32_t) = copy, (*native_legacy_blit_scaled)(volatile void *, uint64_t, uint64_t, uint32_t, uint32_t,
	const void *, uint64_t, uint64_t, const uint32_t *, const uint32_t *, int, const uint8_t *, uint32_t) = copy;
extern "C" bool liuqin_boot_screen_begin(volatile uint32_t *, uint64_t, uint32_t, uint32_t) {return available;}
extern "C" void liuqin_boot_screen_step(uint32_t, bool done) {assert(!full); ++steps; full = done;}


struct NativeLegacyDisplay : OSObject {
	IOWorkLoop loop; IOMemoryMap boot, *bootMapping = &boot; bool primary = true, transferred = false, shadowValid = true;
	IOWorkLoop *getWorkLoop() {return &loop;}
#include "methods.inc"
};

static const uint32_t all[4] = {0, 0, 2880, 1800};
struct Frame {OSObject surface; IOMemoryDescriptor memory; Frame() {memory.bytes.assign(2880 * 1800 * 4, 0);}
	void fill(unsigned from, unsigned to, int value) {memset(&memory.bytes[from * 2880 * 4], value, (to - from) * 2880 * 4);}};
static bool offer(NativeLegacyDisplay &d, Frame &f) {return d.holdFrame(&f.surface, &f.memory, 2880 * 4, all, all, 2880, 1800, false);}
static unsigned run(NativeLegacyDisplay &d, unsigned limit) {unsigned ms = 0; while (d.screenHeld && ms < limit) {ms += d.screenTimer->ms; d.screenTick();} return ms;}
static void start(NativeLegacyDisplay &d) {shown = 0; steps = 0; full = false; d.startBootScreen(); assert(d.screenHeld);}
int main() {
	static Frame black, bar, page;
	bar.fill(0, 48, 200);          // a menu bar over black
	page.fill(0, 1800, 0); page.fill(600, 1800, 90);
	{   // no frame at all: the bar goes on and nothing is shown
		NativeLegacyDisplay d; start(d);
		assert(run(d, 60000) >= 60000 && steps == 600 && !shown);
		// black frames and a menu bar: held; the login page: shown after it was seen twice, and the bar was full before
		assert(offer(d, black) && offer(d, bar));
		assert(black.memory.wired == 0 && black.memory.refs == 1 && black.surface.refs == 1 && bar.memory.wired == 1);
		run(d, 3000); assert(d.screenHeld && !shown);
		assert(offer(d, page));
		const unsigned ms = run(d, 10000);
		assert(!d.screenHeld && shown == 1 && full && shownFrom == page.memory.bytes.data() && ms >= 400 && ms <= 1000);
		assert(page.memory.wired == 0 && page.memory.refs == 1 && page.surface.refs == 1 && bar.memory.wired == 0);
		assert(!offer(d, black) && black.memory.wired == 0);   // from now on every frame takes its own way
		d.stopBootScreen();
	}
	{   // a black desktop picture: the newest frame after 20 s, although no other comes
		NativeLegacyDisplay d; start(d);
		offer(d, black); offer(d, bar);
		const unsigned ms = run(d, 60000);
		assert(ms >= 20000 && ms <= 20500 && shown == 1 && shownFrom == bar.memory.bytes.data() && strstr(logged, "nothing bright"));
	}
	{   // memory that cannot be wired: the frame before it stays the kept one
		NativeLegacyDisplay d; start(d);
		offer(d, page); black.memory.refuse = true; assert(offer(d, black)); black.memory.refuse = false;
		run(d, 5000); assert(shown == 1 && shownFrom == page.memory.bytes.data());
	}
	{   // stopped while a frame is kept; and a board without a start screen
		NativeLegacyDisplay d; start(d);
		offer(d, page); d.stopBootScreen(); assert(!d.screenHeld && page.memory.wired == 0 && page.surface.refs == 1);
		available = false; d.startBootScreen(); assert(!d.screenHeld && !d.screenTimer && !offer(d, page));
	}
	puts("PASS: black frames are held, the first page with a picture is shown, a black one after 20 s");
}
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--preview', type=Path)
    args = parser.parse_args()
    added = [line[1:] for line in PATCH.read_text().splitlines() if line.startswith('+') and not line.startswith('+++')]
    first = next(i for i, line in enumerate(added) if 'enum : uint32_t {kHoldTickMs' in line)
    last = next(i for i in range(first, len(added)) if added[i] == '#endif')
    with tempfile.TemporaryDirectory() as folder:
        folder = Path(folder)
        (folder / 'pexpert').mkdir()
        (folder / 'pexpert/pexpert.h').write_text('')
        (folder / 'draw.c').write_text(DRAW)
        (folder / 'hold.cpp').write_text(HOLD)
        (folder / 'methods.inc').write_text('\n'.join(added[first:last]).replace('__asm__ volatile("dsb sy" ::: "memory");', ''))
        flags = ['-g', '-O1', '-Wall', '-Wextra', '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-I', folder]
        raw = folder / 'panel.raw'
        subprocess.run(['cc', '-std=gnu11', *flags, '-I', SCREEN, '-I', ROOT / 'package', folder / 'draw.c', '-o', folder / 'draw'], check=True)
        subprocess.run([folder / 'draw', raw], check=True)
        subprocess.run(['c++', '-std=c++17', '-Wno-address', *flags, folder / 'hold.cpp', '-o', folder / 'hold'], check=True)
        subprocess.run([folder / 'hold'], check=True)
        if args.preview:
            from PIL import Image
            panel = Image.frombytes('RGB', (1808, 2880), raw.read_bytes(), 'raw', 'BGRX').crop((0, 0, 1800, 2880))
            panel.rotate(90, expand=True).save(args.preview)


if __name__ == '__main__':
    main()
