/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Host test of LiuqinKeyboardFrame.h: the reports of a frame in order, frames that are none, and that no input reads past a frame. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../LiuqinKeyboardFrame.h"

static unsigned checks;
#define CHECK(x) do {++checks; if (!(x)) {fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); exit(1);}} while (0)

int main(void)
{
    uint8_t f[LQ_KB_FRAME_BYTES] = {0x57, 1, 0x39};
    struct lq_kb_report r;
    uint32_t at = LQ_KB_FIRST_REPORT;

    /* Keyboard, consumer (three of its five bytes are the report), touchpad and mouse back to back, then nothing. */
    f[3] = 0x05; f[5] = 0x04; f[12] = 0x06; f[13] = 0xe9; f[17] = 0x19; f[38] = 0x02;
    CHECK(lq_kb_frame(f) == 1);
    CHECK(lq_kb_next(f, &at, &r) && r.kind == LqKbKeys && r.bytes == f + 3 && r.length == 9);
    CHECK(lq_kb_next(f, &at, &r) && r.kind == LqKbConsumer && r.bytes == f + 12 && r.length == 3);
    CHECK(lq_kb_next(f, &at, &r) && r.kind == LqKbTouchpad && r.bytes == f + 17 && r.length == 21);
    CHECK(lq_kb_next(f, &at, &r) && r.kind == LqKbMouse && r.bytes == f + 38 && r.length == 8);
    CHECK(!lq_kb_next(f, &at, &r) && at == 46);

    /* Markers. */
    for (unsigned m = 0; m < 256; ++m) {
        f[2] = (uint8_t)m;
        CHECK(lq_kb_frame(f) == (m == 0 ? 0 : m == 0x39 || m == 0x4a || m == 0x5b || m == 0x6c ? 1 : -1));
    }
    f[0] = 0; f[2] = 0x39; CHECK(lq_kb_frame(f) == -1);
    memset(f, 0xff, sizeof f); CHECK(lq_kb_frame(f) == -1);

    /* The cover's connection and the bridge's version. */
    memset(f, 0, sizeof f); f[0] = 0x57; f[2] = 0x39; f[3] = 0x23; f[5] = 0x38; f[6] = 0x80; f[7] = 0xa2; f[12] = 3;
    at = 3; CHECK(lq_kb_next(f, &at, &r) && r.kind == LqKbVendor && r.length == 32 && lq_kb_attached(&r) == 1);
    f[12] = 0; CHECK(lq_kb_attached(&r) == 0);
    f[12] = 1; CHECK(lq_kb_attached(&r) == -1);
    f[7] = 0x64; CHECK(lq_kb_attached(&r) == -1);
    char text[LQ_KB_VERSION_BYTES + 1] = "old";
    CHECK(lq_kb_version(&r, text) == 0 && !strcmp(text, "old"));
    f[5] = 0x18; f[7] = 0x01; memcpy(f + 10, "XM2022.WN8030", 13);
    CHECK(lq_kb_version(&r, text) == 13 && !strcmp(text, "XM2022.WN8030"));
    f[12] = 0x07; CHECK(lq_kb_version(&r, text) == 0 && !strcmp(text, "XM2022.WN8030"));
    memset(f + 10, 'A', 25); CHECK(lq_kb_version(&r, text) == LQ_KB_VERSION_BYTES && strlen(text) == LQ_KB_VERSION_BYTES);
    uint8_t c[LQ_KB_COMMAND_BYTES];
    lq_kb_version_command(c);
    CHECK(c[0] == 0x4c && c[1] == 0x32 && c[6] == 0x18 && c[7] == 0x01 && c[9] == 0x18 && !c[10] && !c[66]);

    /* Any bytes: every report lies inside the frame and the walk ends. The frame sits at the end of its allocation for the sanitizer. */
    uint8_t *h = malloc(LQ_KB_FRAME_BYTES);
    CHECK(h != NULL);
    static const uint8_t ids[] = {0x02, 0x05, 0x06, 0x19, 0x22, 0x23, 0x24, 0x26, 0x00, 0x07};
    srand(6);
    for (unsigned n = 0; n < 200000; ++n) {
        for (unsigned i = 0; i < LQ_KB_FRAME_BYTES; ++i) h[i] = rand() % 3 ? (uint8_t)rand() : ids[rand() % sizeof ids];
        unsigned reports = 0;
        for (at = LQ_KB_FIRST_REPORT; lq_kb_next(h, &at, &r); ++reports) {
            CHECK(r.length && r.bytes >= h + 3 && r.bytes + r.length <= h + LQ_KB_FRAME_BYTES && at <= LQ_KB_FRAME_BYTES && reports < 16);
            char v[LQ_KB_VERSION_BYTES + 1] = "";
            (void)lq_kb_attached(&r); (void)lq_kb_version(&r, v);
        }
    }
    free(h);
    printf("liuqin keyboard frames: %u checks passed\n", checks);
    return 0;
}
