// The start menu without the hardware around it: what is on the panel, what the keys and a finger mean and when the choice is made. Plain
// C, so that scripts/check-start-menu.py runs the same code on a computer.
#ifndef START_MENU_H
#define START_MENU_H
#include "StartMenuArt.h"

enum {SM_MACOS, SM_ANDROID, SM_SETUP, SM_SYSTEMS};   // bit n of the keys starts system n; package/NextStart.h counts them from 1
enum {SM_KEY_UP = 1 << SM_MACOS, SM_KEY_DOWN = 1 << SM_ANDROID, SM_KEY_POWER = 1 << SM_SETUP};
enum {SM_STEP_MS = 20};
enum {SM_NO_FINGER = -1, SM_ELSEWHERE = SM_SYSTEMS};   // where the finger is, when it is not on a system's card

struct sm_panel {volatile unsigned *pixels; unsigned stride;};   // stride in pixels

// The tablet is held landscape and its panel scans out portrait, 1800 x 2880: the picture's top edge is the panel's right edge, as in
// patches/gopframebuffer/0001-landscape-on-portrait-panel.patch.
static inline void sm_draw(const struct sm_panel *panel, const struct sm_picture *picture) {
  unsigned x = 0, y = 0;
  for (unsigned at = 0; at + 1 < picture->size; at += 2) {
    const unsigned color = 0xff000000u | smPalette[picture->runs[at + 1]];
    for (unsigned count = picture->runs[at]; count && y < picture->height; --count) {
      panel->pixels[(picture->x + x) * panel->stride + (SM_HEIGHT - 1 - picture->y - y)] = color;
      if (++x == picture->width) {x = 0; ++y;}
    }
  }
}

struct sm_state {
  int chosen;           // the system that is marked, or -1
  unsigned have;        // the systems there are, a bit each
  unsigned keys;        // the keys that were down one step before
  unsigned released;    // every key was up once since the menu came: the press that turned the tablet on is no choice
  int finger;           // where the finger was one step before
  int touched;          // the card it came down on
};

static inline void sm_mark(const struct sm_panel *panel, const struct sm_state *state, int system) {
  static const struct sm_picture *const cards[SM_SYSTEMS][3] = {   // not there, there, marked
    {&smMacos, &smMacos, &smMacosMarked}, {&smAndroidNone, &smAndroid, &smAndroidMarked}, {&smSetupNone, &smSetup, &smSetupMarked}};
  sm_draw(panel, cards[system][state->have >> system & 1 ? 1 + (state->chosen == system) : 0]);
}
static inline void sm_choose(struct sm_state *state, const struct sm_panel *panel, int system) {
  const int before = state->chosen;
  if (system == before) return;
  state->chosen = system;
  if (before >= 0) sm_mark(panel, state, before);
  if (system >= 0) sm_mark(panel, state, system);
}

static inline void sm_begin(struct sm_state *state, const struct sm_panel *panel, unsigned have) {
  state->chosen = -1; state->have = have | 1u << SM_MACOS;
  state->keys = 0; state->released = 0; state->finger = SM_ELSEWHERE; state->touched = SM_ELSEWHERE;
  sm_draw(panel, &smPage);
  for (int system = 0; system < SM_SYSTEMS; ++system) sm_mark(panel, state, system);
  sm_draw(panel, &smNoteKeys);
}

// Which card X, Y of the picture is on.
static inline int sm_card(const struct sm_state *state, unsigned x, unsigned y) {
  static const struct sm_picture *const cards[SM_SYSTEMS] = {&smMacos, &smAndroid, &smSetup};
  for (int system = 0; system < SM_SYSTEMS; ++system)
    if (state->have >> system & 1 && x - cards[system]->x < cards[system]->width && y - cards[system]->y < cards[system]->height) return system;
  return SM_ELSEWHERE;
}

// SM_STEP_MS later, with the keys that are down now and where the finger is. 1 when STATE->chosen is to start: a key was pressed, or a
// finger came down on a card and went up from it again. Both have to be seen in two steps.
static inline int sm_step(struct sm_state *state, const struct sm_panel *panel, unsigned keys, int finger) {
  const unsigned pressed = state->released && keys == state->keys ? keys & state->have : 0;
  const int same = finger == state->finger;
  if (!keys) state->released = 1;
  else if (keys & (keys - 1)) state->released = 0;   // two at once choose nothing, nor does the one that is let go last
  state->keys = keys;
  state->finger = finger;
  for (int system = 0; system < SM_SYSTEMS; ++system)
    if (keys == 1u << system && pressed == keys) {sm_choose(state, panel, system); return 1;}
  if (!same) return 0;
  if (finger == SM_NO_FINGER) {
    if (state->chosen >= 0) return 1;
    state->touched = SM_NO_FINGER;
  } else if (state->touched == SM_NO_FINGER) {
    state->touched = finger;               // a new finger; until it has gone, only its first card counts
  }
  if (finger != SM_NO_FINGER) sm_choose(state, panel, finger == state->touched && finger != SM_ELSEWHERE ? finger : -1);
  return 0;
}
#endif
