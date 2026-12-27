// The start screen: the logo and a bar on black, from the firmware's first moment until macOS has drawn its own first page. Plain C for
// the firmware driver beside it, for the kernel (package/BootScreen.c) and for scripts/check-boot-screen.py.
#ifndef BOOT_SCREEN_H
#define BOOT_SCREEN_H
#include "BootScreenArt.h"

// The panel scans out portrait, 1800 x 2880, and the tablet is held landscape: the picture's top edge is the panel's right edge, as in
// patches/gopframebuffer/0001-landscape-on-portrait-panel.patch.
enum {BS_WIDTH = 2880, BS_HEIGHT = 1800, BS_BAR_WIDTH = 448, BS_BAR_HEIGHT = 12, BS_BAR_X = (BS_WIDTH - BS_BAR_WIDTH) / 2, BS_BAR_Y = 1130};
enum {BS_DONE = 0xffffff, BS_TODO = 0x4c4c4c};
// How far the bar gets, in 1/256 pixels: the firmware's part, the kernel's part, all of it.
enum {BS_FIRMWARE = BS_BAR_WIDTH * 256 * 45 / 100, BS_KERNEL = BS_BAR_WIDTH * 256 * 95 / 100, BS_FULL = BS_BAR_WIDTH * 256};

struct bs_panel {volatile unsigned *pixels; unsigned stride;};   // stride in pixels

static inline volatile unsigned *bs_at(const struct bs_panel *panel, unsigned x, unsigned y) {
  return panel->pixels + (unsigned long long)x * panel->stride + (BS_HEIGHT - 1 - y);
}

// Columns FROM to TO of the bar in one color; its ends are round.
static inline void bs_bar(const struct bs_panel *panel, unsigned from, unsigned to, unsigned color) {
  const int radius = BS_BAR_HEIGHT;   // in half pixels
  for (unsigned x = from; x < to && x < BS_BAR_WIDTH; ++x) {
    const int left = 2 * (int)x + 1, right = 2 * BS_BAR_WIDTH - left;
    const int across = left < right ? left : right, out = across < radius ? radius - across : 0;
    for (int y = 0; y < BS_BAR_HEIGHT; ++y) {
      const int down = 2 * y + 1 - radius;
      if (out * out + down * down <= radius * radius) *bs_at(panel, BS_BAR_X + x, BS_BAR_Y + (unsigned)y) = 0xff000000u | color;
    }
  }
}

static inline void bs_draw(const struct bs_panel *panel) {
  for (unsigned x = 0; x < BS_WIDTH; ++x)
    for (unsigned y = 0; y < BS_HEIGHT; ++y) panel->pixels[(unsigned long long)x * panel->stride + y] = 0xff000000u;
  unsigned x = 0, y = 0;
  for (unsigned at = 0; at + 1 < sizeof bsLogo; at += 2)
    for (unsigned count = bsLogo[at]; count && y < BS_LOGO_HEIGHT; --count) {
      if (bsLogo[at + 1]) *bs_at(panel, BS_LOGO_X + x, BS_LOGO_Y + y) = 0xff000000u | bsLogo[at + 1] * 0x111111u;
      if (++x == BS_LOGO_WIDTH) {x = 0; ++y;}
    }
  bs_bar(panel, 0, BS_BAR_WIDTH, BS_TODO);
}

// How many columns of the bar are done, read back from the panel: the kernel goes on where the firmware stopped. -1 without a bar.
static inline int bs_shown(const struct bs_panel *panel) {
  int done = 0;
  for (unsigned x = 0; x < BS_BAR_WIDTH; ++x) {
    const unsigned color = *bs_at(panel, BS_BAR_X + x, BS_BAR_Y + BS_BAR_HEIGHT / 2) & 0xffffff;
    if (color == BS_DONE && done == (int)x) ++done;
    else if (color != BS_TODO) return -1;
  }
  return done;
}

// MS later: the bar goes towards LIMIT, ever slower (two thirds of the way in 8 s). Nothing in a start says how much is left.
static inline unsigned bs_step(const struct bs_panel *panel, unsigned position, unsigned limit, unsigned ms) {
  unsigned next = position;
  if (position < limit) next = position + ((limit - position) * ms + 7999) / 8000;
  if (next > limit && position <= limit) next = limit;
  bs_bar(panel, position >> 8, next >> 8, BS_DONE);
  return next;
}
#endif
