#!/usr/bin/env python3
"""Host check of the start menu (StartMenu.h): what it draws on a stand-in for the portrait panel, and what it starts for which keys.

--preview FOLDER writes the pictures the code itself drew, turned the way the tablet is held (needs Pillow)."""
import argparse
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MENU = ROOT / 'firmware/StartStage'

TEST = r"""
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "StartMenu.h"
enum {STRIDE = SM_HEIGHT + 8, GUARD = 0x12345678};
static unsigned pixels[STRIDE * SM_WIDTH + 64];
static const struct sm_panel panel = {pixels, STRIDE};
static void save(const char *name) {
	FILE *f = fopen(name, "wb");
	fwrite(pixels, 4, STRIDE * SM_WIDTH, f); fclose(f);
}
// KEYS: "ms:keys ms:keys ..."; prints what starts and when.
static void play(const char *title, const char *keys, unsigned have) {
	struct sm_state s; unsigned ms = 0, now = 0;
	sm_begin(&s, &panel, have);
	for (; ms < 60000; ms += SM_STEP_MS) {
		unsigned at, value; int used;
		if (sscanf(keys, "%u:%u%n", &at, &value, &used) == 2 && ms >= at) {now = value; keys += used;}
		if (sm_step(&s, &panel, now)) {printf("%s: %s at %u\n", title, ((const char *[]){"macos", "android", "setup"})[s.chosen], ms); return;}
	}
	printf("%s: nothing\n", title);
}
int main(void) {
	for (unsigned i = 0; i < sizeof pixels / 4; ++i) pixels[i] = GUARD;
	struct sm_state s;
	sm_begin(&s, &panel, 7); save("macos.raw");
	sm_step(&s, &panel, 0); sm_step(&s, &panel, SM_KEY_POWER); save("setup.raw");
	sm_step(&s, &panel, 0); sm_step(&s, &panel, SM_KEY_DOWN); save("android.raw");
	sm_begin(&s, &panel, 1); save("alone.raw");
	unsigned outside = 0, undrawn = 0;
	for (unsigned row = 0; row < SM_WIDTH; ++row)
		for (unsigned column = 0; column < STRIDE; ++column) {
			const unsigned value = pixels[row * STRIDE + column];
			if (column >= SM_HEIGHT ? value != GUARD : 0) ++outside;
			if (column < SM_HEIGHT && value == GUARD) ++undrawn;
		}
	for (unsigned i = STRIDE * SM_WIDTH; i < sizeof pixels / 4; ++i) outside += pixels[i] != GUARD;
	printf("outside %u undrawn %u\n", outside, undrawn);
	play("no key", "", 7);
	play("down held", "1000:2", 7);
	play("up held", "1000:1", 7);
	play("down tapped", "1000:2 1200:0", 7);
	play("down since power on", "0:2", 7);
	play("down since power on, let go, held", "0:2 1000:0 1500:2", 7);
	play("both", "1000:3", 7);
	play("down, then up", "1000:2 1300:1", 7);
	play("power held", "1000:4", 7);
	play("power since power on", "0:4", 7);
	play("down held, no android", "1000:2", 5);
	play("power held, no installer", "1000:4", 3);
	return 0;
}
"""

EXPECTED = """outside 0 undrawn 0
no key: macos at 7980
down held: android at 1600
up held: macos at 1600
down tapped: macos at 8180
down since power on: macos at 7980
down since power on, let go, held: android at 2100
both: macos at 7980
down, then up: macos at 1900
power held: setup at 1600
power since power on: macos at 7980
down held, no android: macos at 7980
power held, no installer: macos at 7980
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--preview', type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as name:
        folder = Path(name)
        (folder / 'test.c').write_text(TEST)
        subprocess.run(['cc', '-std=gnu11', '-O1', '-g', '-Wall', '-Wextra', '-Werror', '-Wno-unused-const-variable', '-fsanitize=address,undefined',
                        '-I', str(MENU), 'test.c', '-o', 'test'], cwd=folder, check=True)
        got = subprocess.run(['./test'], cwd=folder, capture_output=True, text=True, check=True, timeout=60).stdout
        if args.preview:
            from PIL import Image
            for which in ('macos', 'android', 'setup', 'alone'):
                picture = Image.frombytes('RGB', (1808, 2880), (folder / f'{which}.raw').read_bytes(), 'raw', 'BGRX').crop((0, 0, 1800, 2880))
                picture.transpose(Image.ROTATE_90).save(args.preview / f'{which}.png')
    print(got, end='')
    if got != EXPECTED:
        raise SystemExit(f'expected:\n{EXPECTED}')
    print('the start menu draws and chooses as written')


if __name__ == '__main__':
    main()
