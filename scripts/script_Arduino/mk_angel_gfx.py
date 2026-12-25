#!/usr/bin/env python3
# 2026 - by Jay Fox. Created with Claude MCP for Lattice XO4 and Arduino MKR.
# resources : https://github.com/javos65/XO4_Companion_Archive
"""mk_angel_gfx.py - all graphics of the Angel Arrows game (mkr1010/AngelArrows), drawn from scratch.

Writes into ../../mkr1010/AngelArrows:
  aa_gfx.h     palettes (CLUT1-3), sprites (24 x 21, 4 bit), bounding boxes, own 8 x 8 font
  aa_bg.h      3 bitmaps 320 x 200 x 4 bit (title, level 1 snowy village, level 2 aurora) + their CLUT0
  aa_banner.h  banners (LEVEL 1, LEVEL 2, GAME OVER, PEACE ON EARTH, MERRY CHRISTMAS)
and 1:1 PNG previews into ./angel_preview.

CLUT0 entries 13, 14, 15 are the same in every bitmap palette (dark red, gold, white): the banners
use only these, so a banner can be drawn over any level picture.
Usage: python -I mk_angel_gfx.py
"""
import math, os, random
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, '..', '..', 'mkr1010', 'AngelArrows'))
PV = os.path.join(HERE, 'angel_preview')
FONTS = r'C:\Windows\Fonts'
W, H = 320, 200
FIX = [0x7A0E1E, 0xFFD040, 0xFFFFFF]          # CLUT0 13, 14, 15 in every bitmap palette


def rgb(c):
    return ((c >> 16) & 255, (c >> 8) & 255, c & 255)


# ============================================================ sprite palettes
CLUT1 = [0x000000, 0xFFFFFF, 0xFFD84A, 0xC88A1E, 0xFFCFA8, 0xE09878, 0xFF5C9A, 0xE0203A,
         0x8A1028, 0xC4E6FF, 0x7FA8E0, 0x101018, 0x8B5A2B, 0x5AD25A, 0x8C8CA8, 0x3C2A6E]
CLUT2 = [0x000000, 0xF4F8FF, 0xC8D4E8, 0x8496B4, 0x141418, 0xFF8A1E, 0xC0281E, 0x585C78,
         0x8C90AC, 0xC4C8DC, 0xFFE640, 0x46B4FF, 0x1E5AC0, 0xE0F4FF, 0xFF2828, 0x6E4A2A]
CLUT3 = [0x000000, 0xFFFFFF, 0xDDE8FF, 0xFF9EC4, 0x141418, 0xFF8A1E, 0xFF4040, 0xFFD040,
         0x50D050, 0x50A0FF, 0xA060E0, 0x6CC8FF, 0x2A78D8, 0xC8D4E8, 0xE0203A, 0x6E4A2A]

K1 = {'.': 0, 'W': 1, 'G': 2, 'g': 3, 'S': 4, 's': 5, 'P': 6, 'R': 7, 'r': 8, 'I': 9, 'B': 10,
      'K': 11, 'N': 12, 'L': 13, 'Y': 14, 'V': 15}
K2 = {'.': 0, 'W': 1, 's': 2, 'd': 3, 'K': 4, 'O': 5, 'R': 6, 'D': 7, 'M': 8, 'L': 9, 'Y': 10,
      'B': 11, 'b': 12, 'I': 13, 'E': 14, 'n': 15}
K3 = {'.': 0, 'W': 1, 'w': 2, 'P': 3, 'K': 4, 'O': 5, 'R': 6, 'Y': 7, 'G': 8, 'U': 9, 'V': 10,
      'B': 11, 'b': 12, 's': 13, 'H': 14, 'n': 15}


def grid(rows):
    g = [list(r.ljust(24, '.')[:24]) for r in rows]
    while len(g) < 21:
        g.append(list('.' * 24))
    assert len(g) == 21, len(g)
    return g


def overlay(base, top):
    out = [r[:] for r in base]
    for y in range(21):
        for x in range(24):
            if top[y][x] != '.' and out[y][x] == '.':
                out[y][x] = top[y][x]
    return out


def shift(g, dy=0, dx=0):
    out = [list('.' * 24) for _ in range(21)]
    for y in range(21):
        for x in range(24):
            yy, xx = y + dy, x + dx
            if 0 <= yy < 21 and 0 <= xx < 24:
                out[yy][xx] = g[y][x]
    return out


# ---------------------------------------------------------------- the angel (CLUT1), facing right
ANGEL_BODY = grid([
    "............GGGG........",
    "...........G....G.......",
    "............GGGG........",
    "............gGGg........",
    "...........gGGSSs.......",
    "...........gGSSKSs......",
    "...........gGSSSSs..N...",
    "............gSSPS....N..",
    ".............SSSs....N..",
    "............YWWWWY...N..",
    "...........YWWWWWWSSSSN.",
    "..........YWWWWWWW...N..",
    "..........YGGGGGGY...N..",
    "..........YWWWWWWY..N...",
    ".........YWWWWWWWY......",
    ".........YWWWWWWWY......",
    "........YWWWWWWWY.......",
    ".......YWWWWWWWY........",
    "......YWWYWWWWY.........",
    ".....YYY.YYSSY..........",
    "..........s..s..........",
])
WING_UP = grid([
    "",
    ".BB.....................",
    "BIIB....................",
    "BIWIB...................",
    ".BIWIB..................",
    ".BIWWIB.................",
    "..BIWWIB................",
    "..BIIWWIB...............",
    "...BIIWWIB..............",
    "....BIIWWIB.............",
    ".....BBIIWIB............",
    "........BBIB............",
])
WING_MID = grid([
    "", "", "", "", "", "", "",
    ".BBBB...................",
    "BIIIIBBB................",
    "BIWWWWIIBB..............",
    ".BIIWWWWWIB.............",
    "..BBBIIIIIB.............",
    ".....BBBBB..............",
])
WING_DOWN = grid([
    "", "", "", "", "", "", "", "", "",
    "........BB..............",
    ".......BIIB.............",
    "......BIWIB.............",
    ".....BIWWIB.............",
    "....BIWWIB..............",
    "...BIWWIB...............",
    "..BIWWIB................",
    ".BIWIB..................",
    ".BIIB...................",
    "BIB.....................",
])
ARROW = grid([
    "", "", "", "", "", "", "",
    "..................RR....",
    "P.P..............RRRR...",
    ".P.P.............RWRRR..",
    "PPPPNNNNNNNNNNNNNNRRRRR.",
    ".P.P.............RRRRR..",
    "P.P..............RRRR...",
    "..................RR....",
])
HEART1 = grid([
    "", "", "",
    "..W.....................",
    "......RRRR...RRRR.......",
    ".....RRRRRR.RRRRRR......",
    "....RRWWRRRRRRRRRRr.....",
    "....RRWRRRRRRRRRRRr.....",
    "....RRRRRRRRRRRRRRr.....",
    "....RRRRRRRRRRRRRrr.....",
    ".....RRRRRRRRRRRrr......",
    "......RRRRRRRRRrr.......",
    ".......RRRRRRRrr......W.",
    "........RRRRRrr.........",
    ".........RRRrr..........",
    "..........Rrr...........",
    "...........r............",
])
HEART2 = grid([
    "", "", "",
    "...................W....",
    "......PPPP...PPPP.......",
    ".....PRRRRP.PRRRRP......",
    "....PRWWRRRPRRRRRRP.....",
    "....PRWRRRRRRRRRRRr.....",
    "....PRRRRRRRRRRRRRr.....",
    "....PRRRRRRRRRRRRrr.....",
    ".....PRRRRRRRRRRrr......",
    "......PRRRRRRRRrr.......",
    ".W.....PRRRRRRrr........",
    "........PRRRRrr.........",
    ".........PRRrr..........",
    "..........Prr...........",
    "...........r............",
])

