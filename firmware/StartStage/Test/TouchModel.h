// SPDX-License-Identifier: BSD-2-Clause-Patent
// A model of the touch controller behind the four pins of StartTouch.h, for scripts/check-start-touch.py and, inside the start stage,
// scripts/check-start-stage.py. It checks the checksums of the firmware it gets as the controller does before that runs.
#ifndef START_TOUCH_MODEL_H
#define START_TOUCH_MODEL_H
enum {CORE = 0x200000, EVENTS = 0x125800};
static uint8_t core[CORE];
static uint32_t page;
static int there, crc, silent;               // is it there, was the checksum asked for, does its firmware never start
static unsigned half_cycles, reports;        // reports: how often its fingers were read
static void (*fingers)(void);                // before each of these

// ---- the pins: a byte is complete with its eighth rising edge, MISO changes with the falling one
static struct {int cs, clk, mosi, miso; unsigned bits, n; uint8_t in, out, page[2]; uint32_t at; int write, bad;} bus = {.cs = 1};
static uint32_t le(uint32_t at, unsigned n) {uint32_t v = 0; while (n--) v = v << 8 | core[at + n]; return v;}
static void took(uint32_t at, uint8_t value) {
	if (at < CORE && !(at >= 0x1FB104 && at < 0x1FB10A)) core[at] = value;
	if (at == 0x1FB43E && value == 0x69) {crc = 0; core[EVENTS + 0x60] = 0;}
	if (at == EVENTS + 0x50 && value == 0xae) crc = 1;
	if (at == 0x1FB50D && value == 1 && crc && !silent &&
	    nvt_crc32_words(core + le(0x1FB528, 3), le(0x1FB518, 3), CORE - le(0x1FB528, 3)) == le(0x1FB500, 4) &&
	    nvt_crc32_words(core + le(0x1FB52C, 3), le(0x1FB530, 3), CORE - le(0x1FB52C, 3)) == le(0x1FB504, 4)) core[EVENTS + 0x60] = 0xa0;
}
static void byte_in(uint8_t value) {
	const unsigned n = bus.n++;
	if (!n) {bus.write = value >> 7; bus.at = page << 7 | (value & 0x7f); bus.page[0] = value; bus.out = 0; return;}
	if (bus.page[0] == 0xff) {if (n == 1) page = value << 8; else if (n == 2) page |= value; else bus.bad = 1; return;}
	if (bus.write) {took(bus.at + n - 1, value); return;}
	if (value) bus.bad = 1;                               // a read sends nothing behind the address
	const uint32_t at = bus.at + n - 1;
	if (at == EVENTS && fingers) {++reports; fingers();}
	bus.out = at < CORE ? core[at] : 0;
	if (at == 0x1FC925) core[at] = 0;                      // copied
}
static void tp_set(enum tp_pin pin, int high) {
	if (pin == TP_CS) {
		if (bus.clk || (high && bus.bits)) bus.bad = 1;
		bus.cs = high; bus.n = bus.bits = 0; bus.miso = 0;
	} else if (pin == TP_MOSI) {
		if (bus.clk) bus.bad = 1;
		bus.mosi = high;
	} else if (high != bus.clk) {
		bus.clk = high;
		if (bus.cs) {bus.bad = 1; return;}
		if (high) {bus.in = (uint8_t)(bus.in << 1 | bus.mosi); ++bus.bits;}
		else {
			if (bus.bits == 8) {byte_in(bus.in); bus.bits = 0;}
			bus.miso = there && bus.out >> (7 - bus.bits) & 1;
		}
	}
}
static unsigned tp_get(enum tp_pin pin) {if (pin != TP_MISO || !bus.clk) bus.bad = 1; return (unsigned)bus.miso;}
static void tp_half(void) {++half_cycles;}

static void model_power_on(void) {
	static const uint8_t id[6] = {0x0e, 0xff, 0xff, 0x32, 0x65, 0x03};
	memset(core, 0, sizeof core); memcpy(core + 0x1FB104, id, 6); core[0x1FB12C] = 1; page = 0; crc = 0;
	uint8_t *info = core + EVENTS + 0x78;
	info[0] = 0x2a; info[1] = 0xd5; info[2] = 60; info[3] = 40; info[4] = 1800 >> 8; info[5] = 1800 & 255; info[6] = 2880 >> 8; info[7] = 2880 & 255;
	there = 1; silent = 0;
}
static void report(unsigned slot, unsigned number, unsigned how, unsigned column, unsigned row) {
	uint8_t *p = core + EVENTS + 6 * slot;
	p[0] = (uint8_t)(number << 3 | how); p[1] = (uint8_t)(column >> 4); p[2] = (uint8_t)(row >> 4); p[3] = (uint8_t)(column << 4 | (row & 15)); p[4] = 9;
}
#endif
