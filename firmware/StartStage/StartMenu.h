// The start menu without the hardware around it: what is on the panel, what the keys mean and when the choice is made. Plain C, so
// that scripts/check-start-menu.py runs the same code on a computer.
#ifndef START_MENU_H
#define START_MENU_H
#include "StartMenuArt.h"

enum {SM_MACOS, SM_ANDROID, SM_SETUP, SM_SYSTEMS};   // bit n of the keys starts system n; package/NextStart.h counts them from 1
enum {SM_KEY_UP = 1 << SM_MACOS, SM_KEY_DOWN = 1 << SM_ANDROID, SM_KEY_POWER = 1 << SM_SETUP};
enum {SM_STEP_MS = 20, SM_HOLD_MS = 600};   // a key counts after 0.6 s: long enough not to be the end of the press that turned it on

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
  int chosen;           // the system that is marked
  unsigned have;        // the systems there are, a bit each
  unsigned keys, held;  // the keys that are down, and for how many ms
  unsigned released;    // every key was up once since the menu came
  unsigned left;        // ms until the marked system starts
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
  sm_mark(panel, state, before); sm_mark(panel, state, system);
}

static inline void sm_begin(struct sm_state *state, const struct sm_panel *panel, unsigned have) {
  state->chosen = SM_MACOS; state->have = have | 1u << SM_MACOS;
  state->keys = 0; state->held = 0; state->released = 0; state->left = SM_SECONDS * 1000;
  sm_draw(panel, &smPage);
  for (int system = 0; system < SM_SYSTEMS; ++system) sm_mark(panel, state, system);
  sm_draw(panel, smNotes[SM_SECONDS - 1]);
}

// SM_STEP_MS later, with the keys that are down now. 1 when STATE->chosen is to start.
static inline int sm_step(struct sm_state *state, const struct sm_panel *panel, unsigned keys) {
  if (!keys) state->released = 1;
  if (keys != state->keys) {state->keys = keys; state->held = 0;}
  else if (keys) state->held += SM_STEP_MS;
  for (int system = 0; state->released && system < SM_SYSTEMS; ++system) {
    if (keys != 1u << system || !(state->have & keys)) continue;
    sm_choose(state, panel, system);   // the card follows the key at once, the start waits for the hold
    return state->held >= SM_HOLD_MS;  // the countdown rests while a key is down
  }
  sm_choose(state, panel, SM_MACOS);   // let go too early: back to what the line says
  const unsigned before = (state->left + 999) / 1000;
  state->left = state->left > SM_STEP_MS ? state->left - SM_STEP_MS : 0;
  const unsigned now = (state->left + 999) / 1000;
  if (now && now != before) sm_draw(panel, smNotes[now - 1]);
  return !state->left;
}
#endif