# ---------------------------------------------------------------- enemies (CLUT2), happy ones (CLUT3)
SNOWMAN = grid([
    ".........KKKKK..........",
    ".........KKKKK..........",
    ".........KRRRK..........",
    ".......KKKKKKKKK........",
    "........WWWWWWW.........",
    ".......WKKWWWKKs........",
    ".......WWEKWKEWs........",
    ".......WWWWOOOOO........",
    ".......WWWKKKKWs........",
    "........sKWWWWKs........",
    ".......RRRRRRRRR........",
    "......WWWWRRWWWWs.......",
    ".nn..WWWWWRRWWWWss..nn..",
    "...nnWWWWWWKWWWWsssn....",
    "....WWWWWWWWWWWWWssd....",
    "....WWWWWWWKWWWWWssd....",
    "....WWWWWWWWWWWWWssd....",
    "....sWWWWWWKWWWWsssd....",
    ".....sWWWWWWWWWssssd....",
    "......ssssssssssdd......",
    "....dddddddddddddddd....",
])
SNOWMAN_ARMS_UP = [
    ".nn...............nn....",
    "..n..WWWWWRRWWWWss.n....",
    "...nnWWWWWWKWWWWsssn....",
]
SNOWMAN_HAPPY = grid([
    ".........KKKKK..........",
    ".........KKKKK..........",
    ".........KHHHK..........",
    ".......KKKKKKKKK........",
    "........WWWWWWW.........",
    ".......WWWWWWWWs........",
    ".......WKWWWKWWs........",
    ".......WPWOOOOOO........",
    ".......WKWWWWKWs........",
    "........sKKKKKss........",
    ".......HHHHHHHHH........",
    "......WWWWHHWWWWs.......",
    ".n...WWWWWHHWWWWss...n..",
    "..n.nWWWWWWKWWWWssn.n...",
    "...nWWWWWWWWWWWWWssn....",
    "....WWWWWWWKWWWWWsss....",
    "....WWWWWWWWWWWWWsss....",
    "....sWWWWWWKWWWWssss....",
    ".....sWWWWWWWWWsssss....",
    "......ssssssssssss......",
    "........................",
])
CLOUD = grid([
    "",
    "",
    ".........LLLL...........",
    ".......LLMMMML.LLL......",
    "......LMMMMMMMLMMML.....",
    "...LLLMMMMMMMMMMMMML....",
    "..LMMMMMMMMMMMMMMMMML...",
    ".LMMMMKKMMMMMMKKMMMML...",
    ".LMMMMMEKMMMMKEMMMMMMD..",
    "LMMMMMMMMMMMMMMMMMMMMD..",
    "LMMMMMMMKKKKKMMMMMMMMD..",
    "LMMMMMMKMMMMMKMMMMMMDD..",
    ".DMMMMMMMMMMMMMMMMMDD...",
    "..DDMMMDDMMMMDDMMDDD....",
    "....DDD..DDDD..DD.......",
])
CLOUD_RAIN = [
    "....d....d....d.........",
    "......d....d....d.......",
    "...d....d....d..........",
]
CLOUD_HAPPY = grid([
    "",
    "",
    ".........WWWW...........",
    ".......WWWWWWW.WWW......",
    "......WWWWWWWWWWWWW.....",
    "...WWWWWWWWWWWWWWWWW....",
    "..WWWWWWWWWWWWWWWWWWW...",
    ".WWWWWKWWWWWWWKWWWWWW...",
    ".WWWWKWKWWWWWKWKWWWWWw..",
    "WWWPPWWWWWWWWWWWPPWWWw..",
    "WWWWWWWKWWWWWKWWWWWWWw..",
    "WWWWWWWWKKKKKWWWWWWWww..",
    ".wWWWWWWWWWWWWWWWWWww...",
    "..wwWWWwwWWWWwwWWwww....",
    "....www.RRRRR..ww.......",
    ".......RROOOORR.........",
    "......ROOYYYYOOR........",
    ".....ROYYGGGGYYOR.......",
    ".....OYGGUUUUGGYO.......",
    "....RYGUU....UUGYR......",
    "....OYGU......UGYO......",
])
IMP = grid([
    "",
    "",
    "",
    ".....I............I.....",
    ".....II..........II.....",
    "......IbbbbbbbbbbI......",
    "......bBBBBBBBBBBb......",
    "..I..bBBKKBBBBKKBBb..I..",
    ".II..bBBBEKBBKEBBBb..II.",
    "III.bBBBBBBBBBBBBBBb.III",
    "IIIIbBBBBWKWKWBBBBBbIIII",
    ".IIIbBBBBBKKKKBBBBBbIII.",
    "..IIIbBBBBBBBBBBBBbIII..",
    "....IbbBBBBBBBBBBbbI....",
    "......bbBBBBBBBBbb......",
    ".......bBBb..bBBb.......",
    ".......bbb....bbb.......",
])
IMP_WINGS_DOWN = {  # rows 7-14 replaced: wings low
    7: ".....bBBKKBBBBKKBBb.....",
    8: ".....bBBBEKBBKEBBBb.....",
    9: "....bBBBBBBBBBBBBBBb....",
    10: "...IbBBBBWKWKWBBBBBbI...",
    11: "..IIbBBBBBKKKKBBBBBbII..",
    12: ".IIIIbBBBBBBBBBBBBbIIII.",
    13: "IIII.IbbBBBBBBBBbbI.IIII",
    14: "III...bbBBBBBBBBbb...III",
}
IMP_HAPPY = grid([
    "",
    "",
    "",
    ".....w............w.....",
    ".....ww..........ww.....",
    "......wbbbbbbbbbbw......",
    "......bBBBBBBBBBBb......",
    "..w..bBBBBBBBBBBBBb..w..",
    ".ww..bBBKBBBBBBKBBb..ww.",
    "www.bBBKBKBBBBKBKBBb.www",
    "wwwwbBPPBBBBBBBBPPBbwwww",
    ".wwwbBBBBKBBBBKBBBBbwww.",
    "..wwwbBBBBKKKKBBBBbwww..",
    "....wbbBBBBBBBBBBbbw....",
    "......bbBBBBBBBBbb......",
    ".......bBBb..bBBb.......",
    ".......bbb....bbb.......",
])
SNOWBALL = grid([
    "", "", "", "", "", "", "", "",
    "..........WWW...........",
    ".........WWWWs..........",
    ".........WWWss..........",
    "..........sss...........",
])
BOLT = grid([
    "", "",
    "...........YY...........",
    "..........YWY...........",
    ".........YWY............",
    "........YWY.............",
    ".......YWWYYYY..........",
    "........YYYWWY..........",
    "..........YWY...........",
    ".........YWY............",
    "........YWY.............",
    ".......YWWYYY...........",
    "........YYWWY...........",
    "..........YWY...........",
    ".........YY.............",
    "........Y...............",
])
ICE = grid([
    "", "", "", "", "",
    "...........I............",
    "........I..I..I.........",
    ".........IIWII..........",
    "......IIIIWWWIIII.......",
    ".........IIWII..........",
    "........I..I..I.........",
    "...........I............",
])


def mirror_grid(g):
    return [r[::-1] for r in g]


def imp2():
    g = [r[:] for r in IMP]
    for y, row in IMP_WINGS_DOWN.items():
        g[y] = list(row)
    return g


def snowman2():
    g = shift(SNOWMAN, dy=-1)
    for i, row in enumerate(SNOWMAN_ARMS_UP):
        g[11 + i] = list(row)
    g[19] = list("......ssssssssssdd......")
    g[20] = list("....dddddddddddddddd....")
    return g


def cloud2():
    g = [r[:] for r in CLOUD]
    for i, row in enumerate(CLOUD_RAIN):
        g[15 + i] = list(row)
    return g


ANGEL_UP = overlay(ANGEL_BODY, WING_UP)
ANGEL_MID = overlay(ANGEL_BODY, WING_MID)
ANGEL_DOWN = overlay(ANGEL_BODY, WING_DOWN)

# name, grid, keymap, clut number
SPRITES = [
    ('ANGEL_UP', ANGEL_UP, K1, 1), ('ANGEL_MID', ANGEL_MID, K1, 1), ('ANGEL_DOWN', ANGEL_DOWN, K1, 1),
    ('ARROW', ARROW, K1, 1), ('HEART1', HEART1, K1, 1), ('HEART2', HEART2, K1, 1),
    ('SNOWMAN1', SNOWMAN, K2, 2), ('SNOWMAN2', snowman2(), K2, 2), ('SNOWMAN_HAPPY', SNOWMAN_HAPPY, K3, 3),
    ('CLOUD1', CLOUD, K2, 2), ('CLOUD2', cloud2(), K2, 2), ('CLOUD_HAPPY', CLOUD_HAPPY, K3, 3),
    ('IMP1', IMP, K2, 2), ('IMP2', imp2(), K2, 2), ('IMP_HAPPY', IMP_HAPPY, K3, 3),
    ('SNOWBALL', SNOWBALL, K2, 2), ('BOLT', BOLT, K2, 2), ('ICE', ICE, K2, 2),
]


def pixels(g, km):
    return [[km[c] for c in row] for row in g]


def pack(px):
    out = []
    for row in px:
        for i in range(12):
            out.append((row[2 * i] << 4) | row[2 * i + 1])
    return out


def bbox(px):
    xs = [x for y in range(21) for x in range(24) if px[y][x]]
    ys = [y for y in range(21) for x in range(24) if px[y][x]]
    return min(xs), min(ys), max(xs), max(ys)


# ============================================================ own 8 x 8 font (7 rows used)
F = {}


def glyph(ch, *rows):
    F[ch] = rows


