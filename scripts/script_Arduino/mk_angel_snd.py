#!/usr/bin/env python3
# 2026 - by Jay Fox. Created with Claude MCP for Lattice XO4 and Arduino MKR.
# resources : https://github.com/javos65/XO4_Companion_Archive
"""mk_angel_snd.py - music and sound effects of the Angel Arrows game, made from scratch.

Writes ../../mkr1010/AngelArrows/aa_sound.h:
  AA_TUNE        intro tune: "Jingle Bells" (J. Pierpont, 1857, public domain), own 3-voice
                 arrangement: pulse lead with PWM and vibrato, plucked bass, sleigh-bell noise.
                 Stream: 00-18 reg,val | 80+n end of frame, wait n more frames | 7E loop to 0 | 7F end
  AA_SFX_IMAGE   SIDLoop set for the sidplayer loop RAM (16 x {u16 start, u16 loop} at 0x00,
                 streams from 0x40, voice registers 0-6 of voice 1; START puts them on any voice).
                 Jingles: "Deck the Halls" (level cleared) and "We Wish You a Merry Christmas" (win),
                 both traditional / public domain; all other effects designed here.
Frame rate 59.94 Hz (one VIC frame).
"""
import math, os

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, '..', '..', 'mkr1010', 'AngelArrows'))
HZ = 59.94
CLOCK = 985248.0
NOTE = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}


def midi(n):
    if n is None:
        return None
    name, rest = n[0], n[1:]
    acc = 0
    while rest and rest[0] in '#b':
        acc += 1 if rest[0] == '#' else -1
        rest = rest[1:]
    return 12 * (int(rest) + 1) + NOTE[name] + acc


def freq_reg(m, cents=0.0):
    hz = 440.0 * 2 ** ((m - 69 + cents / 100.0) / 12.0)
    return min(65535, int(hz * 16777216 / CLOCK + 0.5))


# ============================================================ the tune
Q = 22          # frames per quarter note (~163 bpm)

VERSE = [  # (note, quarters)
    ('D4', 1), ('B4', 1), ('A4', 1), ('G4', 1), ('D4', 3), ('D4', .5), ('D4', .5),
    ('D4', 1), ('B4', 1), ('A4', 1), ('G4', 1), ('E4', 4),
    ('E4', 1), ('C5', 1), ('B4', 1), ('A4', 1), ('F#4', 4),
    ('D5', 1), ('D5', 1), ('C5', 1), ('A4', 1), ('B4', 4),
    ('D4', 1), ('B4', 1), ('A4', 1), ('G4', 1), ('D4', 4),
    ('D4', 1), ('B4', 1), ('A4', 1), ('G4', 1), ('E4', 3), ('E4', 1),
    ('E4', 1), ('C5', 1), ('B4', 1), ('A4', 1), ('D5', 1), ('D5', 1), ('D5', 1), ('D5', 1),
    ('E5', 1), ('D5', 1), ('C5', 1), ('A4', 1), ('G4', 2), ('D5', 2),
]
CHORUS_A = [
    ('B4', 1), ('B4', 1), ('B4', 2), ('B4', 1), ('B4', 1), ('B4', 2),
    ('B4', 1), ('D5', 1), ('G4', 1.5), ('A4', .5), ('B4', 4),
    ('C5', 1), ('C5', 1), ('C5', 1.5), ('C5', .5), ('C5', 1), ('B4', 1), ('B4', 1), ('B4', .5), ('B4', .5),
]
CHORUS = CHORUS_A + [('B4', 1), ('A4', 1), ('A4', 1), ('B4', 1), ('A4', 2), ('D5', 2)] + \
    CHORUS_A + [('D5', 1), ('D5', 1), ('C5', 1), ('A4', 1), ('G4', 4)]
MELODY = VERSE + CHORUS
# chord per bar (4 quarters): bass root, fifth
CH = {'G': ('G2', 'D3'), 'C': ('C3', 'G2'), 'D': ('D3', 'A2'), 'A': ('A2', 'E3'), 'Em': ('E2', 'B2')}
BARS = ['G', 'G', 'G', 'C', 'C', 'D', 'D', 'G',
        'G', 'G', 'G', 'C', 'C', 'G', 'D', 'G',
        'G', 'G', 'G', 'G', 'C', 'G', 'A', 'D',
        'G', 'G', 'G', 'G', 'C', 'G', 'D', 'G']


