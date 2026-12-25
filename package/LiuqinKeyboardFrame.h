/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* The 68-byte frames of the Xiaomi Pad 6 Pro's keyboard bridge (Nanosic WN8030 with its own firmware): 0x57, a sequence number, a
 * marker, then input reports back to back, each starting with its report ID and as long as that ID says; the frame has no length
 * field. Marker 0 is an empty frame. The IDs and lengths are those of the bridge on this tablet as the working Linux port reads them
 * (yzddmr6/linux-sm8450-liuqin drivers/hid/hid-nanosic.c). The sheng cover sends one report a frame (Wn8030.h wn8030_parse).
 * No I/O and no state: host-tested by package/tests/liuqin_keyboard_frame_host.c. */
#ifndef LIUQIN_KEYBOARD_FRAME_H
#define LIUQIN_KEYBOARD_FRAME_H
#include <stdint.h>

#define LQ_KB_FRAME_BYTES 68u
#define LQ_KB_FIRST_REPORT 3u
enum lq_kb_kind {LqKbMouse, LqKbKeys, LqKbConsumer, LqKbTouchpad, LqKbVendor};
struct lq_kb_report {enum lq_kb_kind kind; const uint8_t *bytes; uint32_t length;};

/* 1 for a frame that carries reports, 0 for an empty one, -1 for anything else. */
static inline int lq_kb_frame(const uint8_t frame[LQ_KB_FRAME_BYTES])
{
    if (frame[0] != 0x57u) return -1;
    switch (frame[2]) {
    case 0x00u: return 0;
    case 0x39u: case 0x4au: case 0x5bu: case 0x6cu: return 1;
    default: return -1;
    }
}

/* The report at *at (LQ_KB_FIRST_REPORT for the first), then moves *at behind it. Returns 0 at the end of the reports: an ID without
 * a known length leaves nothing to go on from, and 0x24 and 0x26 (vendor messages) take the rest of the frame. */
static inline int lq_kb_next(const uint8_t frame[LQ_KB_FRAME_BYTES], uint32_t *at, struct lq_kb_report *out)
{
    const uint32_t start = *at;
    uint32_t wire, length;
    if (start >= LQ_KB_FRAME_BYTES) return 0;
    switch (frame[start]) {
    case 0x02u: out->kind = LqKbMouse; wire = length = 8u; break;
    case 0x05u: out->kind = LqKbKeys; wire = length = 9u; break;
    case 0x06u: out->kind = LqKbConsumer; wire = 5u; length = 3u; break;   /* two bytes of padding on the wire */
    case 0x19u: out->kind = LqKbTouchpad; wire = length = 21u; break;
    case 0x22u: out->kind = LqKbVendor; wire = length = 16u; break;
    case 0x23u: out->kind = LqKbVendor; wire = length = 32u; break;
    case 0x24u: case 0x26u: out->kind = LqKbVendor; wire = length = LQ_KB_FRAME_BYTES - start; break;
    default: return 0;
    }
    if (wire > LQ_KB_FRAME_BYTES - start) return 0;
    out->bytes = frame + start;
    out->length = length;
    *at = start + wire;
    return 1;
}

/* A vendor report about the cover's connection (from the cover's address 0x38, message 0xa2, as Wn8030.h Wn8030Attach reads it):
 * 1 the cover is on, 0 it is off, -1 a state in between or another message. */
static inline int lq_kb_attached(const struct lq_kb_report *r)
{
    if (r->kind != LqKbVendor || r->length < 10u || r->bytes[2] != 0x38u || r->bytes[3] != 0x80u || r->bytes[4] != 0xa2u) return -1;
    return (r->bytes[9] & 3u) == 3u ? 1 : (r->bytes[9] & 3u) == 0u ? 0 : -1;
}

/* The version command (register byte, then the 66-byte message) and the version text in its answer: the bridge's address 0x18, message
 * 1, up to 20 printable characters from byte 7. Returns the length copied to text (ended with 0), or 0 for another report. */
#define LQ_KB_COMMAND_BYTES 67u
#define LQ_KB_VERSION_BYTES 20u
static inline void lq_kb_version_command(uint8_t out[LQ_KB_COMMAND_BYTES])
{
    static const uint8_t head[10] = {0x4c, 0x32, 0x00, 0x4f, 0x30, 0x80, 0x18, 0x01, 0x00, 0x18};
    for (uint32_t i = 0; i < LQ_KB_COMMAND_BYTES; ++i) out[i] = i < sizeof head ? head[i] : 0;
}
static inline uint32_t lq_kb_version(const struct lq_kb_report *r, char text[LQ_KB_VERSION_BYTES + 1u])
{
    uint32_t n = 0;
    if (r->kind != LqKbVendor || r->length < 7u + LQ_KB_VERSION_BYTES || r->bytes[2] != 0x18u || r->bytes[3] != 0x80u || r->bytes[4] != 0x01u) return 0;
    for (; n < LQ_KB_VERSION_BYTES && r->bytes[7u + n]; ++n) if (r->bytes[7u + n] < 0x20u || r->bytes[7u + n] > 0x7eu) return 0;
    for (uint32_t i = 0; i < n; ++i) text[i] = (char)r->bytes[7u + i];
    text[n] = 0;
    return n;
}
#endif
