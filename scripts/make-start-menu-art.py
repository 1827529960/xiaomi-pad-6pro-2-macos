#!/usr/bin/env python3
"""Draw the start menu ("选择启动系统": macOS, Android, or the installer) and write it as
StartMenuArt.h for the start stage, which only copies pixels.

The words are drawn here with Noto Sans CJK (SIL OFL 1.1; Debian's fonts-noto-cjk), so the stage needs no font. Everything is laid out
for the panel held landscape, 2880 x 1800. Run it again after a change of the layout or the words and commit the header:
  scripts/make-start-menu-art.py --fonts /usr/share/fonts/opentype/noto"""
import argparse
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
HEADER = ROOT / 'firmware/StartStage/StartMenuArt.h'
WIDTH, HEIGHT = 2880, 1800
COLORS = 48
FINE = 4   # the shapes are drawn this much larger and made smaller, which smooths their edges

BACK = (9, 11, 15)
WHITE, TEXT, SOFT, DIM = (255, 255, 255), (232, 238, 245), (158, 165, 176), (128, 134, 144)
CARD, CARD_EDGE = (20, 22, 27), (38, 41, 48)
CHOSEN, CHOSEN_EDGE = (31, 41, 50), (222, 230, 238)
CARDS = {name: (400 + i * 720, 560, 1040 + i * 720, 1391) for i, name in enumerate(('macos', 'android', 'setup'))}
WORDS = {'macos': ('macOS', '音量上键  +'), 'android': ('Android', '音量下键  −'), 'setup': ('安装与更新', '电源键')}
NOTE_Y = 1560


class Page:
    def __init__(self, fonts):
        self.image = Image.new('RGB', (WIDTH, HEIGHT), BACK)
        self.fonts = fonts

    def words(self, x, y, words, size, color, bold=False, anchor='mm'):
        font = ImageFont.truetype(str(self.fonts / f'NotoSansCJK-{"Bold" if bold else "Regular"}.ttc'), size, index=2)   # 2: SC
        ImageDraw.Draw(self.image).text((x, y), words, font=font, fill=color, anchor=anchor)

    def shape(self, box, draw):
        """DRAW(canvas, scale) in BOX of the page, with smooth edges."""
        x0, y0, x1, y1 = box
        part = self.image.crop(box).resize(((x1 - x0) * FINE, (y1 - y0) * FINE), Image.NEAREST)
        draw(ImageDraw.Draw(part))
        self.image.paste(part.resize((x1 - x0, y1 - y0), Image.LANCZOS), (x0, y0))


def monitor(d, cx, cy, back):
    f = FINE
    d.rounded_rectangle([(cx - 106) * f, (cy - 98) * f, (cx + 106) * f, (cy + 48) * f], 30 * f, fill=TEXT)
    d.rounded_rectangle([(cx - 82) * f, (cy - 74) * f, (cx + 82) * f, (cy + 24) * f], 12 * f, fill=back)
    d.rounded_rectangle([(cx - 62) * f, (cy - 56) * f, (cx + 62) * f, (cy + 6) * f], 6 * f, fill=SOFT)
    d.rectangle([(cx - 17) * f, (cy + 44) * f, (cx + 17) * f, (cy + 84) * f], fill=TEXT)
    d.rounded_rectangle([(cx - 56) * f, (cy + 78) * f, (cx + 56) * f, (cy + 98) * f], 10 * f, fill=TEXT)


def robot(d, cx, cy, back):
    f = FINE
    for side in (-1, 1):
        d.line([(cx + side * 74) * f, (cy - 92) * f, (cx + side * 44) * f, (cy - 42) * f], fill=TEXT, width=15 * f)
        for x, y in ((74, -92), (44, -42)):
            d.ellipse([(cx + side * x - 7.5) * f, (cy + y - 7.5) * f, (cx + side * x + 7.5) * f, (cy + y + 7.5) * f], fill=TEXT)
    d.pieslice([(cx - 94) * f, (cy - 66) * f, (cx + 94) * f, (cy + 122) * f], 180, 360, fill=TEXT)
    d.rounded_rectangle([(cx - 94) * f, (cy + 28) * f, (cx + 94) * f, (cy + 74) * f], 16 * f, fill=TEXT)
    d.rectangle([(cx - 94) * f, (cy + 26) * f, (cx + 94) * f, (cy + 54) * f], fill=TEXT)
    for side in (-1, 1):
        d.ellipse([(cx + side * 40 - 14) * f, (cy - 16) * f, (cx + side * 40 + 14) * f, (cy + 12) * f], fill=back)


def arrow(d, cx, cy, back):
    """Down, into a tray."""
    f = FINE
    d.rounded_rectangle([(cx - 12) * f, (cy - 98) * f, (cx + 12) * f, (cy + 20) * f], 12 * f, fill=TEXT)
    for points in (((-52, -20), (0, 32), (52, -20)), ((-96, 34), (-96, 86), (96, 86), (96, 34))):
        places = [((cx + x) * f, (cy + y) * f) for x, y in points]
        d.line(places, fill=TEXT, width=24 * f)
        for x, y in places:
            d.ellipse([x - 12 * f, y - 12 * f, x + 12 * f, y + 12 * f], fill=TEXT)