def tune_frames():
    total_q = sum(q for _, q in MELODY)
    assert abs(total_q - 4 * len(BARS)) < 1e-6, (total_q, len(BARS) * 4)
    nfr = int(total_q * Q)
    frames = [dict() for _ in range(nfr)]

    def put(f, reg, val):
        if 0 <= f < nfr:
            frames[f][reg] = val
    # init (frame 0): volume, voice settings
    put(0, 0x18, 0x0F)
    put(0, 0x15, 0)
    put(0, 0x16, 0)
    put(0, 0x17, 0)
    # ---- voice 1: lead
    t = 0.0
    for n, q in MELODY:
        f0, f1 = int(round(t * Q)), int(round((t + q) * Q))
        t += q
        m = midi(n)
        put(f0, 0x04, 0x40)                           # gate off (retrigger)
        put(f0, 0x05, 0x26)
        put(f0, 0x06, 0xA8)
        for f in range(f0, f1):
            age = f - f0
            cents = 0.0
            if age > 10:                              # delayed vibrato
                cents = 14.0 * math.sin((age - 10) * 2 * math.pi / 7.0)
            fr = freq_reg(m, cents)
            put(f, 0x00, fr & 255)
            put(f, 0x01, fr >> 8)
            pw = 0x500 + int(0x380 * (0.5 + 0.5 * math.sin(f * 2 * math.pi / 96.0)))
            if f % 2 == 0:
                put(f, 0x02, pw & 255)
                put(f, 0x03, pw >> 8)
        if f1 - f0 > 3:
            put(f0 + 1, 0x04, 0x41)                   # gate on (one frame after the off)
            put(f1 - 2, 0x04, 0x40)                   # short gap before the next note
        else:
            put(f0 + 1, 0x04, 0x41)
    # ---- voice 2: plucked bass, oom-pah on every quarter
    for b, chord in enumerate(BARS):
        root, fifth = CH[chord]
        for beat in range(4):
            f0 = (b * 4 + beat) * Q
            m = midi(root if beat % 2 == 0 else fifth)
            fr = freq_reg(m)
            put(f0, 0x0B, 0x40)
            put(f0, 0x0C, 0x0A)
            put(f0, 0x0D, 0x00)
            put(f0, 0x07, fr & 255)
            put(f0, 0x08, fr >> 8)
            put(f0, 0x09, 0x00)
            put(f0, 0x0A, 0x06)
            put(f0 + 1, 0x0B, 0x41)
            put(f0 + Q - 4, 0x0B, 0x40)
    # ---- voice 3: sleigh bells on every eighth, accent on the beat; a soft "ding" on bar starts
    for e in range(len(BARS) * 8):
        f0 = e * Q // 2
        accent = e % 2 == 0
        put(f0, 0x12, 0x80)
        put(f0, 0x13, 0x07 if accent else 0x05)
        put(f0, 0x14, 0x00)
        put(f0, 0x0E, 0x00)
        put(f0, 0x0F, 0xE0 if accent else 0xC8)
        put(f0 + 1, 0x12, 0x81)
        put(f0 + (6 if accent else 4), 0x12, 0x80)
    return frames


def encode_simple(frames, loop=True):
    """writes only changed registers (gate / control last); 0x80 | n ends a frame and waits n more"""
    out = bytearray()
    state = {}
    pending = None                  # extra frames covered by the marker still to write
    for fw in frames:
        writes = [(r, v) for r, v in sorted(fw.items(), key=lambda kv: (kv[0] in (4, 11, 18), kv[0]))
                  if state.get(r) != v]
        if writes:
            if pending is not None:
                out.append(0x80 | pending)
            for r, v in writes:
                out += bytes((r, v))
                state[r] = v
            pending = 0
        elif pending is None:
            pending = 0
        elif pending == 0x7F:
            out.append(0xFF)
            pending = 0
        else:
            pending += 1
    out.append(0x80 | (pending or 0))
    out.append(0x7E if loop else 0x7F)
    return bytes(out)


def decode_check(st):
    """count frames of a stream (each 0x80+n marker = 1 + n frames)"""
    i, n = 0, 0
    while i < len(st):
        b = st[i]
        if b <= 0x18:
            i += 2
        elif b >= 0x80:
            n += 1 + (b & 0x7F)
            i += 1
        else:
            break
    return n


# ============================================================ effects (voice 1 registers 0-6)
class Fx:
    def __init__(self):
        self.frames = []

    def frame(self, **regs):
        self.frames.append(regs)


def fx_stream(frames, release):
    """frames: list of dicts with keys f (freq reg), pw, ctrl (waveform, gate added), ad, sr."""
    out = bytearray()
    st = {}
    for i, fr in enumerate(frames):
        w = []
        if i == 0:
            w += [(4, 0x08), (5, fr['ad']), (6, fr['sr'])]
        f = fr['f']
        pw = fr.get('pw', 0x800)
        regs = {0: f & 255, 1: f >> 8, 2: pw & 255, 3: (pw >> 8) & 15, 4: fr['ctrl'] | 1}
        if 'ad' in fr and i:
            regs[5] = fr['ad']
        if 'sr' in fr and i:
            regs[6] = fr['sr']
        for r in (5, 6, 0, 1, 2, 3, 4):
            if r in regs and st.get(r) != regs[r]:
                w.append((r, regs[r]))
                st[r] = regs[r]
        for r, v in w:
            out += bytes((r, v))
        out.append(0x80)
    out += bytes((4, frames[-1]['ctrl'] & 0xFE))
    out.append(0x80 | min(0x7F, release))
    out.append(0x7F)
    return bytes(out)


