# Scripts – overview

2026 – by Jay Fox. Created with Claude MCP for XO4 and Arduino MKR.
Resources: https://github.com/javos65/XO4_Companion_Archive

PC-side helper scripts for the MachXO4 Companion (VIC / SID design V2C = 0x2C) and the Arduino
sketches (MKR1000, MKR WiFi 1010, Nano 33 BLE). Run Python with `python -I`. Most converters write
a C header for a sketch folder, plus a 1:1 preview PNG.

```
scripts\
├─ com_term.ps1, keytest.ps1     generic (serial terminal)
├─ script_Arduino\               sketch graphics, game helpers, library installer
│   ├─ images\                   source pictures for the RAMio converters
│   ├─ preview_mkr1000\          preview PNGs (and blackflyer_pose*.png inputs)
│   └─ angel_preview\            Angel Arrows previews and mock screens
├─ script_sid\                   .sid / .mid to SIDLoop streams and loop sets
└─ script_XO4\                   FPGA design helpers
```

## Generic – `scripts\`

| Script | Function |
|---|---|
| `com_term.ps1` | Minimal serial terminal (default COM22 = XO4 FTDI UART, 115200 8N1; e.g. `-Port COM38` for the MKR). Key mode sends every key at once; `-LineMode` / F2 collects a line first. Game-key mode sends held keys, which normal key repeat cannot. |
| `keytest.ps1` | Shows every key Windows reports as held (the `GetAsyncKeyState` call com_term's game keys use) with its virtual-key code. Runs 30 s. |

## Arduino – `scripts\script_Arduino\`

### Libraries and keyboard

| Script | Function |
|---|---|
| `install_libraries.ps1` | Packs every library in `Arduino_library\` (XO4Companion, ZMT6Gamepad_nRF52840, ZMT6_Blue32) as an Arduino ZIP in `Arduino_library\dist\` and installs it in the arduino-cli sketchbook `libraries` folder (old copy to the Recycle Bin). `.\install_libraries.ps1 [Name]` |
| `ramio_keys.ps1` | Game keyboard for the RAMio demo over serial: a low-level keyboard hook sends held arrows / `[` `]` and space presses every ~16 ms. |

### Angel Arrows (mkr1010\AngelArrows) – own art and music

| Script | Function |
|---|---|
| `mk_angel_gfx.py` | All graphics, drawn from scratch: CLUT1-3, 24×21 sprites, own 8×8 font (`aa_gfx.h`); title, snowy village and aurora bitmaps (`aa_bg.h`); banners and full-res end-screen angels (`aa_banner.h`). Previews in `angel_preview\`. |
| `mk_angel_snd.py` | Music and effects: Jingle Bells 3-voice stream (`AA_TUNE`) and an 11-effect SIDLoop image (shoot, convert, jingles …) in `aa_sound.h`. |
| `mk_angel_mock.py` | 1:1 mock screens (picture + text + sprites) to check the layout: `angel_preview\mock_*.png`. |

### Bitmaps, pictures and fonts (VIC_Graphics, VIC_Animation, sketches)

| Script | Function |
|---|---|
| `mkbmp.ps1` | Picture → VIC 320×200×4-bit bitmap (mode 1) with its own 16-colour CLUT (k-means), C header + preview. |
| `mkpic.ps1` | Picture → text-mode characters: 2 colours per 8×8 cell, shared/inverted tiles merged, picture font + screen/colour maps. |
| `mkpic16.ps1` | Reduces pixel art to 15 colours + transparent by cheapest colour merges (kept colours stay exact); previews and optional 4-bit header. |
| `mkpicfont.ps1` | Picture font for text mode from a picture that already has 15 colours + background, protecting outline pixels. |
| `mkfont.ps1` | Builds the 128×8 VIC font header from font8x8_basic (bit order flipped, bit 7 = left), codes 0x00-0x1F from the C64 font. |
| `make_man.py` | Hand-drawn sprite poses of the man for VIC_Sprites (`spr_man.h`) + 1:1 sheet. |
| `mkspr.ps1` | Sheet of pixel-art figures → 24×21 4-bit sprites with CLUT1 (`spr_man.h`). |

### RAMio_Game (mkr1000 / mkr1010 / nano)

| Script | Function |
|---|---|
| `mkworld.py` | Seamless 320-px "happy world" level background (v2, outlined retro style) for the scrolling bitmap. |
| `mkworld_v1.py` | First version of the world background (kept for reference). |
| `mkworld_pcb.py` | "Electronics landscape" background: PCB sky, connector clouds, chip-package hills. |
| `mkspr5.py`, `mkspr6.py`, `mkspr7.py` | RAMio player sprites from sprite sheets 1, 2, 3 (standing, walking, jump, fly, sit; mirrored for left) → `spr_ramio.h`. |
| `sheet_grid.py` | Recovers the pixel grid of a resampled sprite sheet (needed before `mkspr6.py`). |
| `sheet_patch_sit.py` | Patches the sitting figure of sheet 2 (head from figure 1) on the grid image, before `mkspr6.py`. |
| `mkspr_big.py` | Three large RAMio pictures as 6-sprite blocks (`big_ramio.h`). |
| `mkspr_crawler.py` | Crawler enemy sprites incl. a flattened pose (`spr_crawler.h`). |
| `mkspr_enemy.py` | Flyer and Missile enemy sprites sharing CLUT3 (`spr_enemy.h`). |
| `mkspr_bird.py` | Flyer sprites from a single picture (`spr_bird.h`). |
| `mkspr_blackbird.py` | Black Flyer sprites from `blackflyer_pose0-2.png` in CLUT3 (`spr_blackbird.h`). Usage `<png dir> <spr_enemy.h> <out>`. |
| `preview_blackbird.py` | Black Flyer made by remapping the Flyer colours inside CLUT3, with preview. |
| `mkspr_plant.py` | Plant sprites incl. a trashed pose (`spr_plant.h`). |
| `mkspr_block.py` | Stone obstacle block sprites in the world colours (`spr_block.h`). |
| `mkspr_block_pcb.py` | PCB-style obstacle blocks matching `mkworld_pcb.py` (same output format). |
| `mkspr_finish.py` | Level-1 finish box sprite, red/white stripes (`spr_finish.h`). |
| `mkgameover.py` | GAME OVER and title text graphics in the world CLUT (`gameover.h`, `title.h`). |
| `preview_block_shapes.py` | Preview of every obstacle structure with jump-height lines. |
| `clut_overview.py` | One picture of CLUT0-3 of RAMio_Game and every element using each entry. |

## SID – `scripts\script_sid\`

Stream format (SIDLoop): `00-18 reg,val` · `80+n` end of frame + n waits · `7E` loop · `7F` end.

| Script | Function |
|---|---|
| `sid2loop.py` | PSID tune → SID register-write stream: runs the 6502 code in an emulator per frame and records `$D400-$D418` writes; exact loop point. `sid2loop.py tune.sid out.h [--songs 1,2] [--seconds 300]` |
| `mid2loop.py` | Standard MIDI file → SID stream: each voice plays chosen tracks (highest or lowest sounding note, optional transpose); drum notes briefly interrupt a voice (the classic C64 trick). `--voice v:tracks:hi|lo[:semitones]` |
| `sidloop_pack.py` | Packs up to 16 songs of a PSID into one SIDLoop RAM image (`.bin`, `.mem`, `.h` with slot names) for the sidplayer loop RAM. Uses `sid2loop.py` from the same folder. |

## XO4 – `scripts\script_XO4\`

| Script | Function |
|---|---|
| `gen_mkr_link_memmap.py` | Writes `custom_IP/mkr_link/memory_map.xml` from the APB register list of `mkr_link_core.v`. Usage `gen_mkr_link_memmap.py <out.xml>` |

## Scripts kept elsewhere

| Place | Contents |
|---|---|
| `VICII\scripts\clean_soc.tcl` | Removes files from `VICII\soc` not needed to build (`CLEAN_MODE=list` / `apply`, Radiant Tcl shell). |
| `custom_IP\*\tools\` | IP helpers kept with their IP: 6502 assembler / simulator / trace compare, SID idle tone, filter ROM, sample-to-WAV, sidplayer reference, VIC boot screen and HDMI check. |
| `doc\` | Word and figure builders for the documentation. |
| `VICII\soc\` | Tcl made by Propel / Radiant (not hand-written). |