glyph('A', ".XXXX...", "XX..XX..", "XX..XX..", "XXXXXX..", "XX..XX..", "XX..XX..", "XX..XX..")
glyph('B', "XXXXX...", "XX..XX..", "XX..XX..", "XXXXX...", "XX..XX..", "XX..XX..", "XXXXX...")
glyph('C', ".XXXX...", "XX..XX..", "XX......", "XX......", "XX......", "XX..XX..", ".XXXX...")
glyph('D', "XXXX....", "XX.XX...", "XX..XX..", "XX..XX..", "XX..XX..", "XX.XX...", "XXXX....")
glyph('E', "XXXXXX..", "XX......", "XX......", "XXXXX...", "XX......", "XX......", "XXXXXX..")
glyph('F', "XXXXXX..", "XX......", "XX......", "XXXXX...", "XX......", "XX......", "XX......")
glyph('G', ".XXXX...", "XX..XX..", "XX......", "XX.XXX..", "XX..XX..", "XX..XX..", ".XXXXX..")
glyph('H', "XX..XX..", "XX..XX..", "XX..XX..", "XXXXXX..", "XX..XX..", "XX..XX..", "XX..XX..")
glyph('I', "XXXXXX..", "..XX....", "..XX....", "..XX....", "..XX....", "..XX....", "XXXXXX..")
glyph('J', "...XXX..", "....XX..", "....XX..", "....XX..", "XX..XX..", "XX..XX..", ".XXXX...")
glyph('K', "XX..XX..", "XX.XX...", "XXXX....", "XXX.....", "XXXX....", "XX.XX...", "XX..XX..")
glyph('L', "XX......", "XX......", "XX......", "XX......", "XX......", "XX......", "XXXXXX..")
glyph('M', "XX...XX.", "XXX.XXX.", "XXXXXXX.", "XX.X.XX.", "XX...XX.", "XX...XX.", "XX...XX.")
glyph('N', "XX..XX..", "XXX.XX..", "XXXXXX..", "XX.XXX..", "XX..XX..", "XX..XX..", "XX..XX..")
glyph('O', ".XXXX...", "XX..XX..", "XX..XX..", "XX..XX..", "XX..XX..", "XX..XX..", ".XXXX...")
glyph('P', "XXXXX...", "XX..XX..", "XX..XX..", "XXXXX...", "XX......", "XX......", "XX......")
glyph('Q', ".XXXX...", "XX..XX..", "XX..XX..", "XX..XX..", "XX.XXX..", "XX..XX..", ".XXX.XX.")
glyph('R', "XXXXX...", "XX..XX..", "XX..XX..", "XXXXX...", "XXXX....", "XX.XX...", "XX..XX..")
glyph('S', ".XXXX...", "XX..XX..", "XX......", ".XXXX...", "....XX..", "XX..XX..", ".XXXX...")
glyph('T', "XXXXXX..", "..XX....", "..XX....", "..XX....", "..XX....", "..XX....", "..XX....")
glyph('U', "XX..XX..", "XX..XX..", "XX..XX..", "XX..XX..", "XX..XX..", "XX..XX..", ".XXXX...")
glyph('V', "XX..XX..", "XX..XX..", "XX..XX..", "XX..XX..", "XX..XX..", ".XXXX...", "..XX....")
glyph('W', "XX...XX.", "XX...XX.", "XX...XX.", "XX.X.XX.", "XXXXXXX.", "XXX.XXX.", "XX...XX.")
glyph('X', "XX..XX..", "XX..XX..", ".XXXX...", "..XX....", ".XXXX...", "XX..XX..", "XX..XX..")
glyph('Y', "XX..XX..", "XX..XX..", "XX..XX..", ".XXXX...", "..XX....", "..XX....", "..XX....")
glyph('Z', "XXXXXX..", "....XX..", "...XX...", "..XX....", ".XX.....", "XX......", "XXXXXX..")
glyph('0', ".XXXX...", "XX..XX..", "XX.XXX..", "XXXXXX..", "XXX.XX..", "XX..XX..", ".XXXX...")
glyph('1', "..XX....", ".XXX....", "..XX....", "..XX....", "..XX....", "..XX....", "XXXXXX..")
glyph('2', ".XXXX...", "XX..XX..", "....XX..", "...XX...", "..XX....", ".XX.....", "XXXXXX..")
glyph('3', ".XXXX...", "XX..XX..", "....XX..", "..XXX...", "....XX..", "XX..XX..", ".XXXX...")
glyph('4', "...XXX..", "..XXXX..", ".XX.XX..", "XX..XX..", "XXXXXXX.", "....XX..", "....XX..")
glyph('5', "XXXXXX..", "XX......", "XXXXX...", "....XX..", "....XX..", "XX..XX..", ".XXXX...")
glyph('6', ".XXXX...", "XX......", "XX......", "XXXXX...", "XX..XX..", "XX..XX..", ".XXXX...")
glyph('7', "XXXXXX..", "....XX..", "...XX...", "..XX....", "..XX....", "..XX....", "..XX....")
glyph('8', ".XXXX...", "XX..XX..", "XX..XX..", ".XXXX...", "XX..XX..", "XX..XX..", ".XXXX...")
glyph('9', ".XXXX...", "XX..XX..", "XX..XX..", ".XXXXX..", "....XX..", "....XX..", ".XXXX...")
glyph('.', "........", "........", "........", "........", "........", "..XX....", "..XX....")
glyph(',', "........", "........", "........", "........", "........", "..XX....", "..XX....", ".XX.....")
glyph('!', "..XX....", "..XX....", "..XX....", "..XX....", "..XX....", "........", "..XX....")
glyph('?', ".XXXX...", "XX..XX..", "....XX..", "...XX...", "..XX....", "........", "..XX....")
glyph(':', "........", "..XX....", "..XX....", "........", "..XX....", "..XX....", "........")
glyph('-', "........", "........", "........", ".XXXX...", "........", "........", "........")
glyph('=', "........", "........", "XXXXXX..", "........", "XXXXXX..", "........", "........")
glyph('+', "........", "..XX....", "..XX....", "XXXXXX..", "..XX....", "..XX....", "........")
glyph("'", "..XX....", "..XX....", ".XX.....", "........", "........", "........", "........")
glyph('&', ".XXX....", "XX.XX...", ".XXX....", ".XXX.XX.", "XX.XXX..", "XX..XX..", ".XXX.XX.")
glyph('/', ".....XX.", "....XX..", "...XX...", "..XX....", ".XX.....", "XX......", "........")
glyph('(', "...XX...", "..XX....", ".XX.....", ".XX.....", ".XX.....", "..XX....", "...XX...")
glyph(')', ".XX.....", "..XX....", "...XX...", "...XX...", "...XX...", "..XX....", ".XX.....")
glyph('[', ".XXXX...", ".XX.....", ".XX.....", ".XX.....", ".XX.....", ".XX.....", ".XXXX...")
glyph(']', ".XXXX...", "...XX...", "...XX...", "...XX...", "...XX...", "...XX...", ".XXXX...")
glyph('\x01', ".XX.XX..", "XXXXXXX.", "XXXXXXX.", "XXXXXXX.", ".XXXXX..", "..XXX...", "...X....")   # heart
glyph('\x02', ".XX.XX..", "X..X..X.", "X.....X.", "X.....X.", ".X...X..", "..X.X...", "...X....")   # empty heart
glyph('\x03', "...X....", ".X.X.X..", "..XXX...", "XXXXXXX.", "..XXX...", ".X.X.X..", "...X....")   # snowflake
glyph('\x04', "........", "........", "..X.X...", "...X....", "..X.X...", "........", "........")   # small flake
glyph('\x05', "........", "........", "........", "...XX...", "...XX...", "........", "........")   # dot flake
glyph('\x06', "........", "XXXXXXX.", "XXXXXXX.", "XXXXXXX.", "XXXXXXX.", "XXXXXXX.", "........")   # meter full
glyph('\x07', "........", "XXXXXXX.", "X.....X.", "X.....X.", "X.....X.", "XXXXXXX.", "........")   # meter empty
glyph('\x08', "...X....", "...X....", "..XXX...", "XXXXXXX.", ".XXXXX..", ".XX.XX..", "X.....X.")   # star
glyph('\x09', "...X....", "..XXX...", "..XXX...", ".XXXXX..", ".XXXXX..", "XXXXXXX.", "...X....")   # bell
glyph('\x0A', "........", "....X...", "XXXXXX..", "XXXXXXX.", "XXXXXX..", "....X...", "........")   # arrow right


def build_font():
    font = [[0] * 8 for _ in range(128)]
    for ch, rows in F.items():
        code = ord(ch)
        for y, r in enumerate(rows[:8]):
            v = 0
            for x, c in enumerate(r[:8]):
                if c == 'X':
                    v |= 0x80 >> x
            font[code][y] = v
        if 'A' <= ch <= 'Z':
            font[code + 32] = font[code]
    return font


# ============================================================ bitmaps
BAYER = (np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) + 0.5) / 16.0 - 0.5


class Canvas:
    """RGB picture + dither mask; every shape is drawn at x, x - 320 and x + 320 (seamless wrap)."""

    def __init__(self, wrap=True):
        self.img = Image.new('RGB', (W, H))
        self.msk = Image.new('L', (W, H), 0)
        self.d = ImageDraw.Draw(self.img)
        self.m = ImageDraw.Draw(self.msk)
        self.wrap = wrap

    def _offs(self):
        return (-W, 0, W) if self.wrap else (0,)

    def poly(self, pts, c, dither=False):
        for o in self._offs():
            p = [(x + o, y) for x, y in pts]
            self.d.polygon(p, fill=rgb(c))
            self.m.polygon(p, fill=255 if dither else 0)

    def rect(self, x0, y0, x1, y1, c, dither=False):
        for o in self._offs():
            self.d.rectangle((x0 + o, y0, x1 + o, y1), fill=rgb(c))
            self.m.rectangle((x0 + o, y0, x1 + o, y1), fill=255 if dither else 0)

    def ellipse(self, x0, y0, x1, y1, c, dither=False):
        for o in self._offs():
            self.d.ellipse((x0 + o, y0, x1 + o, y1), fill=rgb(c))
            self.m.ellipse((x0 + o, y0, x1 + o, y1), fill=255 if dither else 0)

    def line(self, pts, c, width=1):
        for o in self._offs():
            p = [(x + o, y) for x, y in pts]
            self.d.line(p, fill=rgb(c), width=width)
            self.m.line(p, fill=0, width=width)

    def px(self, x, y, c):
        x %= W
        if 0 <= y < H:
            self.img.putpixel((x, y), rgb(c))
            self.msk.putpixel((x, y), 0)

    def arrays(self):
        return np.asarray(self.img, float).copy(), np.asarray(self.msk, float) / 255.0

    def set_arrays(self, a, m):
        self.img = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), 'RGB')
        self.msk = Image.fromarray((np.clip(m, 0, 1) * 255).astype(np.uint8), 'L')
        self.d = ImageDraw.Draw(self.img)
        self.m = ImageDraw.Draw(self.msk)