def hzreg(hz):
    return min(65535, int(hz * 16777216 / CLOCK + 0.5))


def sfx_shoot():                      # twang + whoosh up
    return fx_stream([dict(f=hzreg(500 * 1.35 ** i), pw=0x300 + 0x80 * i, ctrl=0x40, ad=0x00, sr=0xA0)
                      for i in range(7)], 4)


def sfx_convert():                    # happy sparkle arpeggio
    seq = []
    for k, n in enumerate(('C6', 'E6', 'G6', 'C7', 'E7', 'G7')):
        for j in range(3):
            seq.append(dict(f=freq_reg(midi(n)), ctrl=0x10, ad=0x00, sr=0xC0))
    return fx_stream(seq, 14)


def sfx_chime():                      # heart caught: two bell tones
    seq = [dict(f=freq_reg(midi('E6')), ctrl=0x10, ad=0x00, sr=0xF0) for _ in range(5)] + \
          [dict(f=freq_reg(midi('B6')), ctrl=0x10, ad=0x00, sr=0xF0) for _ in range(5)]
    return fx_stream(seq, 22)


def sfx_hurt():                       # crash: noise falling
    seq = [dict(f=(max(0x200, 0x5000 - i * 0x700)), ctrl=0x80, ad=0x00, sr=0xF0) for i in range(10)]
    seq += [dict(f=hzreg(300 - i * 20), ctrl=0x20, ad=0x00, sr=0xF0) for i in range(8)]
    return fx_stream(seq, 10)


def sfx_throw():                      # fft
    return fx_stream([dict(f=0xA000 - i * 0x1800, ctrl=0x80, ad=0x00, sr=0x90) for i in range(5)], 3)


def sfx_zap():                        # lightning
    seq = [dict(f=hzreg(2400 / (1.35 ** i)), ctrl=0x20 if i % 2 else 0x80, ad=0x00, sr=0xF0) for i in range(12)]
    return fx_stream(seq, 6)


def melody_fx(notes, q, wave=0x40, ad=0x08, sr=0xA6, vib=10.0, pw=0x600, gap=2):
    seq = []
    for n, d in notes:
        nf = int(round(d * q))
        m = midi(n)
        for i in range(nf):
            c = vib * math.sin((i - 6) * 2 * math.pi / 7.0) if i > 6 and vib else 0.0
            gate_off = i >= nf - gap
            seq.append(dict(f=freq_reg(m, c), ctrl=wave | (0 if gate_off else 1), ad=ad, sr=sr, pw=pw))
    return seq


def fx_stream_gated(seq, release):
    """like fx_stream, but every frame may switch the gate (ctrl bit 0 as given)"""
    out = bytearray()
    st = {}
    for i, fr in enumerate(seq):
        w = []
        if i == 0:
            w += [(4, 0x08), (5, fr['ad']), (6, fr['sr'])]
            st[5], st[6] = fr['ad'], fr['sr']
        pw = fr.get('pw', 0x800)
        regs = {0: fr['f'] & 255, 1: fr['f'] >> 8, 2: pw & 255, 3: (pw >> 8) & 15, 4: fr['ctrl']}
        for r in (0, 1, 2, 3, 4):
            if st.get(r) != regs[r]:
                w.append((r, regs[r]))
                st[r] = regs[r]
        for r, v in w:
            out += bytes((r, v))
        out.append(0x80)
    out += bytes((4, seq[-1]['ctrl'] & 0xFE))
    out.append(0x80 | min(0x7F, release))
    out.append(0x7F)
    return bytes(out)


def sfx_level_clear():                # "Deck the Halls" fa-la-la
    n = [('D5', 1.5), ('C5', .5), ('B4', 1), ('A4', 1), ('G4', 1), ('A4', 1), ('B4', 1), ('G4', 1),
         ('A4', .5), ('B4', .5), ('C5', .5), ('A4', .5), ('B4', 1.5), ('A4', .5), ('G4', 1), ('F#4', 1), ('G4', 2)]
    return fx_stream_gated(melody_fx(n, 13, vib=0), 20)


def sfx_game_over():                  # sad slide down
    n = [('G4', 1), ('F#4', 1), ('F4', 1), ('E4', 3)]
    seq = melody_fx(n, 16, wave=0x20, ad=0x09, sr=0x98, vib=28.0, gap=3)
    return fx_stream_gated(seq, 30)


