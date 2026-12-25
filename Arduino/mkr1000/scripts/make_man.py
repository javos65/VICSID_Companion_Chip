"""make_man.py - hand-drawn 24 x 21 sprite poses of the bald man (glasses, white shirt, blue jeans,
golden shoes) for VIC_Sprites. Writes spr_man.h, a 1:1 PNG sheet and (for checking only) an 8x view."""
import sys
from PIL import Image

PAL = {  # symbol: (index, RGB)
    '.': (0, 0x000000),   # transparent
    'K': (1, 0x141414),   # outline
    'S': (2, 0xF2B582),   # skin
    's': (3, 0xC97A52),   # skin shade
    'W': (4, 0xF7F7F5),   # shirt
    'w': (5, 0xB4BAC8),   # shirt shade
    'B': (6, 0x3A63A0),   # jeans
    'b': (7, 0x26416E),   # jeans shade
    'G': (8, 0xF0B820),   # gold
    'g': (9, 0xA8780F),   # gold shade
    'L': (10, 0xCFE4F5),  # glasses lens
    'E': (11, 0x2050C0),  # eye
    'R': (12, 0xB83030),  # mouth
}

HEAD = [
    "..........KKKKK.........",
    "........KKSSSSSKK.......",
    ".......KSSSSSSSSSK......",
    "......KSSSSSSSSSSsK.....",
    ".....KKKKKKKKSSSSsK.....",
    "....KSKLEKLEKKKSKssK....",
    "....KSKKKKKKKSSSSKsK....",
    ".....KSRRSSSSSSSssK.....",
    "......KKSSSSSSSsKK......",
]
STAND = HEAD + [
    ".......KKKSSSKKK........",
    "......KWWWKSKWWWK.......",
    ".....KWWWWWKWWWWwK......",
    "....KWWKWWWWWWWKwWK.....",
    "....KWWKWWWWWWWKwWK.....",
    "....KSSKWWWWWWwKSSK.....",
    ".....KKKBBBBBBBKKK......",
    ".......KBBBBbBBBK.......",
    ".......KBBBKbBBBK.......",
    ".......KBBBKKBBbK.......",
    ".....KGGGGKKGGGgK.......",
    ".....KKKKKK.KKKKK.......",
]
WALK1 = HEAD + [
    ".......KKKSSSKKK........",
    "......KWWWKSKWWWK.......",
    ".....KWWWWWKWWWWwK......",
    "...KWWWWWWWWWWWKwWK.....",
    "..KSSKKWWWWWWWWKwWK.....",
    "..KSSK.KWWWWWWwKSSK.....",
    "...KK..KBBBBBBBKKK......",
    "......KBBBBKbBBBK.......",
    ".....KBBBK..KBBbK.......",
    "....KBBBK....KBBbK......",
    "..KGGGGgK....KGGGgK.....",
    "..KKKKKK.....KKKKKK.....",
]
WALK2 = HEAD + [
    ".......KKKSSSKKK........",
    "......KWWWKSKWWWK.......",
    ".....KWWWWWKWWWWwK......",
    "....KWWKWWWWWWWWwWK.....",
    "....KWWKWWWWWWWKWWK.....",
    ".....KSSKWWWWWwKSSK.....",
    "......KKBBBBBBBKKK......",
    ".......KBBBBBBbK........",
    ".......KBBBbBBbK........",
    "........KBBBBbK.........",
    "......KGGGGGGgK.........",
    "......KKKKKKKKK.........",
]

def mirror(p): return [r[::-1] for r in p]
POSES = [("standing left", STAND), ("standing right", mirror(STAND)),
         ("walking left 1", WALK1), ("walking left 2", WALK2),
         ("walking right 1", mirror(WALK1)), ("walking right 2", mirror(WALK2))]

for name, p in POSES:
    assert len(p) == 21, (name, len(p))
    for r in p: assert len(r) == 24, (name, r)

out_dir = sys.argv[1]
cols = [x for _, p in POSES for r in p for x, c in enumerate(r) if c != '.']
X0, X1 = min(cols), max(cols)

clut = [0] * 16
for sym, (i, rgb) in PAL.items(): clut[i] = rgb
lines = ["/* spr_man.h - hand-drawn sprite poses for VIC_Sprites (made by make_man.py): the bald man with",
         " * glasses, white shirt, blue jeans and golden shoes. 6 sprites of 24 x 21 pixels, 4 bits per pixel",
         " * (high nibble = left), 12 bytes per line; value 0 = transparent. Colours: spr_clut, to be loaded into CLUT1. */",
         "#ifndef SPR_MAN_H_", "#define SPR_MAN_H_",
         "enum { SPR_STAND_L, SPR_STAND_R, SPR_WALK_L1, SPR_WALK_L2, SPR_WALK_R1, SPR_WALK_R2 };",
         f"const uint8_t SPR_BODY_X0 = {X0}, SPR_BODY_X1 = {X1};   // columns of the figure (both facings)",
         "static const uint32_t spr_clut[16] = {   // 0 transparent, 1 outline, 2-3 skin, 4-5 shirt, 6-7 jeans, 8-9 gold, 10 lens, 11 eye, 12 mouth",
         "    " + ", ".join("0x%06X" % c for c in clut) + " };",
         "static const uint8_t spr_data[6][252] = {"]
for n, (name, p) in enumerate(POSES):
    lines.append("  { // %d %s" % (n, name))
    for y, r in enumerate(p):
        idx = [PAL[c][0] for c in r]
        b = ["0x%02X" % ((idx[x] << 4) | idx[x + 1]) for x in range(0, 24, 2)]
        lines.append("    " + ",".join(b) + ("," if y < 20 else ""))
    lines.append("  }" + ("," if n < 5 else ""))
lines += ["};", "#endif", ""]
open(out_dir + r"\spr_man.h", "w", newline="\n").write("\n".join(lines))

GAP = 2
sheet = Image.new("RGBA", (6 * 24 + 5 * GAP, 21), (0, 0, 0, 0))
for n, (name, p) in enumerate(POSES):
    for y, r in enumerate(p):
        for x, c in enumerate(r):
            if c != '.':
                v = PAL[c][1]; sheet.putpixel((n * (24 + GAP) + x, y), ((v >> 16) & 255, (v >> 8) & 255, v & 255, 255))
sheet.save(out_dir + r"\man_6poses_1to1.png")
check = Image.new("RGB", sheet.size, (60, 60, 60)); check.paste(sheet, (0, 0), sheet)
check.resize((sheet.width * 8, sheet.height * 8), Image.NEAREST).save(out_dir + r"\check_8x_internal.png")
print("X0", X0, "X1", X1)