def lerp(c0, c1, t):
    a, b = rgb(c0), rgb(c1)
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


def gradient(cv, y0, y1, stops):
    """vertical gradient rows y0..y1, stops = [(y, colour), ...], dithered"""
    a, m = cv.arrays()
    for y in range(y0, y1 + 1):
        for i in range(len(stops) - 1):
            ya, ca = stops[i]
            yb, cb = stops[i + 1]
            if ya <= y <= yb:
                t = (y - ya) / max(1, yb - ya)
                a[y, :, :] = lerp(ca, cb, t)
                break
        m[y, :] = 1.0
    cv.set_arrays(a, m)


def quantize(cv, pal, strength=44.0):
    a, m = cv.arrays()
    th = np.tile(BAYER, (H // 4 + 1, W // 4 + 1))[:H, :W]
    a = a + (th * strength * m)[..., None]
    p = np.array([rgb(c) for c in pal], float)
    d = ((a[:, :, None, :] - p[None, None, :, :]) ** 2).sum(-1)
    return np.argmin(d, axis=2).astype(np.uint8)


def pack_bitmap(idx):
    out = bytearray()
    for y in range(H):
        for x in range(0, W, 2):
            out.append((int(idx[y, x]) << 4) | int(idx[y, x + 1]))
    return bytes(out)


def to_png(idx, pal, path):
    p = np.array([rgb(c) for c in pal], np.uint8)
    Image.fromarray(p[idx], 'RGB').save(path)


def stars(cv, rng, n, y0, y1, cols, big=0):
    for i in range(n):
        x, y = rng.randrange(W), rng.randrange(y0, y1)
        cv.px(x, y, rng.choice(cols))
    for i in range(big):
        x, y = rng.randrange(W), rng.randrange(y0, y1)
        c = cols[0]
        for dx, dy in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1)):
            cv.px(x + dx, y + dy, c)


def wave(x, terms):
    return sum(a * math.sin(2 * math.pi * k * x / W + ph) for a, k, ph in terms)


def ridge(cv, base, terms, c, y_bottom, cap=None, cap_depth=0):
    pts = [(x, base - wave(x, terms)) for x in range(0, W + 1, 2)]
    cv.poly(pts + [(W, y_bottom), (0, y_bottom)], c)
    if cap is not None:
        top = min(p[1] for p in pts)
        for x, y in pts:
            if y < top + cap_depth:
                cv.rect(x, y, x + 1, top + cap_depth + (x * 7 % 3), cap)


def pine(cv, x, base, h, c_dark, c_snow=None, w=None):
    w = w or h * 0.55
    tiers = 4
    for t in range(tiers):
        ty = base - h + t * h / tiers * 0.85
        bw = w * (0.45 + 0.55 * (t + 1) / tiers)
        cv.poly([(x, ty), (x - bw / 2, ty + h / tiers * 1.25), (x + bw / 2, ty + h / tiers * 1.25)], c_dark)
        if c_snow is not None:
            cv.poly([(x, ty), (x - bw / 4, ty + h / tiers * 0.5), (x + bw / 4, ty + h / tiers * 0.5)], c_snow)


def xmas_tree(cv, x, base, h, green, dark, snow, gold, red, pink, ice, star_c, rng):
    cv.rect(x - 3, base - 8, x + 3, base, 0x3A2418)
    tiers = 5
    for t in range(tiers):
        ty = base - h + t * h / tiers * 0.82
        bw = h * 0.62 * (0.35 + 0.65 * (t + 1) / tiers)
        th = h / tiers * 1.3
        cv.poly([(x, ty), (x - bw / 2, ty + th), (x + bw / 2, ty + th)], green)
        cv.poly([(x + 1, ty + 2), (x + bw / 2, ty + th), (x + 2, ty + th)], dark)      # shaded right half
        cv.poly([(x - bw / 2, ty + th), (x + bw / 2, ty + th), (x + bw / 2 - 2, ty + th - 2),
                 (x - bw / 2 + 2, ty + th - 2)], snow)                                   # snowy edge
        # garland
        gy = ty + th * 0.62
        cv.line([(x - bw * 0.36, gy - 2), (x, gy + 2), (x + bw * 0.36, gy - 2)], gold)
        for k in range(int(bw / 6)):
            ox = rng.uniform(-bw * 0.38, bw * 0.38)
            oy = ty + th * rng.uniform(0.45, 0.9) - abs(ox) * 0.2
            cv.ellipse(x + ox - 1.5, oy - 1.5, x + ox + 1.5, oy + 1.5, rng.choice((red, pink, ice, gold)))
    sy = base - h - 2
    cv.poly([(x, sy - 7), (x + 2, sy - 2), (x + 7, sy - 2), (x + 3, sy + 1), (x + 5, sy + 6),
             (x, sy + 3), (x - 5, sy + 6), (x - 3, sy + 1), (x - 7, sy - 2), (x - 2, sy - 2)], star_c)
    cv.px(int(x), int(sy - 1), FIX[2])


def house(cv, x, base, w, h, wall, roof_snow, roof_shadow, window, dark, chimney=True):
    cv.rect(x, base - h, x + w, base, wall)
    rh = w * 0.45
    cv.poly([(x - 4, base - h + 1), (x + w / 2, base - h - rh), (x + w + 4, base - h + 1)], roof_snow)
    cv.poly([(x + w / 2, base - h - rh), (x + w + 4, base - h + 1), (x + w / 2 + 2, base - h + 1)], roof_shadow)
    cv.rect(x - 4, base - h + 1, x + w + 4, base - h + 3, roof_snow)
    if chimney:
        cx = x + w * 0.72
        cv.rect(cx, base - h - rh * 0.75, cx + 5, base - h - rh * 0.3, dark)
        cv.rect(cx - 1, base - h - rh * 0.8, cx + 6, base - h - rh * 0.75, roof_snow)
    for wx in (x + 5, x + w - 11):
        cv.rect(wx, base - h + 8, wx + 6, base - h + 15, window)
        cv.line([(wx + 3, base - h + 8), (wx + 3, base - h + 15)], wall)
        cv.line([(wx, base - h + 11), (wx + 6, base - h + 11)], wall)
        cv.rect(wx - 1, base - h + 16, wx + 7, base - h + 17, roof_snow)
    dx = x + w / 2 - 3
    cv.rect(dx, base - 11, dx + 6, base, dark)
    cv.px(int(dx + 5), base - 5, window)


# ------------------------------------------------------------------ level 1: snowy village at dusk
PAL_L1 = [0x0B0E2E, 0x1E2058, 0x3A2E7A, 0x7A4A9A, 0xD87AA0, 0xEEF4FF, 0x9AAAD8, 0x3A2230,
          0x1E5A3A, 0x14101C, 0xE02838, 0xFFF2C0, 0x5A6AA8] + FIX