def sfx_win():                        # "We Wish You a Merry Christmas" (3/4)
    n = [('D4', 1), ('G4', 1), ('G4', .5), ('A4', .5), ('G4', .5), ('F#4', .5), ('E4', 1), ('E4', 1), ('E4', 1),
         ('A4', 1), ('A4', .5), ('B4', .5), ('A4', .5), ('G4', .5), ('F#4', 1), ('D4', 1), ('D4', 1),
         ('B4', 1), ('B4', .5), ('C5', .5), ('B4', .5), ('A4', .5), ('G4', 1), ('E4', 1), ('D4', .5), ('D4', .5),
         ('E4', 1), ('A4', 1), ('F#4', 1), ('G4', 3)]
    return fx_stream_gated(melody_fx(n, 16, vib=0, pw=0x700), 30)


def sfx_start():                      # three bells up
    seq = []
    for n in ('G5', 'B5', 'D6', 'G6'):
        seq += [dict(f=freq_reg(midi(n)), ctrl=0x10 | 1, ad=0x00, sr=0xF0) for _ in range(5)]
        seq += [dict(f=freq_reg(midi(n)), ctrl=0x10, ad=0x00, sr=0xF0) for _ in range(2)]
    return fx_stream_gated(seq, 24)


def sfx_pickup():                     # bonus heart sparkle (short)
    seq = [dict(f=freq_reg(midi('A6') + (i % 3) * 4), ctrl=0x11, ad=0x00, sr=0xA0) for i in range(9)]
    return fx_stream_gated(seq, 8)


SFX = [('SHOOT', sfx_shoot), ('CONVERT', sfx_convert), ('CHIME', sfx_chime), ('HURT', sfx_hurt),
       ('THROW', sfx_throw), ('ZAP', sfx_zap), ('LEVEL_CLEAR', sfx_level_clear), ('GAME_OVER', sfx_game_over),
       ('WIN', sfx_win), ('START', sfx_start), ('PICKUP', sfx_pickup)]

HEAD = ('/*********************************************\n * 2026 - by Jay Fox\n'
        ' * Created with Claude MCP for Lattice XO4 and Arduino MKR\n'
        ' * resources : https://github.com/javos65/XO4_Companion_Archive\n'
        ' ********************************************/\n\n')


def c_bytes(data, per=24):
    return ''.join(('\n  ' if i % per == 0 else '') + '0x%02X,' % b for i, b in enumerate(data)) + '\n'


def main():
    tune = encode_simple(tune_frames(), loop=True)
    nfr = decode_check(tune)
    img = bytearray(0x40)
    rows = []
    for n, (name, fn) in enumerate(SFX):
        st = fn()
        start = len(img)
        img += st
        img[4 * n:4 * n + 4] = bytes((start & 255, start >> 8, 0xFF, 0xFF))
        rows.append((name, start, len(st), decode_check(st)))
    assert len(img) <= 4096, len(img)
    out = [HEAD,
           '// aa_sound.h - Angel Arrows music and SIDLoops, generated by scripts/script_Arduino/mk_angel_snd.py - do not edit.\n'
           '// Intro tune: "Jingle Bells" (J. Pierpont 1857, public domain), own 3-voice arrangement.\n'
           '// Jingles: "Deck the Halls", "We Wish You a Merry Christmas" (traditional, public domain).\n'
           '// Tune stream: 00-18 reg,val | 80+n end of frame + n waits | 7E loop to the start | 7F end.\n'
           '#pragma once\n#include <stdint.h>\n\n',
           'static const uint16_t AA_HZ_X100 = %d;          // frame rate of tune and effects\n' % round(HZ * 100),
           'static const uint32_t AA_TUNE_FRAMES = %d;     // %.1f s\n' % (nfr, nfr / HZ),
           'static const uint8_t AA_TUNE[%d] = {%s};\n\n' % (len(tune), c_bytes(tune)),
           '// SIDLoop set: 16 x {u16 start, u16 loop (0xFFFF = once)} at 0x00, streams from 0x40\n',
           'enum SfxEntry : uint8_t { %s };\n' % ', '.join('SFX_' + r[0] for r in rows),
           'static const char *const SFX_NAMES[] = { %s };\n' % ', '.join('"%s"' % r[0].lower() for r in rows),
           'static const uint8_t AA_SFX_IMAGE[%d] = {%s};\n' % (len(img), c_bytes(img))]
    open(os.path.join(OUT, 'aa_sound.h'), 'w', newline='\n').write(''.join(out))
    print('tune: %d bytes, %d frames (%.1f s)' % (len(tune), nfr, nfr / HZ))
    for r in rows:
        print('  %-12s start 0x%04X  %4d bytes  %4d frames' % r)
    print('loop image %d of 4096 bytes' % len(img))


if __name__ == '__main__':
    main()