def card(page, name, chosen, there=True):
    x0, y0, x1, y1 = CARDS[name]
    back, edge = (CHOSEN, CHOSEN_EDGE) if chosen else (CARD, CARD_EDGE)
    width, height, middle = x1 - x0, y1 - y0, (x1 - x0) // 2

    def draw(d):
        f = FINE
        d.rectangle([0, 0, width * f, height * f], fill=BACK)
        d.rounded_rectangle([0, 0, width * f - 1, height * f - 1], 58 * f, fill=back, outline=edge, width=6 * f)
        {'macos': monitor, 'android': robot, 'setup': arrow}[name](d, middle, 285, back)
    page.shape((x0, y0, x1, y1), draw)
    page.words(x0 + middle, y0 + 548, WORDS[name][0], 72, WHITE if chosen else TEXT if there else DIM, bold=True)
    page.words(x0 + middle, y0 + 698, WORDS[name][1] if there else '没有安装', 48, SOFT if there else DIM)


def pages(fonts):
    """The page without its cards, every card the way it can look, and the lines under them."""
    first = Page(fonts)
    first.words(148, 130, 'UniXNU', 66, WHITE, bold=True, anchor='lm')
    first.words(WIDTH - 148, 130, 'Xiaomi Pad 6 Pro', 50, DIM, anchor='rm')
    first.words(WIDTH // 2, 420, '选择启动系统', 86, WHITE, bold=True)
    tiles = {'Page': ((0, 0, WIDTH, HEIGHT), first.image.copy())}
    for name, box in CARDS.items():
        for look, chosen, there in (('', False, True), ('Marked', True, True)) + ((('None', False, False),) if name != 'macos' else ()):
            card(first, name, chosen, there)
            tiles[name.title() + look] = (box, first.image.crop(box))
    notes = {'NoteKeys': '按一下对应的按键进入系统', 'NoteTouch': '点击选择要进入的系统，或按一下对应的按键进入系统',
             'NoteMacos': '正在启动 macOS…', 'NoteAndroid': '正在启动 Android…', 'NoteSetup': '正在启动安装与更新…', 'NoteFailed': '打不开，将启动 macOS'}
    for name, words in notes.items():
        page = Page(fonts)
        page.words(WIDTH // 2, NOTE_Y, words, 48, SOFT)
        box = (640, NOTE_Y - 40, WIDTH - 640, NOTE_Y + 40)
        tiles[name] = (box, page.image.crop(box))
    return tiles


def packed(tiles):
    """One palette of COLORS colors and, per picture, runs: a count byte, a color byte; a run goes over the ends of lines."""
    strip = Image.new('RGB', (max(p.width for _, p in tiles.values()), sum(p.height for _, p in tiles.values())), BACK)
    y = 0
    for _, picture in tiles.values():
        strip.paste(picture, (0, y))
        y += picture.height
    palette = strip.quantize(COLORS, Image.MEDIANCUT, dither=Image.NONE)
    colors = palette.getpalette()[:768]
    colors += [0] * (768 - len(colors))
    out = {}
    for name, (box, picture) in tiles.items():
        data = picture.quantize(palette=palette, dither=Image.NONE).tobytes()
        runs = bytearray()
        at = 0
        while at < len(data):
            end = at + 1
            while end < len(data) and end - at < 255 and data[end] == data[at]:
                end += 1
            runs += bytes((end - at, data[at]))
            at = end
        out[name] = (box, bytes(runs))
    return colors, out


def header(colors, tiles):
    lines = ['// Made by scripts/make-start-menu-art.py; do not edit. The words are set in Noto Sans CJK SC (SIL OFL 1.1).',
             '#ifndef START_MENU_ART_H', '#define START_MENU_ART_H',
             f'enum {{SM_WIDTH = {WIDTH}, SM_HEIGHT = {HEIGHT}}};',
             'struct sm_picture {unsigned short x, y, width, height; unsigned size; const unsigned char *runs;};',
             'static const unsigned smPalette[256] = {' +
             ','.join(f'0x{colors[i]:02x}{colors[i + 1]:02x}{colors[i + 2]:02x}' for i in range(0, 768, 3)) + '};']
    for name, (_, runs) in tiles.items():
        lines.append(f'static const unsigned char sm{name}Runs[] = {{' + ','.join(map(str, runs)) + '};')
    for name, ((x0, y0, x1, y1), runs) in tiles.items():
        lines.append(f'static const struct sm_picture sm{name} = {{{x0}, {y0}, {x1 - x0}, {y1 - y0}, {len(runs)}, sm{name}Runs}};')
    lines += ['#endif', '']
    return '\n'.join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--fonts', type=Path, required=True)
    args = parser.parse_args()
    tiles = pages(args.fonts)
    colors, runs = packed(tiles)
    HEADER.write_text(header(colors, runs))
    print(f'{HEADER.relative_to(ROOT)}: {sum(len(r) for _, r in runs.values())} bytes of pictures')


if __name__ == '__main__':
    main()