def level1():
    rng = random.Random(1225)
    cv = Canvas()
    gradient(cv, 0, 150, [(0, 0x0B0E2E), (40, 0x1E2058), (78, 0x3A2E7A), (108, 0x7A4A9A), (132, 0xD87AA0),
                          (150, 0xD87AA0)])
    stars(cv, rng, 55, 9, 80, [0xFFFFFF, 0xFFF2C0, 0x9AAAD8], big=6)
    # moon with a soft halo
    cv.ellipse(232, 22, 268, 58, 0x3A2E7A, dither=True)
    cv.ellipse(238, 28, 262, 52, 0xFFF2C0)
    cv.ellipse(244, 33, 249, 38, 0xEEF4FF)
    cv.ellipse(252, 42, 256, 46, 0xEEF4FF)
    # distant snowy mountains and hills
    ridge(cv, 112, [(12, 2, 0.4), (6, 5, 1.3), (3, 9, 2.0)], 0x5A6AA8, 160, cap=0x9AAAD8, cap_depth=7)
    ridge(cv, 132, [(6, 3, 1.0), (3, 7, 0.2)], 0x9AAAD8, 160)
    # pines on the hill
    for i in range(14):
        x = rng.randrange(W)
        pine(cv, x, 140 + rng.randrange(6), rng.randrange(12, 20), 0x1E5A3A, 0xEEF4FF)
    # village
    house(cv, 8, 156, 34, 24, 0x3A2230, 0xEEF4FF, 0x9AAAD8, 0xFFD040, 0x14101C)
    house(cv, 62, 158, 28, 20, 0x7A0E1E, 0xEEF4FF, 0x9AAAD8, 0xFFD040, 0x14101C)
    # church with steeple
    cx = 112
    cv.rect(cx, 124, cx + 30, 158, 0x3A2230)
    cv.rect(cx + 9, 100, cx + 21, 124, 0x3A2230)
    cv.poly([(cx + 7, 101), (cx + 15, 78), (cx + 23, 101)], 0xEEF4FF)
    cv.poly([(cx + 15, 78), (cx + 23, 101), (cx + 16, 101)], 0x9AAAD8)
    cv.line([(cx + 15, 70), (cx + 15, 78)], 0xFFD040)
    cv.line([(cx + 12, 73), (cx + 18, 73)], 0xFFD040)
    cv.ellipse(cx + 11, 106, cx + 19, 114, 0xFFD040)
    cv.poly([(cx - 4, 125), (cx + 15, 114), (cx + 34, 125)], 0xEEF4FF)
    for wx in (cx + 4, cx + 22):
        cv.rect(wx, 132, wx + 4, 144, 0xFFD040)
        cv.ellipse(wx, 130, wx + 4, 134, 0xFFD040)
    cv.rect(cx + 12, 144, cx + 18, 158, 0x14101C)
    house(cv, 168, 157, 30, 22, 0x3A2230, 0xEEF4FF, 0x9AAAD8, 0xFFD040, 0x14101C)
    house(cv, 268, 156, 36, 25, 0x7A0E1E, 0xEEF4FF, 0x9AAAD8, 0xFFD040, 0x14101C)
    # the big Christmas tree
    xmas_tree(cv, 232, 160, 56, 0x1E5A3A, 0x14101C, 0xEEF4FF, 0xFFD040, 0xE02838, 0xD87AA0, 0x9AAAD8,
              0xFFD040, rng)
    # lamp posts
    for lx in (52, 102, 158, 206, 308):
        cv.rect(lx, 140, lx + 1, 160, 0x14101C)
        cv.ellipse(lx - 2, 136, lx + 3, 141, 0xFFF2C0)
    # snowy ground with soft drifts
    ridge(cv, 158, [(2, 4, 0.0), (1.5, 9, 1.2)], 0xEEF4FF, 200)
    a, m = cv.arrays()
    for y in range(162, 200):
        for x in range(W):
            v = 0.5 + 0.5 * math.sin(2 * math.pi * (3 * x / W) + y * 0.21) * math.sin(2 * math.pi * 5 * x / W + 1)
            if v > 0.72 and (a[y, x] == rgb(0xEEF4FF)).all():
                a[y, x] = lerp(0xEEF4FF, 0x9AAAD8, min(1.0, (v - 0.72) * 3.2))
                m[y, x] = 1.0
    cv.set_arrays(a, m)
    # footpath
    for x in range(0, W, 1):
        y = 186 + int(2 * math.sin(2 * math.pi * 2 * x / W))
        cv.px(x, y, 0x9AAAD8)
        if x % 7 < 3:
            cv.px(x, y + 1, 0x9AAAD8)
    return quantize(cv, PAL_L1)


# ------------------------------------------------------------------ level 2: aurora over the north pole
PAL_L2 = [0x050818, 0x0E1838, 0x1C2C5A, 0x20C890, 0x9CFFD0, 0x7040B0, 0x4A5A90, 0xEEF4FF,
          0x9AAAD8, 0x0E3A2A, 0x08060E, 0x6AB0D8, 0xC02838] + FIX


