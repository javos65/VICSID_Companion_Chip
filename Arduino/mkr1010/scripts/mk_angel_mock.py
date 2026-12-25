#!/usr/bin/env python3
# 2026 - by Jay Fox. Created with Claude MCP for Lattice XO4 and Arduino MKR.
"""mk_angel_mock.py - 1:1 mock screens of Angel Arrows (picture + text layer + sprites), for checking
the layout before the game runs on the board. Writes angel_preview/mock_*.png."""
import importlib.util, os, random
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location('g', os.path.join(HERE, 'mk_angel_gfx.py'))
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
FONT = g.build_font()


def base(pic, pal):
    p = np.array([g.rgb(c) for c in pal], np.uint8)
    return p[pic].copy()


def text(img, col, row, s, fg, bg=None):
    for i, ch in enumerate(s):
        c = ord(ch) & 127
        for y in range(8):
            for x in range(8):
                X, Y = (col + i) * 8 + x, row * 8 + y
                if FONT[c][y] & (0x80 >> x):
                    img[Y, X] = g.rgb(g.CLUT1[fg])
                elif bg is not None:
                    img[Y, X] = g.rgb(g.CLUT1[bg])


def sprite(img, name, x, y, flip=False):
    for n, gr, km, cl in g.SPRITES:
        if n == name:
            px = g.pixels(gr, km)
            pal = {1: g.CLUT1, 2: g.CLUT2, 3: g.CLUT3}[cl]
            for yy in range(21):
                for xx in range(24):
                    v = px[yy][23 - xx if flip else xx]
                    if v and 0 <= x + xx < 320 and 0 <= y + yy < 200:
                        img[y + yy, x + xx] = g.rgb(pal[v])


def snow(img, rng, n=26, rows=range(1, 25)):
    for i in range(n):
        text(img, rng.randrange(40), rng.choice(list(rows)), rng.choice('\x03\x04\x05'), rng.choice((1, 1, 9)))


def hud(img, lives=3, score=1250, peace=5, target=12, lv=1):
    text(img, 0, 0, ' ' * 40, 1, 11)
    for i in range(3):
        text(img, 1 + i, 0, '\x01' if i < lives else '\x02', 7 if i < lives else 14, 11)
    text(img, 6, 0, 'LOVE', 2, 11)
    text(img, 11, 0, '%06d' % score, 1, 11)
    text(img, 19, 0, 'PEACE', 6, 11)
    n = peace * 10 // target
    for i in range(10):
        text(img, 25 + i, 0, '\x06' if i < n else '\x07', 13 if i < n else 14, 11)
    text(img, 37, 0, 'L%d' % lv, 9, 11)


def main():
    rng = random.Random(5)
    # level 1 in play
    img = base(g.level1(), g.PAL_L1)
    snow(img, rng)
    sprite(img, 'ANGEL_MID', 70, 80)
    sprite(img, 'ARROW', 104, 80)
    sprite(img, 'ARROW', 170, 80)
    sprite(img, 'SNOWMAN1', 240, 158, flip=True)
    sprite(img, 'SNOWMAN_HAPPY', 150, 158, flip=True)
    sprite(img, 'CLOUD1', 200, 34)
    sprite(img, 'HEART1', 120, 40)
    sprite(img, 'SNOWBALL', 205, 120)
    hud(img)
    Image.fromarray(img).save(os.path.join(g.PV, 'mock_level1.png'))
    # level 2 in play
    img = base(g.level2(), g.PAL_L2)
    snow(img, rng)
    sprite(img, 'ANGEL_UP', 220, 100, flip=True)
    sprite(img, 'ARROW', 186, 100, flip=True)
    sprite(img, 'IMP1', 120, 90)
    sprite(img, 'IMP_HAPPY', 60, 60)
    sprite(img, 'CLOUD2', 150, 30)
    sprite(img, 'BOLT', 150, 50)
    sprite(img, 'SNOWMAN2', 40, 160, flip=True)
    sprite(img, 'ICE', 150, 100)
    hud(img, lives=2, score=7450, peace=11, target=16, lv=2)
    Image.fromarray(img).save(os.path.join(g.PV, 'mock_level2.png'))
    # title
    img = base(g.title(), g.PAL_T)
    snow(img, rng, rows=range(1, 21))
    for i, (x, y) in enumerate(((112, 100), (140, 70), (125, 30), (160, 5))):
        sprite(img, 'HEART1' if i & 1 else 'HEART2', x, y)
    text(img, 11, 21, ' PRESS B TO START ', 2, 11)
    text(img, 0, 23, ' ' * 40, 1, 11)
    text(img, 0, 24, ' ' * 40, 1, 11)
    text(img, 1, 23, 'STICK FLY  B ARROW  Y PAUSE', 14, 11)
    text(img, 30, 23, 'HI 000000', 2, 11)
    text(img, 1, 24, 'MKR 1010+XO4', 9, 11)
    text(img, 15, 24, 'GAMEPAD CONNECTED', 13, 11)
    Image.fromarray(img).save(os.path.join(g.PV, 'mock_title.png'))
    # level intro with banner
    pic = g.level1()
    bn = g.banner('LEVEL 1', 176, 36, 22)
    pic[60:96, 72:248] = bn
    img = base(pic, g.PAL_L1)
    hud(img, peace=0)
    text(img, 4, 13, ' ' * 32, 1, 11)
    text(img, 11, 13, 'THE SNOWY VILLAGE', 2, 11)
    text(img, 2, 15, ' ' * 36, 1, 11)
    text(img, 4, 15, 'SHOOT LOVE ARROWS AT THE GRUMPS', 1, 11)
    text(img, 4, 16, ' ' * 32, 1, 11)
    text(img, 9, 16, 'AND CATCH THE HEARTS!', 6, 11)
    sprite(img, 'ANGEL_MID', 40, 80)
    Image.fromarray(img).save(os.path.join(g.PV, 'mock_intro.png'))
    print('mock screens written')


if __name__ == '__main__':
    main()
