/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* The firmware's own account of why it died, out of the memory it leaves behind (RDDM). No kernel interfaces here:
 * scripts/check-wifi-recovery.py runs this on the host.
 *
 * The dump is a header and then files back to back: a version and the header's size (4 bytes each, in either order), and per file 64
 * bytes: an address on the device (8), a physical address (8), a size (8), a description and a name of 20 characters each. The file whose
 * name has "SFR" in it holds the reason as one line. The layout as yzddmr6/onepluspad-2pro-macos documents it
 * (drivers/soc/wifi/Sm8750Wifi/WifiRddm.h, 8ba1bacd); this code is new.
 *
 * Without that file, up to PONG_CRASH_PLACES places in the program that the dump names ("file.c:123"). Never anything else of the dump:
 * it is the radio's whole memory. The chip's serial number is blanked. */
#ifndef PONG_CRASH_TEXT_H
#define PONG_CRASH_TEXT_H

enum { PONG_CRASH_LINE = 200, PONG_CRASH_PLACES = 6, PONG_CRASH_BLOCK = 4096, PONG_CRASH_FILES = 40 };

struct pong_crash {
	/* Copies n bytes at the offset; the caller keeps offset + n within size. */
	void (*read)(void *context, u32 offset, u8 *to, u32 n);
	void (*say)(void *context, const char *line);
	void *context;
	u32 size;
	u32 serial;			/* 0: none known */
	u8 block[PONG_CRASH_BLOCK];
	char line[PONG_CRASH_LINE + 1];
};

static u32 pong_crash_u32(const u8 *at)
{
	return at[0] | at[1] << 8 | at[2] << 16 | (u32)at[3] << 24;
}

static bool pong_crash_printable(u8 c)
{
	return c >= 0x20 && c < 0x7f;
}

static char pong_crash_lower(char c)
{
	return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c;
}

/* The serial number in hexadecimal or decimal digits becomes dashes. */
static void pong_crash_blank(char *text, u32 serial)
{
	char form[2][12], *at;
	unsigned int f, n, i;

	if (!serial)
		return;
	snprintf(form[0], sizeof(form[0]), "%x", serial);
	snprintf(form[1], sizeof(form[1]), "%u", serial);
	for (f = 0; f < 2; f++) {
		n = strlen(form[f]);
		for (at = text; n >= 6 && *at; at++) {
			for (i = 0; i < n && pong_crash_lower(at[i]) == form[f][i]; i++)
				;
			if (i == n)
				memset(at, '-', n);
		}
	}
}

/* Up to the first 0: one line, and what cannot be printed as a dot. */
static unsigned int pong_crash_clean(const u8 *from, u32 n, char *to, unsigned int room)
{
	unsigned int out = 0;
	u32 i;

	for (i = 0; i < n && from[i] && out + 1 < room; i++) {
		const bool blank = from[i] == '\n' || from[i] == '\r' || from[i] == '\t' || from[i] == ' ';

		if (blank && (!out || to[out - 1] == ' '))
			continue;
		to[out++] = blank ? ' ' : pong_crash_printable(from[i]) ? from[i] : '.';
	}
	while (out && to[out - 1] == ' ')
		out--;
	to[out] = 0;
	return out;
}

/* "name.c:12" with nothing left to fill in. */
static bool pong_crash_place(const char *text)
{
	bool found = false;

	for (; *text; text++) {
		if (*text == '%')
			return false;
		if (text[0] == '.' && pong_crash_lower(text[1]) == 'c' && text[2] == ':' && text[3] >= '0' && text[3] <= '9')
			found = true;
	}
	return found;
}

/* The reason out of its file. False if the dump is not laid out as above or has no such file. */
static bool pong_crash_reason(struct pong_crash *c)
{
	const u32 look = c->size < PONG_CRASH_BLOCK ? c->size : PONG_CRASH_BLOCK;
	u32 header, offset, files, i;

	if (look < 8 + 64)
		return false;
	c->read(c->context, 0, c->block, look);
	for (i = 0, header = 0; i < 2 && !header; i++) {
		const u32 size = pong_crash_u32(c->block + (i ? 0 : 4));

		if (size >= 8 + 64 && size <= look && (size - 8) % 64 == 0)
			header = size;
	}
	files = header ? (header - 8) / 64 : 0;
	if (files > PONG_CRASH_FILES)
		files = PONG_CRASH_FILES;
	for (i = 0, offset = header; i < files; i++) {
		const u8 *entry = c->block + 8 + 64 * i;
		const u32 size = pong_crash_u32(entry + 16);
		char name[21];
		unsigned int k;

		if (pong_crash_u32(entry + 20) || size > c->size - offset)
			return false;
		pong_crash_clean(entry + 44, 20, name, sizeof(name));
		for (k = 0; name[k]; k++)
			if (pong_crash_lower(name[k]) == 's' && pong_crash_lower(name[k + 1]) == 'f' &&
			    pong_crash_lower(name[k + 2]) == 'r')
				break;
		if (!name[k]) {
			offset += size;
			continue;
		}
		c->read(c->context, offset, c->block, size < PONG_CRASH_LINE ? size : PONG_CRASH_LINE);
		if (!pong_crash_clean(c->block, size < PONG_CRASH_LINE ? size : PONG_CRASH_LINE, c->line, sizeof(c->line)))
			return false;
		pong_crash_blank(c->line, c->serial);
		c->say(c->context, c->line);
		return true;
	}
	return false;
}

/* The places in the program. Gives their number. */
static unsigned int pong_crash_places(struct pong_crash *c)
{
	unsigned int said = 0, run = 0;
	u32 at, i;

	for (at = 0; at < c->size; at += PONG_CRASH_BLOCK) {
		const u32 n = c->size - at < PONG_CRASH_BLOCK ? c->size - at : PONG_CRASH_BLOCK;

		c->read(c->context, at, c->block, n);
		for (i = 0; i < n; i++) {
			if (pong_crash_printable(c->block[i])) {
				if (run < PONG_CRASH_LINE)
					c->line[run++] = c->block[i];
				continue;
			}
			c->line[run] = 0;
			if (run >= 6 && pong_crash_place(c->line)) {
				pong_crash_blank(c->line, c->serial);
				c->say(c->context, c->line);
				if (++said == PONG_CRASH_PLACES)
					return said;
			}
			run = 0;
		}
	}
	return said;
}
#endif