def level2():
    rng = random.Random(2512)
    cv = Canvas()
    gradient(cv, 0, 165, [(0, 0x050818), (70, 0x0E1838), (130, 0x1C2C5A), (165, 0x1C2C5A)])
    stars(cv, rng, 80, 6, 120, [0xFFFFFF, 0x9AAAD8, 0x6AB0D8], big=8)
    # aurora curtains
    a, m = cv.arrays()
    for x in range(W):
        yc = 44 + wave(x, [(12, 2, 0.3), (6, 5, 1.7), (3, 11, 0.6)])
        streak = 0.78 + 0.22 * math.sin(2 * math.pi * 23 * x / W) * math.sin(2 * math.pi * 3 * x / W + 0.8)
        for y in range(4, 110):
            d = y - yc
            if -26 < d < 34:
                if d >= 0:
                    t = math.exp(-((d / 16.0) ** 2))
                    col = lerp(0x20C890, 0x9CFFD0, max(0.0, 1 - d / 6.0)) if d < 6 else rgb(0x20C890)
                else:
                    t = math.exp(-((d / 13.0) ** 2)) * 0.95
                    col = lerp(0x20C890, 0x7040B0, min(1.0, -d / 7.0))
                t *= streak
                a[y, x] = a[y, x] * (1 - t) + np.array(col) * t
                m[y, x] = 1.0
    cv.set_arrays(a, m)
    stars(cv, rng, 20, 60, 120, [0xFFFFFF], big=0)
    # the moon
    cv.ellipse(52, 18, 72, 38, 0xEEF4FF)
    cv.ellipse(56, 22, 60, 26, 0x9AAAD8)
    # big snowy mountains (light from the left)
    peaks = [(0, 70), (40, 112), (78, 64), (120, 118), (160, 76), (205, 120), (246, 60), (290, 110), (320, 70)]
    for i in range(len(peaks) - 1):
        (x0, y0), (x1, y1) = peaks[i], peaks[i + 1]
    pts = [(x, y + 40) for x, y in peaks]
    cv.poly(pts + [(W, 170), (0, 170)], 0x4A5A90)
    for i in range(len(peaks) - 1):
        (x0, y0), (x1, y1) = pts[i], pts[i + 1]
        if y1 > y0:              # down slope to the right: lit side = snow
            cv.poly([(x0, y0), (x1, y1), (x1 - (x1 - x0) * 0.35, y1)], 0xEEF4FF)
            cv.poly([(x0, y0), (x0 + (x1 - x0) * 0.25, y0 + (y1 - y0) * 0.45), (x0 + 3, y0 + 3)], 0xEEF4FF)
        else:                    # up slope: snow cap near the peak only
            cv.poly([(x1, y1), (x1 - (x1 - x0) * 0.3, y1 + (y0 - y1) * 0.3), (x1 - 2, y1 + 6)], 0x9AAAD8)
    # pine forest
    for i in range(60):
        x = (i * 16 + rng.randrange(10)) % W
        pine(cv, x, 168 + rng.randrange(4), rng.randrange(14, 30), 0x0E3A2A, 0x9AAAD8 if i % 3 == 0 else None)
    # santa's workshop
    wx = 196
    cv.rect(wx, 146, wx + 40, 170, 0xC02838)
    cv.poly([(wx - 5, 147), (wx + 20, 128), (wx + 45, 147)], 0xEEF4FF)
    cv.poly([(wx + 20, 128), (wx + 45, 147), (wx + 21, 147)], 0x9AAAD8)
    for k in range(3):
        cv.rect(wx + 4 + 13 * k, 152, wx + 10 + 13 * k, 159, FIX[1])
    cv.rect(wx + 16, 160, wx + 24, 170, 0x08060E)
    cv.rect(wx + 28, 128, wx + 33, 140, 0x08060E)
    # candy cane pole
    for y in range(140, 171):
        cv.rect(wx + 50, y, wx + 52, y, 0xC02838 if (y // 3) % 2 else 0xFFFFFF)
    cv.ellipse(wx + 48, 136, wx + 54, 142, FIX[1])
    # frozen lake and snow banks
    cv.rect(0, 170, W, 200, 0x6AB0D8)
    a, m = cv.arrays()
    for y in range(171, 200):
        for x in range(W):
            r = 0.5 + 0.5 * math.sin(2 * math.pi * 17 * x / W + y * 0.9) * math.sin(2 * math.pi * 2 * x / W)
            if r > 0.78:
                a[y, x] = lerp(0x6AB0D8, 0x20C890, (r - 0.78) * 4)
                m[y, x] = 1.0
            elif r < 0.12:
                a[y, x] = rgb(0x9AAAD8)
    cv.set_arrays(a, m)
    ridge(cv, 192, [(3, 3, 0.5), (2, 7, 2.0)], 0xEEF4FF, 200)
    ridge(cv, 173, [(2, 5, 1.0)], 0xEEF4FF, 176)
    return quantize(cv, PAL_L2)


# ------------------------------------------------------------------ title
PAL_T = [0x080C28, 0x161E50, 0x2A2A70, 0x4A3A8A, 0xEEF4FF, 0x9AAAD8, 0x1E6A3A, 0x0E3A22,
         0xFFCFA8, 0xC88A1E, 0xBFE4FF, 0xFF5C9A, 0xD8203A] + FIX


def text_mask(text, font_file, size, stroke=0):
    f = ImageFont.truetype(os.path.join(FONTS, font_file), size)
    l, t, r, b = f.getbbox(text, stroke_width=stroke)
    im = Image.new('L', (r - l + 4, b - t + 4), 0)
    ImageDraw.Draw(im).text((2 - l, 2 - t), text, font=f, fill=255, stroke_width=stroke, stroke_fill=255)
    return im


def paste_mask(cv, mask, x, y, colour_fn, dither=False):
    a, m = cv.arrays()
    mk = np.asarray(mask, float) / 255.0
    hh, ww = mk.shape
    for yy in range(hh):
        for xx in range(ww):
            if mk[yy, xx] > 0.5 and 0 <= y + yy < H and 0 <= x + xx < W:
                a[y + yy, x + xx] = colour_fn(xx, yy, ww, hh)
                m[y + yy, x + xx] = 1.0 if dither else 0.0
    cv.set_arrays(a, m)


# ------------------------------------------------------------------ high-res angel (title, game over, win)
SS = 4                                           # supersampling


def _ell_pts(cx, cy, rx, ry, ang=0.0, n=48):
    ca, sa = math.cos(ang), math.sin(ang)
    return [(cx + rx * math.cos(t) * ca - ry * math.sin(t) * sa, cy + rx * math.cos(t) * sa + ry * math.sin(t) * ca)
            for t in (2 * math.pi * i / n for i in range(n))]


def _heart_pts(cx, cy, s, n=64):
    pts = []
    for i in range(n):
        t = 2 * math.pi * i / n
        x = 16 * math.sin(t) ** 3
        y = -(13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t))
        pts.append((cx + x * s / 16, cy + y * s / 16))
    return pts


class _AD:
    """drawing in design units (angel about 104 x 76), origin moved by oy so raised arms fit"""

    def __init__(self, scale, oy=16):
        self.k = SS * scale
        self.oy = oy
        self.im = Image.new('RGBA', (int(112 * self.k), int(100 * self.k)), (0, 0, 0, 0))
        self.d = ImageDraw.Draw(self.im)

    def _p(self, pts):
        return [(x * self.k, (y + self.oy) * self.k) for x, y in pts]

    def poly(self, pts, c):
        self.d.polygon(self._p(pts), fill=rgb(c) + (255,))

    def ell(self, cx, cy, rx, ry, c, ang=0.0):
        self.poly(_ell_pts(cx, cy, rx, ry, ang), c)

    def line(self, pts, c, w):
        self.d.line(self._p(pts), fill=rgb(c) + (255,), width=max(1, int(round(w * self.k))), joint='curve')
        for x, y in (pts[0], pts[-1]):          # round caps
            self.ell(x, y, w / 2, w / 2, c)

    def ring(self, cx, cy, rx, ry, c, w, ang=0.0):
        p = _ell_pts(cx, cy, rx, ry, ang, 64)
        self.line(p + [p[0]], c, w)


A_WHITE, A_SH, A_DK, A_GOLD, A_GOLDD = 0xFFFFFF, 0xBFE4FF, 0x9AAAD8, 0xFFD040, 0xC88A1E
A_SKIN, A_PINK, A_RED, A_EYE, A_ICE = 0xFFCFA8, 0xFF5C9A, 0xD8203A, 0x101018, 0x6AB0D8


def _wing(ad, sx, sy, a0, a1, n, L, wd, c_out, c_in):
    for i in range(n):                           # long flight feathers, outer first
        a = math.radians(a0 + (a1 - a0) * i / (n - 1))
        ln = L * (1.0 - 0.38 * i / (n - 1))
        cx, cy = sx + math.cos(a) * ln / 2, sy - math.sin(a) * ln / 2
        ad.ell(cx, cy, ln / 2, wd / 2, c_out, -a)
        ad.ell(cx + math.cos(a) * 0.6, cy - math.sin(a) * 0.6, ln / 2 - 1.2, wd / 2 - 1.1, c_in, -a)
    am = math.radians((a0 + a1) / 2)             # coverts near the shoulder
    for j, f in enumerate((0.45, 0.3)):
        cx, cy = sx + math.cos(am) * L * f / 1.6, sy - math.sin(am) * L * f / 1.6
        ad.ell(cx, cy, L * f / 1.5, wd * 0.9, c_out, -am)
        ad.ell(cx, cy, L * f / 1.5 - 1.2, wd * 0.9 - 1.2, A_WHITE if j else c_in, -am)


def _head(ad, hx, hy, face, halo_ang=0.0):
    ad.ring(hx, hy - 12, 10, 3.2, A_GOLDD, 2.4, halo_ang)
    ad.ring(hx, hy - 12.4, 10, 3.2, A_GOLD, 1.4, halo_ang)
    for cx, cy, r in ((-6, -4, 5), (-2, -7, 5), (3, -7, 5), (7, -4, 4), (-8, 1, 4.5), (-7, 5, 4)):
        ad.ell(hx + cx, hy + cy, r, r, A_GOLDD)
    for cx, cy, r in ((-6, -5, 4), (-2, -8, 4), (3, -8, 4), (7, -5, 3), (-8, 0, 3.5), (-7, 4, 3)):
        ad.ell(hx + cx, hy + cy, r, r, A_GOLD)
    ad.ell(hx + 2, hy + 1, 6.6, 6.6, A_SKIN)
    ad.ell(hx + 4, hy - 5, 4.5, 2.4, A_GOLD, 0.3)          # fringe
    ad.ell(hx - 4, hy - 8, 1.6, 1.0, A_WHITE, -0.4)        # hair shine
    if face == 'open':
        ad.ell(hx + 5, hy + 0.5, 0.9, 1.4, A_EYE)
    elif face == 'happy':
        ad.line([(hx + 3.8, hy + 1), (hx + 5, hy - 0.4), (hx + 6.2, hy + 1)], A_EYE, 0.8)
        ad.line([(hx + 4.5, hy + 4.2), (hx + 6, hy + 4.8), (hx + 7.2, hy + 3.8)], A_RED, 0.7)
    else:                                       # sad: eye closed, tear
        ad.line([(hx + 3.8, hy + 1.6), (hx + 6.2, hy + 1.6)], A_EYE, 0.8)
        ad.ell(hx + 6, hy + 5, 1.0, 1.6, A_ICE)
    ad.ell(hx + 6, hy + 3.4, 1.3, 0.8, A_PINK)


def _robe(ad, pts, belt_y, hem):
    ad.poly(pts, A_WHITE)
    x0 = min(p[0] for p in pts)
    top = min(p[1] for p in pts)
    bot = max(p[1] for p in pts)
    ad.poly([(pts[0][0], top), (pts[0][0] + 4, top), (x0 + 9, bot), (x0 + 2, bot - 1)], A_SH)
    ad.line([(pts[0][0] + 7, belt_y + 3), (pts[0][0] + 3, bot - 2)], A_DK, 1.0)
    ad.line([(pts[1][0] - 3, belt_y + 3), (pts[1][0] + 1, bot - 2)], A_DK, 1.0)
    ad.line([(pts[0][0] - 1, belt_y), (pts[1][0] + 1, belt_y)], A_GOLDD, 2.2)
    ad.line([(pts[0][0] - 1, belt_y - 0.4), (pts[1][0] + 1, belt_y - 0.4)], A_GOLD, 1.0)
    ad.line(hem, A_GOLD, 1.6)


def _star(ad, x, y, r, c):
    ad.poly([(x, y - r), (x + r * 0.25, y - r * 0.25), (x + r, y), (x + r * 0.25, y + r * 0.25),
             (x, y + r), (x - r * 0.25, y + r * 0.25), (x - r, y), (x - r * 0.25, y - r * 0.25)], c)


def angel_art(pose, scale, outline):
    """RGBA angel at 1:1 (cropped), drawn 4x and reduced; 1 px outline in colour outline"""
    ad = _AD(scale)
    if pose == 'shoot':
        _wing(ad, 47, 30, 98, 172, 6, 38, 8, A_DK, A_SH)
        _wing(ad, 49, 31, 108, 186, 6, 34, 8, A_SH, A_WHITE)
        ad.ell(44, 67, 2.8, 1.6, A_SKIN); ad.ell(52, 68, 2.8, 1.6, A_SKIN)
        _robe(ad, [(45, 26), (59, 26), (70, 62), (64, 66), (50, 68), (36, 66), (32, 62)], 39,
              [(34, 63), (50, 66.5), (68, 62)])
        ad.line([(55, 31), (61, 33)], A_SH, 4.2)                 # back arm, drawing the string
        ad.ell(62, 33, 2.4, 2.4, A_SKIN)
        bow = [(66 + 18 * math.cos(math.radians(t)), 32 + 18 * math.sin(math.radians(t))) for t in range(-62, 63, 4)]
        ad.line([bow[0], (62, 33), bow[-1]], A_WHITE, 0.6)        # string
        ad.line(bow, A_GOLDD, 2.4); ad.line(bow, A_GOLD, 1.1)
        ad.line([(60, 33), (93, 33)], A_GOLDD, 1.2)                # arrow
        ad.poly([(60, 33), (64, 33), (62, 30), (58, 30)], A_PINK)
        ad.poly([(60, 33), (64, 33), (62, 36), (58, 36)], A_PINK)
        ad.poly(_heart_pts(97, 33, 6.4), A_RED); ad.poly(_heart_pts(97, 32.6, 4.8), A_PINK)
        ad.ell(95.4, 30.6, 1.1, 0.7, A_WHITE, -0.5)
        ad.line([(57, 29), (82, 32)], A_WHITE, 4.2)               # front arm holding the bow
        ad.line([(58, 30.6), (81, 33.4)], A_SH, 1.0)
        ad.ell(83, 32, 2.6, 2.6, A_SKIN)
        _head(ad, 52, 17, 'open')
    elif pose == 'sad':
        _wing(ad, 46, 34, 175, 238, 6, 32, 8, A_DK, A_SH)
        _wing(ad, 48, 35, 185, 250, 6, 29, 8, A_SH, A_WHITE)
        arch = [(66 + 26 * i / 20, 66 - 7 * (1 - ((i - 10) / 10) ** 2)) for i in range(21)]
        ad.line([arch[0], arch[-1]], A_WHITE, 0.6)                 # dropped bow
        ad.line(arch, A_GOLDD, 2.4); ad.line(arch, A_GOLD, 1.1)
        _robe(ad, [(46, 30), (60, 30), (74, 64), (58, 67), (40, 67), (28, 64)], 41,
              [(30, 65), (50, 67.5), (72, 64)])
        ad.line([(57, 33), (60, 46)], A_WHITE, 4.2)
        ad.ell(60, 48, 2.4, 2.4, A_SKIN)
        _head(ad, 54, 22, 'sad', -0.35)
    else:                                         # joy: arms up with a big heart
        _wing(ad, 47, 30, 92, 162, 6, 38, 8, A_DK, A_SH)
        _wing(ad, 49, 31, 104, 176, 6, 34, 8, A_SH, A_WHITE)
        ad.ell(44, 67, 2.8, 1.6, A_SKIN); ad.ell(52, 68, 2.8, 1.6, A_SKIN)
        _robe(ad, [(45, 26), (59, 26), (70, 62), (64, 66), (50, 68), (36, 66), (32, 62)], 39,
              [(34, 63), (50, 66.5), (68, 62)])
        ad.line([(55, 30), (66, 17)], A_SH, 4.2)                  # back arm
        ad.poly(_heart_pts(74, 12, 13), A_RED); ad.poly(_heart_pts(74, 11.4, 11), A_PINK)
        ad.ell(69.5, 7.5, 2.6, 1.5, A_WHITE, -0.6)
        ad.ell(66, 17, 2.4, 2.4, A_SKIN)
        ad.line([(57, 29), (78, 22)], A_WHITE, 4.2)               # front arm, heart held up high
        ad.ell(80, 21, 2.4, 2.4, A_SKIN)
        _head(ad, 52, 17, 'happy')
        for x, y, r in ((90, 0, 3.5), (62, -2, 2.8), (94, 24, 2.5), (86, 36, 2.2)):
            _star(ad, x, y, r, A_GOLD)
    small = ad.im.resize((ad.im.width // SS, ad.im.height // SS), Image.BOX)
    arr = np.asarray(small).copy()
    solid = arr[:, :, 3] > 115
    dil = solid.copy()
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            dil |= np.roll(np.roll(solid, dy, 0), dx, 1)
    edge = dil & (arr[:, :, 3] < 200)
    arr[edge, :3] = rgb(outline)
    arr[edge, 3] = 255
    ys, xs = np.nonzero(arr[:, :, 3] > 20)
    return Image.fromarray(arr[ys.min():ys.max() + 1, xs.min():xs.max() + 1], 'RGBA')


def emblem(pose, scale, pal, skip):
    """angel for an end screen, indices of pal (0 = transparent), never the cycling entries in skip"""
    outline = 0x101018
    arr = np.asarray(angel_art(pose, scale, outline), float)
    h, w = arr.shape[:2]
    w2 = w + (w & 1)
    allowed = [i for i in range(1, 16) if i not in skip]
    p = np.array([rgb(pal[i]) for i in allowed], float)
    idx = np.zeros((h, w2), np.uint8)
    for y in range(h):
        for x in range(w):
            if arr[y, x, 3] > 110:
                d = ((p - arr[y, x, :3]) ** 2).sum(1)
                idx[y, x] = allowed[int(np.argmin(d))]
    return idx


def title():
    rng = random.Random(77)
    cv = Canvas(wrap=False)
    gradient(cv, 0, 199, [(0, 0x080C28), (60, 0x161E50), (110, 0x2A2A70), (150, 0x4A3A8A), (199, 0x4A3A8A)])
    stars(cv, rng, 70, 4, 140, [0xFFFFFF, 0xBFE4FF, 0x9AAAD8], big=8)
    # snow hills
    ridge(cv, 160, [(6, 1, 0.3), (3, 3, 1.0)], 0x9AAAD8, 200)
    ridge(cv, 172, [(4, 2, 2.0), (2, 5, 0.4)], 0xEEF4FF, 200)
    for i in range(9):
        x = rng.randrange(0, 200)
        pine(cv, x, 162 + rng.randrange(5), rng.randrange(14, 24), 0x0E3A22, 0xEEF4FF)
    # the big tree with gifts
    xmas_tree(cv, 262, 186, 104, 0x1E6A3A, 0x0E3A22, 0xEEF4FF, 0xFFD040, 0xD8203A, 0xFF5C9A, 0xBFE4FF,
              0xFFD040, rng)
    for gx, gw, gh, c, rb in ((222, 18, 14, 0xD8203A, 0xFFD040), (290, 16, 12, 0xFF5C9A, 0xFFFFFF),
                              (243, 12, 10, 0xBFE4FF, 0xD8203A), (306, 12, 16, 0x7A0E1E, 0xFFD040)):
        cv.rect(gx, 190 - gh, gx + gw, 190, c)
        cv.rect(gx + gw // 2 - 1, 190 - gh, gx + gw // 2 + 1, 190, rb)
        cv.rect(gx, 190 - gh + gh // 2 - 1, gx + gw, 190 - gh + gh // 2, rb)
        cv.ellipse(gx + gw // 2 - 4, 190 - gh - 3, gx + gw // 2 + 4, 190 - gh + 1, rb)
    # the big angel, drawn in full resolution
    rgba = angel_art('shoot', 1.0, 0x161E50)
    a, m = cv.arrays()
    ar = np.asarray(rgba, float)
    ox, oy = 12, 184 - ar.shape[0]
    for y in range(ar.shape[0]):
        for x in range(ar.shape[1]):
            al = ar[y, x, 3] / 255.0
            if al > 0.08 and 0 <= oy + y < H and 0 <= ox + x < W:
                a[oy + y, ox + x] = al * ar[y, x, :3] + (1 - al) * a[oy + y, ox + x]
                m[oy + y, ox + x] = 1.0 if al < 0.9 else 0.0
    cv.set_arrays(a, m)
    # title "ANGEL ARROWS": gold gradient, dark red outline, white top light
    for word, y, size in (("ANGEL", 8, 44), ("ARROWS", 50, 44)):
        outer = text_mask(word, 'georgiab.ttf', size, stroke=3)
        inner = text_mask(word, 'georgiab.ttf', size, stroke=0)
        x = (W - outer.width) // 2 + (30 if word == "ARROWS" else 18)
        paste_mask(cv, outer, x, y, lambda xx, yy, ww, hh: rgb(FIX[0]))
        d = 3
        paste_mask(cv, inner, x + d - 0, y + d - 0,
                   lambda xx, yy, ww, hh: lerp(0xFFFFFF, 0xFFD040, min(1, yy / (hh * 0.45))) if yy < hh * 0.45
                   else lerp(0xFFD040, 0xC88A1E, (yy - hh * 0.45) / (hh * 0.55)), dither=True)
    sub = text_mask("a Christmas mission of love & peace", 'georgiai.ttf', 14)
    paste_mask(cv, sub, (W - sub.width) // 2 + 22, 99, lambda *a_: rgb(0x0E3A22))
    paste_mask(cv, sub, (W - sub.width) // 2 + 21, 98, lambda *a_: rgb(0xFFFFFF))
    return quantize(cv, PAL_T, strength=40.0)


# ============================================================ banners (CLUT0 13, 14, 15 only)
def banner(text, w, h, size):
    idx = np.full((h, w), 13, np.uint8)
    idx[0, :] = idx[-1, :] = 14
    idx[:, 0] = idx[:, -1] = 14
    idx[3, 3:-3] = idx[-4, 3:-3] = 14
    idx[3:-3, 3] = idx[3:-3, -4] = 14
    for (cx, cy) in ((6, 6), (w - 7, 6), (6, h - 7), (w - 7, h - 7)):
        idx[cy, cx] = 15
    outer = np.asarray(text_mask(text, 'georgiab.ttf', size, stroke=2)) > 128
    inner = np.asarray(text_mask(text, 'georgiab.ttf', size, stroke=0)) > 128
    hh, ww = outer.shape
    x0, y0 = (w - ww) // 2, (h - hh) // 2
    for yy in range(hh):
        for xx in range(ww):
            X, Y = x0 + xx, y0 + yy
            if 5 <= X < w - 5 and 5 <= Y < h - 5:
                if outer[yy, xx]:
                    idx[Y, X] = 14
    ih, iw = inner.shape
    for yy in range(ih):
        for xx in range(iw):
            X, Y = x0 + xx + 2, y0 + yy + 2
            if inner[yy, xx] and 5 <= X < w - 5 and 5 <= Y < h - 5:
                idx[Y, X] = 15
    return idx


BANNERS = [('LEVEL1', 'LEVEL 1', 176, 36, 22), ('LEVEL2', 'LEVEL 2', 176, 36, 22),
           ('GAMEOVER', 'GAME OVER', 208, 36, 22), ('PEACE', 'PEACE ON EARTH', 256, 36, 20),
           ('MERRY', 'MERRY CHRISTMAS', 272, 36, 20)]


# ============================================================ output
def c_bytes(data, per=24):
    s = ''
    for i, b in enumerate(data):
        s += ('\n  ' if i % per == 0 else '') + '0x%02X,' % b
    return s + '\n'


def c_clut(name, pal):
    return 'static const uint32_t %s[16] = {\n  %s };\n' % (name, ', '.join('0x%06X' % c for c in pal))


HEAD = ('/*********************************************\n * 2026 - by Jay Fox\n'
        ' * Created with Claude MCP for Lattice XO4 and Arduino MKR\n'
        ' * resources : https://github.com/javos65/XO4_Companion_Archive\n'
        ' ********************************************/\n\n')


def main():
    os.makedirs(OUT, exist_ok=True)
    os.makedirs(PV, exist_ok=True)
    # ---- sprites + font
    names = [s[0] for s in SPRITES]
    out = [HEAD, '// aa_gfx.h - Angel Arrows graphics, generated by scripts/script_Arduino/mk_angel_gfx.py - do not edit.\n'
                 '// All art drawn for this game. Sprites 24 x 21, 4 bit (high nibble = left pixel), 0 = transparent.\n'
                 '#pragma once\n#include <stdint.h>\n\n']
    out.append(c_clut('CLUT1_RGB', CLUT1) + '   // text, angel, arrows, hearts\n')
    out.append(c_clut('CLUT2_RGB', CLUT2) + '   // grumpy snowman, storm cloud, frost imp, their shots\n')
    out.append(c_clut('CLUT3_RGB', CLUT3) + '   // the happy (converted) ones\n\n')
    out.append('enum Img : uint8_t { ' + ', '.join('IMG_' + n for n in names) + ', IMG_COUNT };\n')
    out.append('static const uint8_t IMG_CLUT[IMG_COUNT] = { %s };\n' % ', '.join(str(s[3]) for s in SPRITES))
    boxes, datas = [], []
    sheet = Image.new('RGB', (24 * 6 + 5, 21 * 3 + 2), (40, 40, 40))
    for i, (n, g, km, cl) in enumerate(SPRITES):
        px = pixels(g, km)
        boxes.append(bbox(px))
        datas.append(pack(px))
        pal = {1: CLUT1, 2: CLUT2, 3: CLUT3}[cl]
        im = Image.new('RGB', (24, 21), (40, 40, 40))
        for y in range(21):
            for x in range(24):
                if px[y][x]:
                    im.putpixel((x, y), rgb(pal[px[y][x]]))
        im.save(os.path.join(PV, 'spr_%s.png' % n.lower()))
        sheet.paste(im, ((i % 6) * 25, (i // 6) * 22))
    sheet.save(os.path.join(PV, 'sprite_sheet_1to1.png'))
    out.append('// bounding box of the drawn pixels: x0, y0, x1, y1 (facing right)\n')
    out.append('static const uint8_t IMG_BOX[IMG_COUNT][4] = {\n' +
               ''.join('  { %d, %d, %d, %d },   // %s\n' % (b + (n,)) for b, n in zip(boxes, names)) + '};\n')
    out.append('static const uint8_t IMG_DATA[IMG_COUNT][252] = {\n')
    for n, d in zip(names, datas):
        out.append('  { // %s%s  },\n' % (n, c_bytes(d, 12)))
    out.append('};\n\n')
    font = build_font()
    out.append('// own 8 x 8 font, bit 7 = left pixel. 0x01 heart, 0x02 empty heart, 0x03-0x05 snowflakes,\n'
               '// 0x06 / 0x07 meter full / empty, 0x08 star, 0x09 bell, 0x0A arrow\n')
    out.append('static const uint8_t AA_FONT[128][8] = {\n')
    for c in range(128):
        out.append('  { %s },\n' % ', '.join('0x%02X' % v for v in font[c]))
    out.append('};\n')
    open(os.path.join(OUT, 'aa_gfx.h'), 'w', newline='\n').write(''.join(out))
    fim = Image.new('RGB', (16 * 9, 8 * 9), (20, 20, 40))
    for c in range(128):
        for y in range(8):
            for x in range(8):
                if font[c][y] & (0x80 >> x):
                    fim.putpixel(((c % 16) * 9 + x, (c // 16) * 9 + y), (255, 255, 255))
    fim.save(os.path.join(PV, 'font_1to1.png'))

    # ---- bitmaps
    out = [HEAD, '// aa_bg.h - Angel Arrows pictures 320 x 200 x 4 bit (2 pixels per byte, high nibble left),\n'
                 '// generated by scripts/script_Arduino/mk_angel_gfx.py - do not edit. Drawn for this game.\n'
                 '// The level pictures wrap seamlessly left-right (hardware scroll). CLUT0 13/14/15 fixed.\n'
                 '#pragma once\n#include <stdint.h>\n\n']
    for name, fn, pal in (('BG_TITLE', title, PAL_T), ('BG_L1', level1, PAL_L1), ('BG_L2', level2, PAL_L2)):
        idx = fn()
        to_png(idx, pal, os.path.join(PV, '%s.png' % name.lower()))
        if name != 'BG_TITLE':
            two = np.concatenate([idx, idx], axis=1)
            to_png(two, pal, os.path.join(PV, '%s_seam.png' % name.lower()))
        out.append(c_clut(name + '_CLUT', pal))
        out.append('static const uint8_t %s[32000] = {%s};\n\n' % (name, c_bytes(pack_bitmap(idx), 32)))
        print(name, 'colours used:', sorted(set(idx.flatten().tolist())))
    open(os.path.join(OUT, 'aa_bg.h'), 'w', newline='\n').write(''.join(out))

    # ---- banners
    out = [HEAD, '// aa_banner.h - banners in CLUT0 entries 13 (dark red), 14 (gold), 15 (white) only, drawn\n'
                 '// over any level picture with bmWriteRows. Generated by mk_angel_gfx.py - do not edit.\n'
                 '#pragma once\n#include <stdint.h>\n\n'
                 'struct Banner { uint16_t w, h; const uint8_t *data; };\n\n']
    for key, text, w, h, size in BANNERS:
        idx = banner(text, w, h, size)
        to_png(idx, PAL_L1, os.path.join(PV, 'banner_%s.png' % key.lower()))
        data = bytearray()
        for y in range(h):
            for x in range(0, w, 2):
                data.append((int(idx[y, x]) << 4) | int(idx[y, x + 1]))
        out.append('static const uint8_t BN_%s_DATA[%d] = {%s};\n' % (key, len(data), c_bytes(data, 32)))
    out.append('enum BannerId : uint8_t { %s };\n' % ', '.join('BN_' + b[0] for b in BANNERS))
    out.append('static const Banner BANNERS[] = {\n%s};\n' %
               ''.join('  { %d, %d, BN_%s_DATA },\n' % (b[2], b[3], b[0]) for b in BANNERS))
    # ---- end-screen angels in the level palette (0 = transparent, cycling entries left out), at most 56 high
    out.append('\n// end-screen angels, drawn in full resolution in the level palette; 0 = transparent\n')
    ems = []
    for key, pose, pal, skip, lv in (('SAD_L1', 'sad', PAL_L1, (0, 10), 'bg_l1'),
                                     ('SAD_L2', 'sad', PAL_L2, (0, 3, 4), 'bg_l2'),
                                     ('JOY_L2', 'joy', PAL_L2, (0, 3, 4), 'bg_l2')):
        sc = 1.0
        while True:
            idx = emblem(pose, sc, pal, skip)
            if idx.shape[0] <= 56:
                break
            sc -= 0.02
        h, w = idx.shape
        ems.append((key, w, h))
        prev = np.array(Image.open(os.path.join(PV, lv + '.png')).convert('RGB'))
        pp = np.array([rgb(c) for c in pal], np.uint8)
        x0, y0 = (W - w) // 2, 9
        for y in range(h):
            for x in range(w):
                if idx[y, x]:
                    prev[y0 + y, x0 + x] = pp[idx[y, x]]
        Image.fromarray(prev, 'RGB').save(os.path.join(PV, 'mock_emblem_%s.png' % key.lower()))
        im = Image.new('RGB', (w, h), (40, 40, 40))
        for y in range(h):
            for x in range(w):
                if idx[y, x]:
                    im.putpixel((x, y), tuple(int(v) for v in pp[idx[y, x]]))
        im.save(os.path.join(PV, 'emblem_%s.png' % key.lower()))
        data = bytearray()
        for y in range(h):
            for x in range(0, w, 2):
                data.append((int(idx[y, x]) << 4) | int(idx[y, x + 1]))
        out.append('static const uint8_t EM_%s_DATA[%d] = {%s};\n' % (key, len(data), c_bytes(data, 32)))
        print('emblem', key, w, 'x', h, 'scale %.2f' % sc)
    out.append('static const Banner EM_SAD_L1 = { %d, %d, EM_SAD_L1_DATA };\n' % ems[0][1:])
    out.append('static const Banner EM_SAD_L2 = { %d, %d, EM_SAD_L2_DATA };\n' % ems[1][1:])
    out.append('static const Banner EM_JOY_L2 = { %d, %d, EM_JOY_L2_DATA };\n' % ems[2][1:])
    open(os.path.join(OUT, 'aa_banner.h'), 'w', newline='\n').write(''.join(out))
    print('written to', OUT)


if __name__ == '__main__':
    main()
