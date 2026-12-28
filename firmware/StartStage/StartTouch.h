// SPDX-License-Identifier: BSD-2-Clause-Patent
// The touch screen for the start menu. The controller (NT36532) has no flash: it gets its firmware here, by the protocol the macOS driver
// uses, and then says where the first finger is. Its bus is driven pin by pin, so nothing of the serial engine and its clocks has to be
// set up, and whoever starts next finds them as the bootloader left them. The controller is fed from the panel's rails
// (sm8475-xiaomi-liuqin.dts, touchscreen@0), and the bootloader has left the panel on.
// The way of the OnePlus Pad 2 Pro port's boot menu: firmware/boot-manager/ErhaiTouch.c and drivers/common/touch in
// https://github.com/yzddmr6/onepluspad-2pro-macos, version 1.0.0.
//
// Plain C: the including file has the pins and the time, scripts/check-start-touch.py a model of the controller behind them.
#ifndef START_TOUCH_H
#define START_TOUCH_H
#include "../../drivers/ShengNovatekTouch/NvtProtocol.c"
#include "StartMenuArt.h"

enum tp_pin {TP_MISO, TP_MOSI, TP_CLK, TP_CS, TP_PINS};
static void tp_set(enum tp_pin pin, int high);
static unsigned tp_get(enum tp_pin pin);
static void tp_half(void);                 // half a cycle of the bus
static int tp_busy(unsigned ms);           // MS, or with 0 only a look at the keys, go by; not 0 when a key has chosen and nobody needs the touch screen

static struct {
  struct nvt_chip chip;
  struct nvt_fw firmware;
  struct nvt_fw_info info;
  uint8_t out[NVT_TRANSFER_LEN + 8], in[NVT_READ_MAX + 8];
} touch;

// Mode 0, the highest bit first; the controller takes MOSI and its MISO holds at the rising edge.
static int touch_transfer(void *context, const uint8_t *out, uint8_t *in, size_t bytes) {
  (void)context;
  int gone = tp_busy(0);
  if (gone) return gone;
  tp_set(TP_CS, 0);
  for (unsigned i = 0; i < 16; ++i) tp_half();
  for (size_t i = 0; i < bytes; ++i) {
    if (!(i & 1023) && (gone = tp_busy(0))) break;
    unsigned got = 0;
    for (unsigned bit = 0x80; bit; bit >>= 1) {
      tp_set(TP_MOSI, (out[i] & bit) != 0);
      tp_half();
      tp_set(TP_CLK, 1);
      if (in) got = got << 1 | tp_get(TP_MISO);
      tp_half();
      tp_set(TP_CLK, 0);
    }
    if (in) in[i] = (uint8_t)got;
  }
  tp_half();
  tp_set(TP_CS, 1);
  for (unsigned i = 0; i < 16; ++i) tp_half();
  return gone;
}
static void touch_delay(void *context, unsigned ms) {(void)context; (void)tp_busy(ms);}

// 0 when the controller runs; otherwise the step that failed: 1 its name, 2 the firmware file, 3 the firmware, 4 what the firmware says of itself.
static int touch_begin(const uint8_t *firmware, size_t bytes) {
  static const struct nvt_bus bus = {0, touch_transfer, touch_delay};
  touch.chip.bus = &bus; touch.chip.scratch = touch.out; touch.chip.rxbuf = touch.in;
  touch.chip.reset_retries = 60;           // as TouchProbe.cpp
  return nvt_identify(&touch.chip) ? 1 : nvt_fw_parse(&touch.firmware, firmware, bytes) ? 2 : nvt_download_firmware(&touch.chip, &touch.firmware) ? 3 :
    nvt_get_fw_info(&touch.chip, &touch.info) ? 4 : 0;
}

// 1 and the first finger's place on the picture, 0 without a finger. The controller counts along the panel, which stands on its side
// in the picture (StartMenu.h). Ten fingers of six bytes; 12 bits for each way, or 16 when the firmware counts finer than pixels.
static int touch_finger(unsigned *x, unsigned *y) {
  uint8_t report[60];
  if (nvt_read(&touch.chip, touch.chip.map->event_buf, report, sizeof report)) return 0;
  const unsigned across = touch.info.abs_x_max, along = touch.info.abs_y_max, fine = across > 4096 || along > 4096;
  for (const uint8_t *p = report; p < report + sizeof report; p += 6) {
    const unsigned number = p[0] >> 3, state = p[0] & 7;                    // 1 down, 2 moved
    const unsigned column = fine ? p[1] << 8 | p[2] : p[1] << 4 | p[3] >> 4, row = fine ? p[3] << 8 | p[4] : p[2] << 4 | (p[3] & 15);
    if (!number || number > 10 || (state != 1 && state != 2) || column >= across || row >= along) continue;
    *x = row * SM_WIDTH / along;
    *y = SM_HEIGHT - 1 - column * SM_HEIGHT / across;
    return 1;
  }
  return 0;
}
#endif
