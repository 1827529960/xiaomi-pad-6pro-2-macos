#!/usr/bin/env python3
"""Draw the start screen's logo and write it as BootScreenArt.h for the firmware and the kernel, which only copy pixels.

The outline is the apple of Simple Icons (CC0 1.0). Run it again after a change of the size and commit the header:
  scripts/make-boot-screen-art.py"""
import re
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
HEADER = ROOT / 'firmware/Platforms/Xiaomi/liuqinPkg/Drivers/BootScreenDxe/BootScreenArt.h'
HEIGHT = 232   # of the logo, on a picture of 2880 x 1800
MIDDLE = (1440, 820)
FINE = 8       # drawn this much larger and made smaller, which smooths the edge
OUTLINE = ('M12.152 6.896c-.948 0-2.415-1.078-3.96-1.04-2.04.027-3.91 1.183-4.961 3.014-2.117 3.675-.546 9.103 1.519 12.09 1.013 1.454 '
           '2.208 3.09 3.792 3.039 1.52-.065 2.09-.987 3.935-.987 1.831 0 2.35.987 3.96.948 1.637-.026 2.676-1.48 3.676-2.948 1.156-1.688 '
           '1.636-3.325 1.662-3.415-.039-.013-3.182-1.221-3.22-4.857-.026-3.04 2.48-4.494 2.597-4.559-1.429-2.09-3.623-2.324-4.39-2.376'
           '-2-.156-3.675 1.09-4.61 1.09z'
           'M15.53 3.83c.843-1.012 1.4-2.427 1.245-3.83-1.207.052-2.662.805-3.532 1.818-.78.896-1.454 2.338-1.273 3.714 1.338.104 '
           '2.715-.688 3.559-1.701')


def polygons(path):
    """The corners of PATH (M, c and z only), each curve in 24 steps."""
    out, at = [], (0.0, 0.0)
    for command, numbers in re.findall(r'([Mcz])([^Mcz]*)', path):
        values = [float(v) for v in re.findall(r'-?(?:\d+\.\d+|\.\d+|\d+)', numbers)]
        if command == 'M':
            at = tuple(values)
            out.append([at])
        for i in range(0, len(values) if command == 'c' else 0, 6):
            p = [at] + [(at[0] + values[i + k], at[1] + values[i + k + 1]) for k in (0, 2, 4)]
            for step in range(1, 25):
                t = step / 24
                w = ((1 - t) ** 3, 3 * t * (1 - t) ** 2, 3 * t * t * (1 - t), t ** 3)
                out[-1].append(tuple(sum(a * q[axis] for a, q in zip(w, p)) for axis in (0, 1)))
            at = p[3]
    return out


def main():
    shapes = polygons(OUTLINE)
    xs, ys = zip(*(p for shape in shapes for p in shape))
    scale = HEIGHT / (max(ys) - min(ys))
    width = round((max(xs) - min(xs)) * scale)
    big = Image.new('L', (width * FINE, HEIGHT * FINE))
    for shape in shapes:
        ImageDraw.Draw(big).polygon([((x - min(xs)) * scale * FINE, (y - min(ys)) * scale * FINE) for x, y in shape], fill=255)
    data = [round(v / 17) for v in big.resize((width, HEIGHT), Image.BOX).tobytes()]
    runs, at = [], 0
    while at < len(data):
        end = at
        while end < len(data) and end - at < 255 and data[end] == data[at]:
            end += 1
        runs += [end - at, data[at]]
        at = end
    HEADER.write_text('\n'.join([
        '// Made by scripts/make-boot-screen-art.py; do not edit. The outline is that of Simple Icons (CC0 1.0).',
        '#ifndef BOOT_SCREEN_ART_H', '#define BOOT_SCREEN_ART_H',
        f'enum {{BS_LOGO_X = {MIDDLE[0] - width // 2}, BS_LOGO_Y = {MIDDLE[1] - HEIGHT // 2}, BS_LOGO_WIDTH = {width}, BS_LOGO_HEIGHT = {HEIGHT}}};',
        '// Runs over the ends of lines: a count, a level from 0 (black) to 15 (white).',
        f'static const unsigned char bsLogo[{len(runs)}] = {{' + ','.join(map(str, runs)) + '};', '#endif', '']))
    print(f'{HEADER.relative_to(ROOT)}: {width} x {HEIGHT}, {len(runs)} bytes')


if __name__ == '__main__':
    main()
