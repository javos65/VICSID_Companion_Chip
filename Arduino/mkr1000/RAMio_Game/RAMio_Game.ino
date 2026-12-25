/*********************************************
 * 2026 - by Jay Fox
 * Created with Claude MCP for Lattice XO4 and Arduino MKR
 * resources : https://github.com/javos65/XO4_Companion_Archive
 ********************************************/

// RAMio_Game.ino - MKR1000: the RAMio game.
//
// The XO4 RISC-V is passive: this sketch sets up the VIC itself over SPI.
//   - background: bitmap mode, 320 x 200 x 4 bit 'happy world' (sky, clouds, hills, trees, bushes,
//     stone ground), made by mkr1000/scripts/mkworld.py; seamless left-right, so the wrapping
//     hardware scroll shows no joint. Colours in CLUT0 (graphics layer via CLUTSEL), black border
//     from CLUT1. AUTOSCROLLX speed 3 (1 pixel per 2 frames) to the left.
//   - colour tables: CLUT0 = background graphics + obstacle blocks, CLUT1 = text / border + snapping
//     plant + Crawler, CLUT2 = RAMio, CLUT3 = Flyer, black Flyer, Missile and its effects.
//   - RAMio: one sprite (slot 0, 24 x 21, 4 bits per pixel, 0 = transparent, colours in CLUT2),
//     made by mkr1000/scripts/mkspr5.py: standing (sheet figure 1), walking 1 / 2 / 3 (5, 6, 7),
//     jump (3), flying 1 / 2 (13, 14), sitting (4), facing right and left.
//     Space jumps; space again in the air makes him fly higher (fly poses until he lands), only when
//     the FLY bar in the bottom row is full (10 red blocks; empty after a double jump, full after 4 s).
//     Pushed against the left edge by the scrolling ground he sits down.
//     The pose images stay in the MKR flash; a new pose (252 bytes over SPI) is sent into slot 0
//     only when it changes, just after the display window. Always normal size (1 sprite pixel =
//     1 picture pixel); no sprite uses the expansion.
//   - he starts standing in the middle of the screen on the ground and moves with the scrolling
//     ground (standing still he drifts left; at the window edge he stays)
//   - he walks on the ground: [ and ] move him at once (the terminal script sends them for the
//     held left / right arrow keys, game keys), space jumps; the arrow keys also move him in the air.
//   - health: text overlay (CR3 overlay + cell background + fixed text, VIC 0x26: the text does not
//     scroll with the picture), light grey on black at the left of the bottom row, 100% at the start. While he
//     sits at the left edge it drops 5% per 0.2 s; at 0 the game is over: the scroll stops, the
//     keys no longer move him; the GAME OVER graphic (gameover.h, mkr1000/scripts/mkgameover.py, user-
//     supplied third-party art, internal test use only) is drawn into the background, the large sitting
//     RAMio (6 sprites, big_ramio.h) shakes below it, PRESS A KEY in the ground. A key (not an arrow)
//     shows the start screen.
//   - start-up screen (at power-up, 5 s or a key): the game tune, black, SUPER RAM-IO graphic, the large
//     jumping RAMio (6 sprites) moving below the graphic from its left to its right edge, "RAMio Game for
//     Arduino MKR".
//   - start screen (after the start-up screen and after a game over): the standing background with the SUPER RAM-IO
//     graphic (title.h, same converter and art note), RAMio at 2x below it (standing, now and then a
//     small jump in the jump pose, left or right), PRESS
//     A KEY. A key (not an arrow) loads the background again and starts the game.
//   - Flyer: sprite slot 1, colours in CLUT3 (mkr1000/scripts/mkspr_enemy.py, shared with Missile). Now and then (random
//     wait) a bird flies in from the right at a random height, steadily to the left, bobbing up and
//     down, wings changing between pose 1 and 2. When RAMio, jumping or flying, touches it (sprite-
//     sprite collision $D01E) he gets 100 points; the bird turns into feathers that sink and blink
//     away (the feathers do not count as a hit). "SCORE n" light grey on black at the right of the bottom row.
//   - Missile: sprite slot 2, CLUT3. Now and then it walks in from the right on the ground
//     (walk 1 / 2), changes into a bullet (change picture) 20%..50% of the screen from the right, hops 0..30
//     pixels up and flies on fast to the left at that height (over lower blocks). Every new sub-level
//     starts with an enemy at once. Landing on top of it (falling, feet at least 6 lines up) defeats it and he
//     bounces up: the turtle lies flat (100 points), the bullet explodes (300 points). The bullet hitting
//     him costs 50% health and explodes; running into the turtle costs 20% and knocks him back to his
//     side. After a hit he sits for a moment (keys ignored) and cannot be hit again for 1.5 s.
//     Explosion and flat turtle are own drawings (mkspr_enemy.py).
//   - plant: sprite slot 3, colours in CLUT1 together with the text (mkr1000/scripts/mkspr_plant.py).
//     Now and then it comes in from the right with the scrolling ground (no own movement), eating,
//     and leaves on the left. RAMio cannot defeat it: touching it or landing on it costs 20% health
//     and knocks him back sitting. A Missile turtle that touches it eats it (it vanishes); a bullet hitting it:
//     bullet and plant vanish, the explosion is on the plant's place.
//     Every 3-6 s it shows its bite toward RAMio (pose 3 left, pose 4 right) for 1/3 s, then jumps
//     24 px toward him; on blocks only when it lands fully on the same block top.
//   - blocks: sprite slots 5-7 and slot 4 for a fourth block, CLUT0 (the world colours; own drawing,
//     mkr1000/scripts/mkspr_block.py). Now and then a structure of 1-4 blocks (16 shapes, blkShapes)
//     comes in on the ground with the scroll. Every block is 24 x 21 (never magnified); a structure
//     is at most 3 blocks (63 lines) high. Slot 4 is the black Flyer's: it does not start while a
//     4-block structure is on the screen, and while it flies only 1-3 blocks come.
//     RAMio cannot walk through a block; he can stand on it and jump on or over it. A Missile
//     turtle turns at a block (and again at the right edge); a bullet explodes in front of it.
//     A plant that comes while a structure is at the right edge sits on top of its right end, but
//     not on a top 3 blocks high: then it comes later.
//   - black Flyer: sprite slot 4, CLUT3 (the Flyer pictures with the colours remapped:
//     mkr1000/scripts/preview_blackbird.py -> spr_blackbird.h). Rare (6-20 s), twice as fast;
//     catching it: 200 points and +50% health (up to 100%).
//   - Crawler: sprite slot 2 instead of a Missile (chosen at random each time), CLUT1 entries
//     12-14 (mkr1000/scripts/mkspr_crawler.py -> spr_crawler.h; the flattened Crawler is an own drawing).
//     Crawls left, stops and jumps now and then (up or forward, as high as RAMio), lands on blocks or
//     jumps over them; at a block more than 48 lines above its feet it turns (and again at the right
//     edge). Passes the plant. It hits him: -30%; landing on it flattens it: 200 points.
//   - random waits of all objects: one table, waitTab.
//   - levels L 1-a, L 1-b, L 1-c (world.h, world_b.h, world_c.h; level text in the bottom row):
//     reaching the right edge ends the sub-level after at least 30 s played on it (LEVEL_MIN_FRAMES),
//     see nextLevel(). On L 1-c, after 30 s the finish
//     comes (two striped boxes, spr_finish.h): standing on top wins level 1 (he jumps on the boxes,
//     then the LEVEL 1 graphic, level1.h, with the large hopping RAMio, 6 sprites, below it); a key
//     starts L 1-a again with the score kept. See "level 1 finish".
// Keys: arrows ([ ]) walk, space jumps (twice: flies), p pause, r restart, h / ? help.
// Serial port: 115200 baud. Every key acts at once (no Enter); the sketch switches the game keys of
// the terminal script on (ESC ] GK1 BEL).
//
// Sound (design 0x2B and later, user 2026-12-21; XO4Sid driver, separate from XO4Vic, same SPI bus):
//   - start-up: the 8 SIDLoops (game_sfx.h) are loaded into the sidplayer loop RAM and checked;
//     sndEntry names what each entry holds.
//   - start mode (start screen and help page): the "super ramio tune" (super_ramio_tune.h) plays over
//     SPI and loops; it stops when a game starts.
//   - game: landing, hit hard (enemy, health lost), end of health (then game over), small hit (walked
//     into a block), jump (also the second jump), level reached (level 1 won), points scored (also the
//     100 points for every new sub-level). The flying bullet: a rocket sound over SPI (noise on voice 3,
//     high to low pitch over its flight, see rocketFrame).
//     Voice 1: jump / landing / small hit, voice 2: hits / end of health / game over, voice 3: points /
//     level reached; slot = voice - 1, so a new effect replaces the last one on its voice.
//   Third-party sounds and tune: internal test use only.
//
// Files: XO4Vic.h / .cpp (SPI driver, same copy as the other sketches), world.h, world_b.h, world_c.h, spr_ramio.h, big_ramio.h, spr_enemy.h, spr_plant.h,
// spr_block.h, spr_blackbird.h, bird.h, spr_crawler.h, font_c64.h; sound: XO4Sid.h / .cpp (same copy as
// SID_Loops), game_sfx.h, super_ramio_tune.h
#include <XO4Vic.h>
#include <XO4Sid.h>
#include "game_sfx.h"
#include "super_ramio_tune.h"
#include "world.h"
#include "world_b.h"
#include "world_c.h"
#include "spr_ramio.h"
#include "font_c64.h"
#include "spr_enemy.h"
#include "spr_plant.h"
#include "spr_block.h"
#include "spr_blackbird.h"
#include "bird.h"
#include "spr_crawler.h"
#include "gameover.h"
#include "title.h"
#include "level1.h"
#include "spr_finish.h"
#include "big_ramio.h"

using namespace vic;

XO4Vic vicChip;                                   // CS D4, IRQ D5, 12 MHz
XO4Sid sndChip;                                   // the SID / sidplayer: same CS D4 and SPI bus

// ==================================================================== sound
// which SIDLoop entry holds which sound (the game_sfx set, loaded at start-up)
enum SndEntry : uint8_t {
    SND_LANDING       = game_sfx_SFX_LANDING,        // song 5
    SND_HIT_HARD      = game_sfx_SFX_HIT_HARD,       // song 6
    SND_END_OF_HEALTH = game_sfx_SFX_END_OF_HEALTH,  // song 9
    SND_SMALL_HIT     = game_sfx_SFX_SMALL_HIT,      // song 10
    SND_JUMP          = game_sfx_SFX_JUMP,           // song 11
    SND_GAME_OVER     = game_sfx_SFX_GAME_OVER,      // song 16
    SND_LEVEL_REACHED = game_sfx_SFX_LEVEL_REACHED,  // song 17
    SND_POINTS        = game_sfx_SFX_POINTS_SCORED   // song 13
};
const uint8_t VO_MOVE = 1, VO_HURT = 2, VO_GAIN = 3;  // SID voice per sound group (slot = voice - 1)
const uint8_t BUMP_GAP_FRAMES = 20;               // small hit: at most once per 1/3 s while pushing
static bool     sndOk = false;                    // a design with the sidplayer (0x2B or later) answered
static bool     gameOverDue = false;              // game over sound after "end of health" ends
static uint8_t  gameOverWait = 0;                 // frames before the first check
static uint32_t frameNo = 0;                      // video frames (for the small hit gap)
static uint32_t bumpFrame = 0;                    // last frame he walked into a block

static void sfx(uint8_t entry, uint8_t voice)
{
    if (sndOk) sndChip.playLoop(voice - 1, entry, voice);
}

// the super ramio tune: stream over SPI (00-18 reg,val | 80+n end frame, wait n | 7E loop | 7F end)
static bool     music = false;
static uint32_t mPos, mWait, mPeriodUs, mNextUs;

static void musicTick()
{
    if (mWait) { mWait--; return; }
    const SidSong &s = SUPER_RAMIO_TUNE_SONGS[0];
    for (;;) {
        if (mPos >= s.len) { music = false; return; }
        uint8_t b = s.data[mPos++];
        if (b <= 0x18) sndChip.write(b, s.data[mPos++]);
        else if (b >= 0x80) { mWait = b & 0x7F; return; }
        else if (b == 0x7E && s.loop >= 0) mPos = (uint32_t)s.loop;
        else { music = false; return; }
    }
}

// start mode on / off: the tune from the start; off = all SID registers 0, volume back to full
static void musicOn(bool on)
{
    if (!sndOk || on == music) return;
    music = on;
    if (on) {
        mPos = 0; mWait = 0;
        mPeriodUs = 100000000UL / SUPER_RAMIO_TUNE_SONGS[0].hz_x100;
        mNextUs = micros();
    } else {
        sndChip.reset();
        sndChip.volume(0x0F);                     // the effects carry no volume writes
    }
}

// every pass of loop(): one tune frame when it is due; after a long draw it goes on from now
static void musicPoll()
{
    if (!music || (int32_t)(micros() - mNextUs) < 0) return;
    mNextUs += mPeriodUs;
    if ((int32_t)(micros() - mNextUs) > (int32_t)(4 * mPeriodUs)) mNextUs = micros();
    musicTick();
}

// all effects off (a game starts, or the start screen / help page comes)
static void sfxStop()
{
    gameOverDue = false;
    if (sndOk) { sndChip.stopLoop(0xFF); sndChip.clearEnded(0xFF); }
}

// once per video frame: the game over sound follows "end of health"
static void soundFrame()
{
    frameNo++;
    if (!gameOverDue || !sndOk) return;
    if (gameOverWait) { gameOverWait--; return; }
    if (sndChip.loopsPlaying() & (1 << (VO_HURT - 1))) return;
    gameOverDue = false;
    sfx(SND_GAME_OVER, VO_HURT);
}

// start-up: load the 8 SIDLoops and check them (sound stays off with an older design)
static void soundBegin()
{
    sndChip.begin();
    uint8_t v = sndChip.version();
    if (v < 0x2B) {
        Serial.print(F("design 0x")); Serial.print(v, HEX); Serial.println(F(": no sidplayer, no sound"));
        return;
    }
    sndChip.stopLoop(0xFF);
    sndChip.reset();
    sndChip.setTick((uint16_t)(100000000UL / game_sfx_HZ_X100));   // 59.83 Hz effect frames
    sndChip.lockVoices(true);
    sndChip.volume(0x0F);
    uint32_t ms = millis();
    sndOk = sndChip.loadLoops(game_sfx_IMAGE, sizeof game_sfx_IMAGE);
    Serial.print(F("SIDLoops: ")); Serial.print(sizeof game_sfx_IMAGE); Serial.print(F(" bytes in "));
    Serial.print(millis() - ms); Serial.println(sndOk ? F(" ms, verify ok") : F(" ms, VERIFY FAILED - no sound"));
    if (sndOk)
        for (uint8_t i = 0; i < 8; i++) {
            Serial.print(F("  entry ")); Serial.print(i); Serial.print(F(": ")); Serial.println(game_sfx_NAMES[i]);
        }
}

// CLUT1 (crawler_clut0 from spr_crawler.h = plant_clut0 + the Crawler blues): text and border use only
// entries 0 (black border), 1 white, 6 blue, 11 black (status cells: with the cell background on,
// background 0 is transparent) and 15 light grey; the plant (sprite 3) uses entries 2-5 and
// 7-10 (and 1, 11), the Crawler entries 12-14 (and 1, 11).
const uint8_t TEXT_BLACK = DARK_GREY;

// ---- background scroll
static uint8_t scrollSpeed = 3;                   // AUTOSCROLLX [2:0]: 3 = 1 pixel per 2 frames
static const bool scrollRight = false;            // the picture always moves left (offset counts up)
static uint8_t pausedSpeed = 0;

// ---- RAMio
const int GROUND_Y = 167;                         // picture line his feet stand on (stones start at 168)
static const bool expanded = false;               // RAMio always normal size (only blocks are magnified)
static int  sprH()  { return expanded ? 42 : 21; }
static int  sprK()  { return expanded ? 2 : 1; }
static int  manY()  { return 51 + GROUND_Y + 1 - sprH(); }          // feet on GROUND_Y
static int  minX()  { return 24 - sprK() * SPR_BODY_X0; }           // figure at the left window edge
static int  maxX()  { return 344 - sprK() * (SPR_BODY_X1 + 1); }     // figure at the right window edge
static int  midX()  { return 24 + 160 - 12 * sprK(); }
const int GO_MAN_X = 24 + 160 - 24;               // game over: 2x RAMio (48 x 42) centred,
const int GO_MAN_Y = 51 + GROUND_Y + 1 - 42;      // feet on the ground (top: picture line 126)

static int  manX = 0;
static bool manRight = true;                      // facing right
// He stands on the ground, and the ground scrolls: every frame he moves with the scroll offset
// (OFFSETX read back), so standing still he drifts left with the picture; at the window edge he
// stays. Walking adds KEY_STEP per key on top: about 60 px/s against 30 px/s of scroll speed 3.
const int KEY_STEP = 2;                           // X per received [ or ] (3 was running)
static uint16_t prevOff = 0;                      // OFFSETX of the previous frame
const uint8_t PHASE_KEYS = 4;                     // keys per walking picture
const uint8_t IDLE_FRAMES = 4;                    // frames without a key before the standing sprite
static uint8_t keyCnt = 0, idle = IDLE_FRAMES;
static uint8_t phase = 0;                         // walking picture 0..2 (sheet figures 5, 6, 7)
static int8_t shown = -1;                         // pose in sprite slot 0 (-1: none yet)

// jump (space): Y offset in 1/16 line; start speed 6.4 lines/frame, gravity 0.375 line/frame^2
// -> about 54 lines high (2 x the first version), 34 frames (0.57 s) in the air (doubled when expanded)
const int JUMP_V0 = 102, GRAVITY = 6;
// second space in the air: he flies - a new push upwards and less gravity until he lands
// (start speed 4.5 lines/frame, gravity 0.25 line/frame^2: about 40 lines higher), poses
// fly 1 (sheet figure 13) for the first FLY_FRAMES, then fly 2 (14) until he lands
const int FLY_V0 = 72, FLY_GRAVITY = 4;
const int MAX_JUMP = 120 * 16;                    // highest point: feet 120 lines above the ground
const uint8_t FLY_FRAMES = 8;                     // frames of the take-off picture (fly 1)
static bool jumping = false, flying = false;
static int  jumpY = 0, jumpV = 0;
static uint8_t flyCnt = 0;
static bool flyPhase = false;
static bool atEdge = false;                       // pushed against the left edge by the scroll: he sits

// ---- health (text overlay)
const uint8_t HEALTH_COLOUR = (WHITE << 4) | BLUE;   // colour RAM: [7:4] cell background, [3:0] text (GAME OVER)
const uint8_t STATUS_COLOUR = (TEXT_BLACK << 4) | WHITE;   // health / FLY / score: white on black
const uint8_t STATUS_ROW = ROWS - 1;              // bottom row
// bottom row: health (columns 0-3), "FLY " + double-jump bar (12-20), level "L 1-a" (23-27),
// score (right aligned). The bar: 5 blocks (font code 0x01, own block glyph in font_c64.h) in red
// (CLUT1 entry 8 FF1F1F, colour ORANGE) on black. The double jump empties it; it refills one block
// per FLY_CHARGE_FRAMES (0.8 s, full after 4 s); only a full bar lets the second space fly.
const uint8_t FLY_COL = 12;                       // "FLY " at columns 12-15, blocks at 16-20
const uint8_t FLY_BLOCKS = 5;
const uint8_t FLY_CHARGE_FRAMES = 48;
const uint8_t LEVEL_COL = 23;                     // "L 1-a" at columns 23-27
const uint8_t FLY_BAR_COLOUR = (TEXT_BLACK << 4) | ORANGE;   // CLUT1 entry 8: red
static uint8_t flyCharge = FLY_BLOCKS;            // blocks filled; FLY_BLOCKS = double jump ready
static uint8_t flyChargeFrames = 0;
const uint8_t TEXT_CLEAR = 0x00;                  // background 0: the picture shows through
const uint8_t HEALTH_FRAMES = 12;                 // 0.2 s at 59.94 Hz per step
const int8_t  HEALTH_STEP = 5;                    // % per step: 25% per second at the edge
static int16_t health = 100;                      // 0..HEALTH_MAX %
const int16_t HEALTH_MAX = 100;                   // health never above 100% (user, 2026-12-19)
static uint8_t sitFrames = 0;                     // frames sitting at the edge since the last step
static bool    gameOver = false;
static bool    titleScreen = false;              // the start screen is shown (no game running)
static bool    splashScreen = false;             // the start-up screen is shown (before the start screen)
static bool    helpScreen = false;               // the help page is shown (see showHelp)
const uint32_t SCREEN_SWAP_MS = 30000;            // no key: start screen <-> help page every 30 s
static uint32_t overMs = 0;                       // time of the game over (keys ignored shortly after)
static uint32_t score = 0;

// ---- sprites on (0 RAMio, 1 Flyer, 2 Missile, 3 plant, 4 black Flyer, 5-7 blocks)
static uint8_t sprMask = 0;
static void spritesOn(uint8_t bits, bool on)
{
    uint8_t m = on ? (uint8_t)(sprMask | bits) : (uint8_t)(sprMask & ~bits);
    if (m != sprMask) { sprMask = m; vicChip.enableSprites(sprMask); }
}

// ---- random waits: frames (59.94 per second) before the next one comes, one table for all
enum { W_BIRD, W_BIRD_BLACK, W_MISSILE, W_PLANT, W_BLOCKS, W_COUNT };
struct WaitRange { uint16_t lo, hi; };
static const WaitRange waitTab[W_COUNT] = {
    {  90, 300 },                                 // Flyer           1.5 .. 5 s
    { 360, 1200 },                                // black Flyer     6 .. 20 s (4 times rarer)
    {  90, 240 },                                 // Missile or Crawler  1.5 .. 4 s
    { 240, 600 },                                 // plant   4 .. 10 s
    { 300, 900 },                                 // block structure 5 .. 15 s
};
// ---- difficulty per sub-level (user 2026-12-22), index = level (0 = L 1-a, 1 = L 1-b, 2 = L 1-c)
struct LevelDiff {
    uint8_t missileDefPct;                           // % of Missile's walking time in defense
    uint8_t plantPct;                             // plant comes this % as often (wait / pct)
    uint8_t blackPct;                             // black Flyer speed in %
    uint8_t crawlerJumpPct;                        // % chance the Crawler jumps again (keeps jumping)
};
static const LevelDiff levelDiff[3] = {
    { 35, 100, 100,   0 },                        // L 1-a: defense more often than before (was about 20%)
    { 50, 125, 110,  50 },                        // L 1-b
    { 90, 200, 120, 100 },                        // L 1-c
};
static uint8_t lvIdx();                           // the current level, 0..2 (defined with the levels)
#define DIFF (levelDiff[lvIdx()])

static uint16_t waitFor(uint8_t w)
{
    uint16_t f = (uint16_t)random(waitTab[w].lo, waitTab[w].hi + 1);
    if (w == W_PLANT) f = (uint16_t)((uint32_t)f * 100 / DIFF.plantPct);
    return f;
}

// ---- blocks (sprites 5-7, and sprite 4 as the fourth block; CLUT0 = the world colours, own
// drawing in spr_block.h): obstacle structures of up to 4 blocks, standing on the ground, coming in
// from the right with the ground (no own movement). Every block is 24 x 21, never magnified
// (user 2026-12-21). Sprite 4 is the black Flyer's sprite: while a 4-block structure is on the
// screen the black Flyer does not start (it waits), and while it flies only structures of 1-3
// blocks are chosen; as a block, sprite 4 uses CLUT0 (blockSpawn), the black Flyer sets CLUT3 back.
// A block on top of another stands fully on it, so every block is solid from the ground up to its
// top. A structure is at most 3 blocks (BLK_MAX_H = 63 lines) high. RAMio cannot walk through
// them: he stops (and drifts left with them); he can stand on them and jump on or over them.
// Missile never appears on them: the turtle turns at a block (and again at the right edge),
// the bullet explodes in front of it. A Crawler jumps onto blocks up to CRAWLER_REACH above its feet
// and turns at higher ones. A plant that comes while a structure is at the right sits on
// top of its right end, but not on a top 3 blocks high (RAMio cannot reach it): then it waits.
const uint8_t BLK0 = 5;                           // first block sprite: 5, 6, 7; the fourth: 4
const uint8_t BLK_SPR4 = 4;                       // = BIRD_BLACK
const int BLK_W = 24, BLK_H = 21, BLK_X0 = 344;
const int BLK_MAX_H = 3 * BLK_H;                  // highest structure (lines): 3 blocks
struct BlkPart  { uint8_t dx, by; };              // X from the structure's left, bottom above the ground
struct BlkShape { uint8_t n; BlkPart p[4]; };
static const BlkShape blkShapes[] = {
    { 1, { { 0, 0 } } },                                          //  0 one block                21
    { 2, { { 0, 0 }, { 24, 0 } } },                               //  1 two side by side         21
    { 2, { { 0, 0 }, { 0, 21 } } },                               //  2 two stacked (finish)     42
    { 3, { { 0, 0 }, { 24, 0 }, { 48, 0 } } },                    //  3 three in a row           21
    { 3, { { 0, 0 }, { 24, 0 }, { 24, 21 } } },                   //  4 a step                   21/42
    { 3, { { 0, 0 }, { 0, 21 }, { 0, 42 } } },                    //  5 tower of three           63
    { 3, { { 0, 0 }, { 24, 0 }, { 12, 21 } } },                   //  6 pyramid of three         42
    { 4, { { 0, 0 }, { 24, 0 }, { 48, 0 }, { 72, 0 } } },         //  7 four in a row            21
    { 4, { { 0, 0 }, { 24, 0 }, { 0, 21 }, { 24, 21 } } },        //  8 square of four           42
    { 4, { { 0, 0 }, { 24, 0 }, { 24, 21 }, { 48, 0 } } },        //  9 pyramid: 3 + 1 on top    21/42
    { 4, { { 0, 0 }, { 24, 0 }, { 24, 21 }, { 24, 42 } } },       // 10 one, then a tower of 3   21/63
    { 4, { { 0, 0 }, { 0, 21 }, { 0, 42 }, { 24, 0 } } },         // 11 tower of 3, one beside   63/21
    { 4, { { 0, 0 }, { 24, 0 }, { 48, 0 }, { 12, 21 } } },        // 12 3 + 1 on top, left       21/42
    { 3, { { 0, 0 }, { 24, 0 }, { 0, 21 } } },                    // 13 a step down              42/21
    { 2, { { 0, 0 }, { 48, 0 } } },                               // 14 two with a gap           21
    { 4, { { 0, 0 }, { 24, 0 }, { 48, 0 }, { 48, 21 } } },        // 15 staircase start          21/42
};
const uint8_t BLK_SHAPES = sizeof(blkShapes) / sizeof(blkShapes[0]);
static bool     blkOn = false;
static uint16_t blkWait = 0;
static int      blkX = 0;                         // X of the structure's left edge
static uint8_t  blkShape = 0;
static int      blkWidth = 0;                     // width of the structure (pixels)

// ---- level 1 finish (L 1-c): after FINISH_FRAMES of play on L 1-c (not counting pauses) the next
// block structure is the finish: two striped boxes stacked (spr_finish.h, shape BLK_STACK2, 42 lines).
// From its first appearance on no new Missile / Crawler / plant start (a clear path); boxes that
// scroll out on the left come again after the normal block wait. Standing on top of them wins level 1
// (levelWin): the scroll stops, enemies and plant vanish, RAMio jumps up and down on the boxes; after
// WIN_JUMP_FRAMES the LEVEL 1 graphic (level1.h) is drawn into the background (top line LV1_TOP) and
// PRESS A KEY; he keeps jumping. A key (not an arrow): L 1-a again with the score kept (playOn).
const uint8_t  BLK_STACK2 = 2;                    // blkShapes[2]: two blocks stacked
const uint32_t FINISH_FRAMES = 1800;              // 30 s at 59.94 Hz (was 60 s)
const uint32_t LEVEL_MIN_FRAMES = 1800;           // 30 s on a sub-level before the right edge ends it
const uint16_t WIN_JUMP_FRAMES = 120;             // 2 s of jumping before the LEVEL 1 graphic
const int      WIN_JUMP_V0 = 46;                  // his jump on the boxes: about 16 lines (gravity 4/16)
const int      LV1_TOP = 32;                      // LEVEL 1 graphic: lines 32-79, above his highest jump
static uint32_t lcFrames = 0;                     // frames played on this sub-level (not counting pauses)
static bool     finishDue = false;                // 30 s played on L 1-c: the next structure is the finish
static bool     finishSeen = false;               // the finish has appeared: no new enemies / plant
static bool     finishOn = false;                 // the structure on the screen is the finish
static bool     levelWon = false;                 // level 1 won: winTick runs instead of manTick
static bool     winShown = false;                 // the LEVEL 1 graphic and PRESS A KEY are shown
static uint16_t winT = 0;                         // frames since the win

// block i of the structure: left X, width, top (lines above the ground)
static uint8_t blkN()        { return blkOn ? blkShapes[blkShape].n : 0; }
static int     bL(uint8_t i)   { return blkX + blkShapes[blkShape].p[i].dx; }
static int     bW(uint8_t)     { return BLK_W; }
static int     bTop(uint8_t i) { return blkShapes[blkShape].p[i].by + BLK_H; }
static int     blkRight()      { return blkOn ? blkX + blkWidth : blkX; }
static uint8_t bSpr(uint8_t i) { return i < 3 ? (uint8_t)(BLK0 + i) : BLK_SPR4; }   // sprite of block i
static bool    blkUses4()      { return blkOn && blkShapes[blkShape].n == 4; }       // sprite 4 is a block
static uint8_t blkMask()       { return (uint8_t)(0xE0 | (blkUses4() ? 1 << BLK_SPR4 : 0)); }
static bool    blackBirdBusy();                   // the black Flyer is in the air (after the birds)
static void    blackBirdLost();                   // sprite 4 got a block picture (after the birds)

static void blockHide(uint16_t wait)
{
    spritesOn(blkMask(), false);
    blkOn = false; finishOn = false; blkWait = wait;
}

static void blockSpawn()
{
    if (finishDue) {                              // the level 1 finish: two striped boxes stacked
        blkShape = BLK_STACK2; blkX = BLK_X0; blkWidth = BLK_W;
        vicChip.loadSprite(BLK0, finish_data);
        vicChip.loadSprite(BLK0 + 1, finish_data);
        vicChip.setSpriteExpand(0, 0);
        blkOn = true; finishOn = true; finishSeen = true;
        Serial.println(F("the finish comes: two striped boxes - climb on top to win level 1"));
        return;
    }
    do {                                          // the black Flyer flies: no 4-block structure
        blkShape = (uint8_t)random(0, BLK_SHAPES);
    } while (blkShapes[blkShape].n == 4 && blackBirdBusy());
    const BlkShape &s = blkShapes[blkShape];
    blkX = BLK_X0; blkWidth = 0;
    for (uint8_t i = 0; i < s.n; i++) {
        if (bSpr(i) == BLK_SPR4) {                // the fourth block: sprite 4 in the world colours
            vicChip.setSpriteClut(BLK_SPR4, 0);
            blackBirdLost();
        }
        vicChip.loadSprite(bSpr(i), block_data[random(0, 3)]);
        if (s.p[i].dx + BLK_W > blkWidth) blkWidth = s.p[i].dx + BLK_W;
    }
    vicChip.setSpriteExpand(0, 0);                // never magnified
    blkOn = true;
    Serial.print(F("blocks: shape ")); Serial.println(blkShape);
}

// once per frame: d = pixels the ground moved left; room = nothing on the ground at the right edge
static void blockTick(int d, bool room)
{
    if (!blkOn) {
        if (blkWait && --blkWait) return;
        if (!room) return;                        // a bit later
        blockSpawn();
    } else {
        blkX -= d;                                // moves with the ground
    }
    if (blkRight() <= 0 || blkX > 420) { blockHide(waitFor(W_BLOCKS)); return; }
    uint8_t on = 0;
    for (uint8_t i = 0; i < blkN(); i++) {
        int x = bL(i);
        if (x <= 0) continue;                     // gone on the left (sprite X cannot go below 0)
        vicChip.setSpritePos(bSpr(i), x, 51 + GROUND_Y + 1 - bTop(i));
        on |= (uint8_t)(1 << bSpr(i));
    }
    spritesOn((uint8_t)(blkMask() & ~on), false);
    spritesOn(on, true);
}

// height (lines above the ground) of the highest block under X L..R-1 (0: none)
static int blkTopAt(int L, int R)
{
    int top = 0;
    for (uint8_t i = 0; i < blkN(); i++) {
        int cl = bL(i);
        if (R > cl && L < cl + bW(i) && bTop(i) > top) top = bTop(i);
    }
    return top;
}

// RAMio's body X range and his floor (in jumpY units: 1/16 line, divided by the expansion)
static int manL() { return manX + sprK() * SPR_BODY_X0; }
static int manR() { return manX + sprK() * (SPR_BODY_X1 + 1); }
static int toJumpY(int lines) { return lines * 16 / sprK(); }
static int manBot() { return manY() - ((sprK() * jumpY) >> 4) + sprH() - 1; }   // his bottom line on the screen
static int manBotPrev = 0;                        // his bottom line in the previous frame
static int floorY() { return toJumpY(blkTopAt(manL(), manR())); }

// keeps RAMio out of the blocks he is lower than: back to the side he came from (prevX);
// true when a block stopped him
static bool blockPushMan(int prevX)
{
    if (!blkOn) return false;
    bool hit = false;
    for (uint8_t pass = 0; pass < 3; pass++) {
        bool moved = false;
        for (uint8_t i = 0; i < blkN(); i++) {
            int h = bTop(i);
            if (jumpY >= toJumpY(h)) continue;    // he is level with the top or above it
            int cl = bL(i), cr = cl + bW(i);
            if (manR() > cl && manL() < cr) {
                int pc = prevX + sprK() * (SPR_BODY_X0 + SPR_BODY_X1 + 1) / 2;
                if (pc < (cl + cr) / 2) manX = cl - sprK() * (SPR_BODY_X1 + 1);
                else                     manX = cr - sprK() * SPR_BODY_X0;
                moved = true; hit = true;
            }
        }
        if (!moved) break;
    }
    if (manX < minX()) manX = minX();
    if (manX > maxX()) manX = maxX();
    int top = toJumpY(blkTopAt(manL(), manR()));
    if (jumpY < top) {                            // squeezed at the window edge: he climbs on top
        jumpY = top; jumpV = 0; jumping = false; flying = false;
    }
    return hit;
}

// ---- Flyer (sprite 1, CLUT3) and the rare black Flyer (sprite 4, CLUT3: the same pictures with
// the colours remapped, spr_blackbird.h): twice as fast, 200 points and +50% health (up to
// HEALTH_MAX = 100%). Both can fly at the same time, each with its own random wait.
const uint8_t BIRD = 1, BIRD_BLACK = 4;
const int BIRD_VX = 24;                           // speed to the left in 1/16 pixel per frame (1.5 px)
const int BIRD_X0 = 344;                          // start just right of the window (X 344 = right edge)
// picture line of the bird sprite top (bird lines 3-17, bob +-6): only a double jump reaches it.
// A single jump lifts his head (jump pose) from line 150 by 57 to line 93; the bird's lowest pixel
// stays at line 88 or above. A double jump reaches line 51 (second space at the top) up to line 31
// (MAX_JUMP); the bird's lowest pixel is at line 55 or below, so even the late double jump hits it.
const int BIRD_TOP_MIN = 44, BIRD_TOP_MAX = 64;
const uint8_t BIRD_WING_FRAMES = 10;              // frames per wing picture
const uint8_t FEATHER_FRAMES = 72, FEATHER_BLINK = 30;    // feathers sink, blink the last frames
static const int8_t bob[32] = { 0, 1, 2, 3, 4, 5, 5, 6, 6, 6, 5, 5, 4, 3, 2, 1,
                                0, -1, -2, -3, -4, -5, -5, -6, -6, -6, -5, -5, -4, -3, -2, -1 };
static Bird birds[2] = {                          // type Bird: bird.h
    { BIRD,       W_BIRD,       BIRD_VX,     100,  0, bird_data,      B_WAIT, 0, 0, 80, 0, 0, 0, -1 },
    { BIRD_BLACK, W_BIRD_BLACK, 2 * BIRD_VX, 200, 50, blackbird_data, B_WAIT, 0, 0, 80, 0, 0, 0, -1 },
};
// sprite 4 is shared with the fourth block (see the blocks)
static bool blackBirdBusy() { return birds[1].state != B_WAIT; }
static void blackBirdLost() { birds[1].shown = -1; }    // its picture must be loaded again

// ---- Missile (sprite 2, CLUT3 shared with Flyer): walks in from the right on the ground,
// changes into a bullet somewhere between 1/3 and 2/3 of the way and flies on fast.
//   landing on top (falling, feet at least STOMP_MIN lines up): 100 points (turtle), 300 (bullet);
//     it blinks and is gone, he bounces up
//   the bullet hits him: -50% health, the bullet explodes, he sits on the ground for a moment
//   he runs into the turtle: -20% health, he is knocked back to his side, sitting on the ground;
//     the turtle walks on (he cannot be hit again for HIT_GUARD frames)
const uint8_t MISSILE = 2;
const int MISSILE_X0 = 344;                          // start just right of the window
const int MISSILE_WALK_VX = 6;                       // walking: 0.375 px per frame on the ground (moves
                                                  // with the ground too: 0.875 px/frame on the screen,
                                                  // about 20% faster than the earlier 0.75)
const int BULLET_VX = 100;                        // bullet: 6.25 px per frame (20% faster than 5.2)
const uint8_t MISSILE_WALK_FRAMES = 12;              // frames per walking picture
const uint8_t MISSILE_CHANGE_FRAMES = 30;            // frames of the change picture (stands still)
const uint8_t MISSILE_HOP_MAX = 30, MISSILE_HOP_FRAMES = 8;   // after the change picture: hop 0..30 px up in 8 frames,
                                                  // then the bullet flies left at that height (over lower blocks)
static uint8_t missileHop = 0;                       // this bullet's hop height (pixels)
static int16_t missileH16 = 0;                       // Missile's height above the ground (1/16 px)
const uint8_t MISSILE_GONE_FRAMES = 30;              // defeated or after a hit: blinks, then gone
const int STOMP_MIN = 6;                          // feet at least this many lines above the ground
const int STOMP_DX = 12;                          // landing counts when his middle is within half an
                                                  // enemy's width (24 / 2) of its middle, either side
const int8_t BULLET_COST = 50, TURTLE_COST = 20;  // % health
const uint16_t STOMP_TURTLE = 100, STOMP_BULLET = 300;   // points
const uint8_t BOOM1_FRAMES = 8, BOOM_FRAMES = 24; // explosion: small burst, then the large one
const uint8_t FLAT_FRAMES = 60, FLAT_BLINK = 24;  // flat turtle: lies 1 s, blinks the last frames
const uint8_t STUN_FRAMES = 45;                   // he sits after a hit (0.75 s), keys ignored
const uint8_t KNOCK_FRAMES = 12, KNOCK_V = 3;     // knock-back by the turtle: 3 px per frame, 36 px
const uint8_t HIT_GUARD = 90;                     // frames after a hit without a new hit (1.5 s)
enum MissileState : uint8_t { E_WAIT, E_WALK, E_CHANGE, E_BULLET, E_GONE, E_BOOM, E_FLAT, E_CRAWLER };
// defense: while walking the turtle switches between normal walking and its spiky shell (defense
// 1 / 2 as its walking pictures). Then landing on it does not flatten it: touching or landing on it
// costs 20% and knocks RAMio back. Reaching the change point ends it. A defense lasts 2..3 s; the
// normal walks in between are as long as the level's share of defense asks (levelDiff.missileDefPct),
// and a new turtle starts in either phase with that chance, so the share holds from the start.
const uint16_t MISSILE_DEF_LO = 120, MISSILE_DEF_HI = 180;             // frames in defense
static bool     missileDef = false;
static uint16_t missileDefT = 0;                     // frames left: until the defense, or of the defense
static uint16_t missileDefFrames(bool def)           // length of the next defense / normal walk
{
    uint16_t d = (uint16_t)random(MISSILE_DEF_LO, MISSILE_DEF_HI + 1);
    if (def) return d;
    uint16_t pct = DIFF.missileDefPct;               // normal walk = d * (100 - pct) / pct, at least 1
    uint16_t n = (uint16_t)((uint32_t)d * (100 - pct) / pct);
    return n ? n : 1;
}

// ---- Crawler (sprite 2 like Missile, CLUT1: the blues in entries 12-14, spr_crawler.h). The
// enemy slot holds either a Missile or a Crawler, chosen at random each time it comes. The Crawler
// crawls to the left (crawl 1 / 2), stops now and then, and jumps now and then: crouch picture, then
// crawl 2 in the air, straight up or forward, as high as RAMio's jump. It lands on blocks or jumps
// over them; the plant does not touch it. It hits RAMio (on the ground or in the air):
// -30% health, knocked back. RAMio landing on it flattens it: 200 points.
const int CRAWLER_VX = 10;                         // crawling: 0.6 px per frame + the ground (was 0.3)
const int CRAWLER_JUMP_VX = 40;                    // forward jump: 2.5 px per frame (was 2)
const uint16_t CRAWLER_WALK_LO = 30, CRAWLER_WALK_HI = 110;   // frames of one crawl (was 60..240): it
                                                  // decides more often - turn to RAMio, stop, or jump
const uint8_t CRAWLER_CRAWL_FRAMES = 10;           // frames per crawling picture
const uint8_t CRAWLER_CROUCH_FRAMES = 10;          // crouch picture before the jump
const uint16_t CRAWLER_POINTS = 200;
const int8_t CRAWLER_COST = 30;                    // % health
const int CRAWLER_REACH = 48;                      // highest block top above its feet it jumps onto (its jump:
                                                  // about 54 lines); at a higher one it turns
enum CrawlerState : uint8_t { G_WALK, G_STOP, G_CROUCH, G_AIR, G_FLAT };
static CrawlerState gState = G_WALK;
static int8_t   gDir = -1;                        // crawling: -1 to the left, +1 to the right
static uint16_t gLeft = 0;                        // frames left in this walk / stop
static int      gY16 = 0, gVy = 0, gVx = 0;      // feet above the ground (1/16 line), speeds
static bool     gForward = false;                 // the coming jump goes forward
const uint8_t   CRAWLER_BOUNCE_FRAMES = 15;        // after a bounce in the air: no new bounce for a moment
static uint8_t  gBounce = 0;
static uint8_t stun = 0, knock = 0, guard = 0;    // RAMio after a hit: sitting, knock-back, protected
static int8_t  knockDir = 0;
static uint8_t hideMan = 0;                       // frames RAMio is hidden (bullet explosion on him)
static int     groundD = 0;                       // pixels the ground moved left this frame
static bool    boomOnMan = false;                 // the explosion follows RAMio (else it stays put)
static bool    boomOnGround = false;              // the explosion stays on the ground (plant or block), moves with it
static MissileState missileState = E_WAIT;
static uint16_t missileWait = 0;
static int8_t   missileDir = -1;                     // turtle walking: -1 to the left, +1 to the right
static uint8_t  missileMirror[252];                  // walking picture mirrored (walking to the right)
static int32_t  missileX16 = 0;
static int      missileChangeX = 0;                  // X where it turns into a bullet
static uint16_t missileT = 0;
static int8_t   missileShown = -1;                   // picture in slot 2

// ---- plant (sprite 3, CLUT1): comes in from the right with the scrolling ground, does
// not move by itself, eats (2 pictures), leaves on the left. RAMio cannot defeat it: touching it
// or landing on it costs 20% and knocks him back. A Missile turtle touching it eats it; when the
// bullet hits it, bullet and plant vanish and the explosion is on the plant's place.
const uint8_t PLANT = 3;
const int PLANT_X0 = 344;
const uint8_t PLANT_EAT_FRAMES = 15;              // frames per eating picture
const uint8_t TRASH_FRAMES = 60, TRASH_BLINK = 24;
const int8_t PLANT_COST = 20;                     // % health
enum PlantState : uint8_t { P_WAIT, P_EAT, P_TRASHED };
static PlantState plantState = P_WAIT;
static uint16_t plantWait = 0;
static int      plantBase = 0;                    // lines above the ground: 0, or on top of a block column
static int32_t  plantX16 = 0;
static uint16_t plantT = 0;
static int8_t   plantShown = -1;                  // picture in slot 3
// lunge: while eating, after a random 3..6 s the plant shows its bite toward RAMio (pose 3 left /
// pose 4 right) for 1/3 s, then jumps one sprite width (24 px) toward him in one frame and eats on
// there. On blocks only when the full 24 px land on the same block top; otherwise skipped.
const uint16_t PLANT_LUNGE_LO = 180, PLANT_LUNGE_HI = 360;   // frames between lunges (3..6 s)
const uint8_t  PLANT_WARN_FRAMES = 20;            // bite picture before the jump (1/3 s)
const int      PLANT_LUNGE_PX = 24;
static uint16_t plantLungeWait = 0;
static uint8_t  plantWarn = 0;                    // frames left of the bite picture (0: none)
static int8_t   plantLungeDir = -1;

// game keys of the terminal script (held arrow keys sent as [ ], space once per press)
static void gameKeys(bool on)
{
    Serial.print(on ? F("\x1B]GK1\x07") : F("\x1B]GK0\x07"));
}

// ==================================================================== background

static void applyScroll()
{
    vicChip.setAutoScrollX((uint8_t)((scrollRight ? 0x08 : 0x00) | (scrollSpeed & 7)));
}

// ---- levels: L 1-a (world.h), L 1-b (world_b.h: darker day, higher hills), L 1-c (world_c.h:
// night with stars, larger hills). Made by mkr1000/scripts/mkworld.py <out> <pv> <seam> a|b|c.
// (The PCB version of L 1-a, world_pcb.h, is kept in RAMio_Gameb.)
// Reaching the right window edge ends the sub-level: no new blocks, Missile / Crawler or plant
// start; once no block is on the screen, the next background is loaded (display off meanwhile),
// the plant and Missile / Crawler are removed, the Flyers fly on, RAMio starts 40 pixels from
// the left edge, health / score / FLY carry over. L 1-c is the last one for now (the final comes later).
static const uint8_t  *const lvBm[]   = { world_bm,   world_b_bm,   world_c_bm };
static const uint32_t *const lvClut[] = { world_clut, world_b_clut, world_c_clut };
const uint8_t LEVELS = 3;
const uint32_t LEVEL_POINTS = 100;                // points for reaching the next sub-level
static uint8_t level = 0;                         // 0 = L 1-a, 1 = L 1-b, 2 = L 1-c
static uint8_t lvIdx() { return level < LEVELS ? level : LEVELS - 1; }
static bool    levelEnd = false;                  // right edge reached: waiting for the blocks to go

// the level's bitmap into the VIC (32000 bytes in 1000-byte parts); returns the time in ms
static uint32_t loadLevelBitmap()
{
    uint32_t t0 = millis();
    const uint8_t *bm = lvBm[level];
    for (uint16_t a = 0; a < 32000; a += 1000) {
        vicChip.writeMem(BITMAP + a, bm + a, 1000);
        musicPoll();                              // the tune goes on while the picture loads
    }
    return millis() - t0;
}

// The MKR controls everything: the game assumes nothing about the VIC (reset values, the 6510 boot
// screen or an earlier sketch). Every writable VIC register gets the game's own value here, first a
// base value of 0 for all of them; loadWorld and the screens then set the ones that differ (mode,
// CLUTSEL, border, CR3, sprites, scroll). Base values the game relies on: $D021 background = 0, so
// picture pixel value 0 shows CLUT0 entry 0 (the sky); $D022-$D024 = 0; sprite priority, multicolour,
// memory pointers and IRQ enable = 0. All 4 CLUTs, the font, the colour RAM and the bitmap are loaded
// in full by loadWorld. Read-only / read-to-clear registers are not written: $D013/$D014 light pen,
// $D019 IRQ, $D01E/$D01F collisions, $D030 frame, $D03B-$D03F.
static void vicSetAll()
{
    static const uint8_t z[19] = { 0 };
    vicChip.writeMem(REGS + 0x00, z, 0x13);       // $D000-$D012: sprite X / Y, MSIGX, CR1, raster compare
    vicChip.writeMem(REGS + 0x15, z, 0x09);       // $D015-$D01D: enable, CR2, Y expand, memory, IRQ enable, priority, multicolour, X expand
    vicChip.writeMem(REGS + 0x20, z, 0x10);       // $D020-$D02F: border, background 0-3, sprite colours, CR3
    vicChip.writeMem(REGS + 0x31, z, 0x0A);       // $D031-$D03A: offsets, auto-scroll, CLUTSEL, sprite CLUTs, SPRREL
}

static void loadWorld()
{
    vicSetAll();                                  // every VIC register set by the game itself
    vicChip.resetSprites();                       // all off, X bit 8 clear, in front of the picture
    vicChip.setMode(XO4Vic::BITMAP);              // also: offsets 0, auto-scroll off
    vicChip.setDisplay(false);                    // load while the display is off
    vicChip.writeReg(R_CR3, 0x00);                // no swap, no overlay, no hires
    // CLUT0 = background graphics + obstacle blocks, CLUT1 = text / border + plant + Crawler,
    // CLUT2 = RAMio, CLUT3 = Flyer, black Flyer, Missile and its effects
    vicChip.loadPalette(0, lvClut[level]);        // the level's background colours (blocks follow)
    vicChip.loadPalette(1, crawler_clut0);         // text / border + plant + Crawler blues
    vicChip.loadPalette(2, spr_clut);
    vicChip.loadPalette(3, enemy_clut);
    vicChip.writeReg(R_CLUTSEL, 0x00);
    vicChip.setLayerClut(L_GRAPHICS, 0);          // background picture: CLUT0
    vicChip.setLayerClut(L_TEXT, 1);              // text: CLUT1
    vicChip.setLayerClut(L_BORDER, 1);            // border: CLUT1 (entry 0 black)
    sprMask = 0;                                  // resetSprites turned them all off
    vicChip.setSpriteClut(0, 2);                  // RAMio: CLUT2
    vicChip.setSpriteClut(BIRD, 3);               // Flyer: CLUT3
    vicChip.setSpriteClut(BIRD_BLACK, 3);         // black Flyer: CLUT3 (colours remapped in the pictures)
    vicChip.setSpriteClut(MISSILE, 3);               // Missile: CLUT3 (same table)
    vicChip.setSpriteClut(PLANT, 1);              // plant: CLUT1 (with the text colours)
    for (uint8_t i = 0; i < 3; i++)
        vicChip.setSpriteClut(BLK0 + i, 0);       // blocks: CLUT0 (the colours of the background)
    vicChip.setSpriteRelative(0x00);              // screen position, does not scroll with the picture
    vicChip.setSpriteExpand(0, 0);                // none magnified; blockSpawn sets the block bits
    vicChip.setBorder(BLACK);
    // text overlay for the health: CLUT1 (CLUTSEL text = 1), empty cells transparent
    vicChip.loadFont(font_c64);
    vicChip.clear(BLACK, TEXT_CLEAR);
    vicChip.writeReg(R_CR3, CR3_OVERLAY | CR3_CELLBG | CR3_TEXTFIX);

    uint32_t ms = loadLevelBitmap();
    vicChip.setDisplay(true);
    applyScroll();
    Serial.print(F("background L 1-")); Serial.print((char)('a' + level));
    Serial.print(F(" loaded in ")); Serial.print(ms); Serial.println(F(" ms"));
}

// ==================================================================== RAMio

static void showMan(bool walkPose)
{
    int8_t s;
    if (flying)        s = manRight ? (flyPhase ? SPR_FLY2_R : SPR_FLY1_R) : (flyPhase ? SPR_FLY2_L : SPR_FLY1_L);
    else if (jumping)  s = manRight ? SPR_JUMP_R : SPR_JUMP_L;
    else if (walkPose) s = (int8_t)((manRight ? SPR_WALK1_R : SPR_WALK1_L) + phase);
    else if (atEdge || stun) s = manRight ? SPR_SIT_R : SPR_SIT_L;
    else               s = manRight ? SPR_STAND_R : SPR_STAND_L;
    // called just after the display window: image and position change in the blank
    if (gameOver) return;                         // game over: the large sitting RAMio has slots 0-5
    if (s != shown) { vicChip.loadSprite(0, spr_data[s]); shown = s; }
    vicChip.setSpritePos(0, manX, manY() - ((sprK() * jumpY) >> 4));
    spritesOn(0x01, hideMan == 0);                // on once image and position are set; off in an explosion
}

// ==================================================================== health / game over

static void drawHealth()
{
    char s[16];
    snprintf(s, sizeof(s), "%-4s", "");           // 4 cells: "100%", "95% ", "0%  "
    char v[8];
    snprintf(v, sizeof(v), "%d%%", health);
    memcpy(s, v, strlen(v));
    vicChip.printAt(0, STATUS_ROW, s, STATUS_COLOUR);
}

// right aligned in the bottom row; the score only grows, so the text only gets longer
static void drawFlyBar(bool label)
{
    if (label) vicChip.printAt(FLY_COL, STATUS_ROW, "FLY ", STATUS_COLOUR);
    char s[FLY_BLOCKS + 1];
    for (uint8_t i = 0; i < FLY_BLOCKS; i++) s[i] = i < flyCharge ? '\x01' : ' ';
    s[FLY_BLOCKS] = 0;
    vicChip.printAt(FLY_COL + 4, STATUS_ROW, s, FLY_BAR_COLOUR);
}

// level in the bottom row: "L 1-a", "L 1-b", "L 1-c"
static void drawLevel()
{
    char s[6] = "L 1-a";
    s[4] = (char)('a' + level);
    vicChip.printAt(LEVEL_COL, STATUS_ROW, s, STATUS_COLOUR);
}

// once per frame in the game: refills the bar, one block per FLY_CHARGE_FRAMES
static void flyChargeTick()
{
    if (flyCharge >= FLY_BLOCKS) return;
    if (++flyChargeFrames < FLY_CHARGE_FRAMES) return;
    flyChargeFrames = 0;
    flyCharge++;
    drawFlyBar(false);
}

static void drawScore()
{
    char s[20];
    int n = snprintf(s, sizeof(s), "SCORE %lu", (unsigned long)score);
    vicChip.printAt((uint8_t)(COLS - n), STATUS_ROW, s, STATUS_COLOUR);
}

// ==================================================================== Flyer

static void birdHide(Bird &b, uint16_t wait)
{
    spritesOn((uint8_t)(1 << b.slot), false);
    b.state = B_WAIT; b.wait = wait;
}

static void birdPicture(Bird &b, int8_t s)
{
    if (s != b.shown) { vicChip.loadSprite(b.slot, b.pics[s]); b.shown = s; }
}

// RAMio's sprite touches the bird's sprite (the collision register only tells which sprites touched
// something, so the positions decide which bird he caught)
static bool manTouches(const Bird &b)
{
    int top = manY() - ((sprK() * jumpY) >> 4);
    int dx = (manX + 12 * sprK()) - ((int)(b.x16 >> 4) + 12);
    return abs(dx) < 12 * sprK() + 12 && top < b.y + 21 && top + sprH() > b.y;
}

// once per frame, after the display window
static void birdTick(Bird &b, uint8_t mm)
{
    switch (b.state) {
    case B_WAIT:
        if (b.wait && --b.wait) return;
        if (b.slot == BLK_SPR4) {                 // the black Flyer: sprite 4 may be a block
            if (blkUses4()) { b.wait = 60; return; }  // 4 blocks on the screen: try again in 1 s
            vicChip.setSpriteClut(BLK_SPR4, 3);   // back to its own colours
        }
        b.state = B_FLY; b.t = 0;
        b.x16 = (int32_t)BIRD_X0 << 4;
        b.top = (int)random(BIRD_TOP_MIN, BIRD_TOP_MAX + 1);
        Serial.println(b.bonus ? F("a black Flyer comes") : F("a Flyer comes"));
        break;
    case B_FLY:
        // RAMio in the air touching the bird (sprite-sprite collision of the last frame): a hit
        if ((mm & 0x01) && (mm & (1 << b.slot)) && jumping && manTouches(b)) {
            score += b.points; drawScore(); sfx(SND_POINTS, VO_GAIN);
            if (b.bonus) {
                health = (int16_t)(health + b.bonus > HEALTH_MAX ? HEALTH_MAX : health + b.bonus);
                drawHealth();
            }
            Serial.print(b.bonus ? F("black Flyer caught! score ") : F("hit! score ")); Serial.print(score);
            Serial.print(F(", health ")); Serial.println(health);
            b.state = B_FEATHERS; b.t = 0; b.featherY16 = (int16_t)(b.y << 4);
            birdPicture(b, SPR_FEATHERS);
            return;
        }
        b.t++;
        b.x16 -= b.slot == BIRD_BLACK ? b.vx * DIFF.blackPct / 100 : b.vx;   // black Flyer: faster per level
        if (b.x16 <= 0) { birdHide(b, waitFor(b.waitKind)); return; }
        break;
    case B_FEATHERS:                              // sink, blink, gone; no collision test
        b.t++;
        b.featherY16 += 6;
        if (b.t >= FEATHER_FRAMES) { birdHide(b, waitFor(b.waitKind)); return; }
        vicChip.setSpritePos(b.slot, (int)(b.x16 >> 4), b.featherY16 >> 4);
        spritesOn((uint8_t)(1 << b.slot), b.t < FEATHER_FRAMES - FEATHER_BLINK || (b.t & 4));
        return;
    }
    b.y = 51 + b.top + bob[(b.t >> 1) & 31];
    birdPicture(b, (b.t / BIRD_WING_FRAMES) & 1 ? SPR_BIRD2 : SPR_BIRD1);
    vicChip.setSpritePos(b.slot, (int)(b.x16 >> 4), b.y);
    spritesOn((uint8_t)(1 << b.slot), true);
}

// ==================================================================== Missile

static void missileHide(uint16_t wait)
{
    spritesOn(1 << MISSILE, false);
    missileState = E_WAIT; missileWait = wait; boomOnGround = false; missileH16 = 0;
}

// pictures in slot 2: 0-3 Missile, 4-6 explosion 1 / 2, flat turtle, 8-11 Missile mirrored,
// 12-13 defense 1 / 2, 14-15 defense mirrored, 16-19 Crawler (crawl 1 / 2, crouch, flat)
static void missilePicture(int8_t s)
{
    if (s == missileShown) return;
    if (s >= 16) {
        vicChip.loadSprite(MISSILE, crawler_data[s - 16]);
    } else if (s == 12 || s == 13) {
        vicChip.loadSprite(MISSILE, missile_def_data[s - 12]);
    } else if (s >= 8) {                          // mirrored: bytes reversed per line, nibbles swapped
        const uint8_t *src = s >= 14 ? missile_def_data[s - 14] : missile_data[s - 8];
        for (uint8_t y = 0; y < 21; y++)
            for (uint8_t i = 0; i < 12; i++) {
                uint8_t b = src[y * 12 + 11 - i];
                missileMirror[y * 12 + i] = (uint8_t)((b << 4) | (b >> 4));
            }
        vicChip.loadSprite(MISSILE, missileMirror);
    } else {
        vicChip.loadSprite(MISSILE, s < 4 ? missile_data[s] : fx_data[s - 4]);
    }
    missileShown = s;
}

// Missile against a block structure (on the ground: every column has a block on the ground).
// Returns true when its body (X + 2 .. X + 21) overlaps the structure.
static bool missileInBlocks()
{
    if (!blkOn) return false;
    int x = (int)(missileX16 >> 4);
    return x + 22 > blkX && x + 2 < blkRight();
}

static void endGame();

// a hit: health down; he drops to the ground and sits for a moment (dir: knock-back, 0 = none)
static void manHit(int8_t cost, int8_t dir)
{
    health -= cost;
    if (health < 0) health = 0;
    drawHealth();
    jumping = false; flying = false; jumpY = floorY(); jumpV = 0;   // on the ground or the block under him
    stun = STUN_FRAMES; guard = HIT_GUARD;
    knockDir = dir; knock = dir ? KNOCK_FRAMES : 0;
    if (health > 0) sfx(SND_HIT_HARD, VO_HURT);   // at 0 endGame plays "end of health"
    Serial.print(F("hit! health ")); Serial.println(health);
}

// ==================================================================== Crawler (in the enemy slot)

static void crawlerStart()
{
    missileState = E_CRAWLER; missileShown = -1;
    vicChip.setSpriteClut(MISSILE, 1);               // Crawler: CLUT1 (Missile: CLUT3)
    missileX16 = (int32_t)MISSILE_X0 << 4;
    gState = G_WALK; gLeft = (uint16_t)random(CRAWLER_WALK_LO, CRAWLER_WALK_HI + 1);
    gY16 = 0; gVy = 0; gVx = 0; gDir = -1; gBounce = 0;
    missileT = 0;
}

// keeps the Crawler out of blocks higher than its feet; returns the highest top it touched
// (0: none). Its body is X + 4 .. X + 20.
static int crawlerPush()
{
    int hit = 0;
    for (uint8_t i = 0; i < blkN(); i++) {
        int h = bTop(i);
        if (gY16 >= h * 16) continue;             // level with the top or above it
        int cl = bL(i), cr = cl + bW(i);
        int x = (int)(missileX16 >> 4);
        if (x + 20 > cl && x + 4 < cr) {
            if (x + 12 > (cl + cr) / 2) missileX16 = (int32_t)(cr - 4) << 4;   // it comes from the right
            else                          missileX16 = (int32_t)(cl - 20) << 4;
            if (h > hit) hit = h;
        }
    }
    return hit;
}

// Landing on an enemy, from the positions only (the collision register is one frame late, and by
// then his feet are already deep in the enemy or on the ground): his feet (bottom line) went down
// past the enemy's first line in this frame, and his middle is within STOMP_DX of the enemy's middle.
static bool landsOn(int eTop, int eMid)
{
    int bot = manBot();
    int dx = (manX + 12 * sprK()) - eMid;
    return bot > manBotPrev && manBotPrev <= eTop + 2 && bot >= eTop - 1 && abs(dx) <= STOMP_DX;
}

// once per frame (from missileTick while the slot holds a Crawler)
static void crawlerTick(uint8_t mm)
{
    int x = (int)(missileX16 >> 4);
    int pic = crawler_top[SPR_CRAWLER1];
    int gTop = 51 + GROUND_Y + 1 - 21 - (gY16 >> 4) + pic;      // its first line on the screen
    // in the air (jumping or falling) it cannot be flattened; when RAMio is in the air too and they
    // touch, both bounce off (reverse direction), no health lost. RAMio on the ground: a normal hit.
    if (gBounce) gBounce--;
    if (gState != G_FLAT && gState != G_AIR && landsOn(gTop, x + 12)) {
        score += CRAWLER_POINTS; drawScore(); sfx(SND_POINTS, VO_GAIN);
        jumping = true; jumpV = JUMP_V0 / 2; flying = false;   // landed on it: flattened, he bounces up
        gState = G_FLAT; missileT = 0;
        Serial.print(F("Crawler flattened! score ")); Serial.println(score);
    } else if (gState != G_FLAT && (mm & 0x05) == 0x05) {
        int mTop = manY() - ((sprK() * jumpY) >> 4);
        int mBot = mTop + sprH() - 1;
        int dx = (manX + 12 * sprK()) - (x + 12);
        if (abs(dx) < 12 * sprK() + 8 && mBot >= gTop && mTop <= gTop + 21 - pic) {
            if (gState == G_AIR && jumping) {     // both in the air: bounce off each other
                if (!gBounce) {
                    int8_t away = dx < 0 ? 1 : -1;    // the Crawler away from RAMio, RAMio the other way
                    gDir = away; gVx = CRAWLER_JUMP_VX;
                    knockDir = (int8_t)-away; knock = KNOCK_FRAMES;
                    gBounce = CRAWLER_BOUNCE_FRAMES;
                    Serial.println(F("RAMio and the Crawler bounce off"));
                }
            } else if (!guard) {
                manHit(CRAWLER_COST, dx < 0 ? -1 : 1);
                if (health == 0) { endGame(); return; }
            }
        }
    }
    int floor16 = blkTopAt(x + 4, x + 20) * 16;   // ground or the block under it
    int8_t s = 16 + SPR_CRAWLER1;
    switch (gState) {
    case G_WALK: {
        missileT++;
        missileX16 += gDir * CRAWLER_VX - 16 * groundD;
        int h = crawlerPush();
        floor16 = blkTopAt((int)(missileX16 >> 4) + 4, (int)(missileX16 >> 4) + 20) * 16;
        if (gY16 > floor16) { gState = G_AIR; gVy = 0; gVx = 0; break; }   // walked off a block: falls
        if (gDir > 0 && (missileX16 >> 4) >= MISSILE_X0 - 24) gDir = -1;   // the right edge: turns again
        if (h && h - (gY16 >> 4) <= CRAWLER_REACH) {   // a block it can reach: jumps onto it
            gState = G_CROUCH; missileT = 0; gForward = true;
        } else if (h) {                           // too high: turns and crawls the other way
            gDir = (int8_t)-gDir;
            missileX16 += 16 * gDir;                 // one pixel off the block
        } else if (gLeft && !--gLeft) {           // now and then: turn to RAMio, a short stop, or a jump
            long r = random(0, 100) < DIFF.crawlerJumpPct ? 3 + random(0, 2) : random(0, 5);   // jumps sooner per level
            int toMan = (manX + 12 * sprK()) < (int)(missileX16 >> 4) + 12 ? -1 : 1;
            if (r <= 1) {                         // faces RAMio and crawls on: back and forth after him
                gDir = (int8_t)toMan; gLeft = (uint16_t)random(CRAWLER_WALK_LO, CRAWLER_WALK_HI + 1);
            } else if (r == 2) { gState = G_STOP; gLeft = (uint16_t)random(15, 46); }
            else { gDir = (int8_t)toMan; gState = G_CROUCH; missileT = 0; gForward = r == 4; }   // jumps at him
        }
        s = 16 + (((missileT / CRAWLER_CRAWL_FRAMES) & 1) ? SPR_CRAWLER2 : SPR_CRAWLER1);
        break;
    }
    case G_STOP:
        missileX16 -= 16 * groundD;
        if (!--gLeft) { gState = G_WALK; gLeft = (uint16_t)random(CRAWLER_WALK_LO, CRAWLER_WALK_HI + 1); }
        break;
    case G_CROUCH:
        missileX16 -= 16 * groundD;
        s = 16 + SPR_CRAWLER_CROUCH;
        if (++missileT >= CRAWLER_CROUCH_FRAMES) {
            gState = G_AIR; gVy = JUMP_V0; gVx = gForward ? CRAWLER_JUMP_VX : 0;
        }
        break;
    case G_AIR:
        missileX16 += gDir * gVx - 16 * groundD;
        gY16 += gVy; gVy -= GRAVITY;
        crawlerPush();
        floor16 = blkTopAt((int)(missileX16 >> 4) + 4, (int)(missileX16 >> 4) + 20) * 16;
        if (gVy <= 0 && gY16 <= floor16) {        // lands on the ground or a block
            gY16 = floor16; gState = G_WALK; gLeft = (uint16_t)random(CRAWLER_WALK_LO, CRAWLER_WALK_HI + 1); missileT = 0;
            if (random(0, 100) < DIFF.crawlerJumpPct) {    // L 1-b / 1-c: it keeps on jumping (at RAMio)
                gDir = (manX + 12 * sprK()) < (int)(missileX16 >> 4) + 12 ? -1 : 1;
                gState = G_CROUCH; gForward = random(0, 2);
            }
        }
        s = 16 + SPR_CRAWLER2;
        break;
    case G_FLAT:                                  // flattened on its floor, moves with it, blinks, gone
        missileX16 -= 16 * groundD;
        if (++missileT >= FLAT_FRAMES) { missileHide(waitFor(W_MISSILE)); return; }
        missilePicture(16 + SPR_CRAWLER_FLAT);
        vicChip.setSpritePos(MISSILE, (int)(missileX16 >> 4), 51 + GROUND_Y + 1 - 21 - (gY16 >> 4));
        spritesOn(1 << MISSILE, missileT < FLAT_FRAMES - FLAT_BLINK || (missileT & 4));
        return;
    }
    if (missileX16 <= 0) { missileHide(waitFor(W_MISSILE)); return; }
    missilePicture(s);
    vicChip.setSpritePos(MISSILE, (int)(missileX16 >> 4), 51 + GROUND_Y + 1 - 21 - (gY16 >> 4));
    spritesOn(1 << MISSILE, true);
}

// once per frame, after the display window
static void missileTick(uint8_t mm)
{
    if (missileState == E_CRAWLER) { crawlerTick(mm); return; }
    bool alive = missileState == E_WALK || missileState == E_CHANGE || missileState == E_BULLET;
    // touches RAMio (the distance check tells it apart from both touching the plant)
    int dMan = (manX + 12 * sprK()) - ((int)(missileX16 >> 4) + 12);
    int missileTop = 51 + GROUND_Y + 1 - 21 + (missileShown >= 12 && missileShown <= 15 ? missile_def_top[missileShown & 1]
                                            : missile_top[missileShown >= 0 ? (missileShown & 3) : 0]) - (missileH16 >> 4);
    bool bullet = missileState == E_BULLET;
    bool def = missileState == E_WALK && missileDef;    // spiky shell: cannot be flattened, touching it hurts
    if (alive && !def && sprK() * (jumpY >> 4) >= STOMP_MIN && landsOn(missileTop, (int)(missileX16 >> 4) + 12)) {
        score += bullet ? STOMP_BULLET : STOMP_TURTLE; drawScore(); sfx(SND_POINTS, VO_GAIN);
        jumping = true; jumpV = JUMP_V0 / 2; flying = false;   // landed on top: defeated, he bounces up
        missileState = bullet ? E_BOOM : E_FLAT; missileT = 0;   // bullet explodes, turtle lies flat
        Serial.print(F("Missile defeated! score ")); Serial.println(score);
    } else if (alive && (mm & 0x05) == 0x05 && abs(dMan) < 12 * sprK() + 12) {
        if (!guard && bullet) {
            manHit(BULLET_COST, 0);               // the bullet explodes on him: he is not seen
            stun = BOOM_FRAMES + STUN_FRAMES;     // during the explosion, then he sits
            hideMan = BOOM_FRAMES;
            missileState = E_BOOM; missileT = 0; boomOnMan = true;
        } else if (!guard) {
            // knocked back to the side he came from (his middle against the turtle's middle)
            manHit(TURTLE_COST, (manX + 12 * sprK() < (int)(missileX16 >> 4) + 12) ? -1 : 1);
        }
        if (health == 0) { endGame(); return; }
    }
    switch (missileState) {
    case E_WAIT:
        if (missileWait && --missileWait) return;
        if (levelEnd || finishSeen) return;       // end of the sub-level or the finish: no new enemy
        if (blkOn && blkRight() > MISSILE_X0 - 48) return;   // blocks at the right edge: not on them, a bit later
        missileH16 = 0;                              // a new enemy starts on the ground
        if (random(0, 2)) { crawlerStart(); Serial.println(F("a Crawler comes")); return; }   // or a Crawler
        vicChip.setSpriteClut(MISSILE, 3); missileShown = -1;   // Missile: CLUT3
        missileState = E_WALK; missileT = 0; missileDir = -1;
        missileDef = random(0, 100) < DIFF.missileDefPct;   // starts in either phase, part of its length
        missileDefT = (uint16_t)random(1, missileDefFrames(missileDef) + 1);
        missileX16 = (int32_t)MISSILE_X0 << 4;
        missileChangeX = MISSILE_X0 - (int)random(320 / 5, 320 / 2 + 1);   // 20%..50% of the screen, from the right
        Serial.println(F("a Missile comes"));
        break;
    case E_WALK:
        missileT++;
        missileX16 += missileDir * MISSILE_WALK_VX - 16 * groundD;   // on the ground: own step + the scroll
        if (missileInBlocks()) {                     // a block: it turns and walks the other way
            int x = (int)(missileX16 >> 4);
            if (x + 12 > (blkX + blkRight()) / 2) { missileX16 = (int32_t)(blkRight() - 2) << 4; missileDir = 1; }
            else                                  { missileX16 = (int32_t)(blkX - 22) << 4;      missileDir = -1; }
        }
        if (missileDir > 0 && (missileX16 >> 4) >= MISSILE_X0 - 24) missileDir = -1;   // the right edge: turns again
        if (!--missileDefT) {                        // defense on / off, it keeps walking
            missileDef = !missileDef;
            missileDefT = missileDefFrames(missileDef);
            Serial.println(missileDef ? F("Missile: defense") : F("Missile: defense over"));
        }
        if (missileDir < 0 && (missileX16 >> 4) <= missileChangeX) {
            missileState = E_CHANGE; missileT = 0; missileDef = false;
            missileHop = (uint8_t)random(0, MISSILE_HOP_MAX + 1); missileH16 = 0;
        }
        break;
    case E_CHANGE: {                              // change picture on the ground (moves with the scroll),
        missileX16 -= 16 * groundD;                  // then a hop up (slowing down) before it becomes the bullet
        missileT++;
        int k = (int)missileT - MISSILE_CHANGE_FRAMES;
        if (k > 0 && missileHop)
            missileH16 = (int16_t)((int32_t)missileHop * 16 * k * (2 * MISSILE_HOP_FRAMES - k) / (MISSILE_HOP_FRAMES * MISSILE_HOP_FRAMES));
        if (k >= (missileHop ? MISSILE_HOP_FRAMES : 0)) { missileH16 = (int16_t)missileHop << 4; missileState = E_BULLET; missileT = 0; }
        break;
    }
    case E_BULLET: {
        missileX16 -= BULLET_VX;
        int x = (int)(missileX16 >> 4);
        if (missileInBlocks() && x + 12 > blkX && blkTopAt(x + 2, x + 22) > (missileH16 >> 4)) {
            // a block reaches up to the bullet: it explodes there, the block stays (a lower block: it flies over)
            missileState = E_BOOM; missileT = 0; boomOnMan = false; boomOnGround = true;
            missilePicture(4 + SPR_BOOM1);
            vicChip.setSpritePos(MISSILE, x, 51 + GROUND_Y + 1 - 21 - (missileH16 >> 4));
            Serial.println(F("the bullet hits a block"));
            return;
        }
        break;
    }
    case E_GONE:                                  // blinks where it was, no collision test
        if (++missileT >= MISSILE_GONE_FRAMES) { missileHide(waitFor(W_MISSILE)); return; }
        spritesOn(1 << MISSILE, missileT & 4);
        return;
    case E_BOOM:                                  // explosion, no collision test
        if (++missileT >= BOOM_FRAMES) { boomOnMan = false; missileHide(waitFor(W_MISSILE)); return; }
        missilePicture(missileT < BOOM1_FRAMES ? 4 + SPR_BOOM1 : 4 + SPR_BOOM2);
        if (boomOnMan)                            // on RAMio's place (centred on him, also expanded)
            vicChip.setSpritePos(MISSILE, manX + 12 * (sprK() - 1), manY() + 11 * (sprK() - 1));
        else if (boomOnGround) {                  // on the plant's place or at a block (at the bullet's height),
            missileX16 -= 16 * groundD;              // moves with the ground
            vicChip.setSpritePos(MISSILE, (int)(missileX16 >> 4), 51 + GROUND_Y + 1 - 21 - (missileH16 >> 4));
        }
        return;
    case E_FLAT:                                  // smashed flat on the ground (moves with it), no collision test
        missileX16 -= 16 * groundD;
        if (++missileT >= FLAT_FRAMES || missileX16 <= 0) { missileHide(waitFor(W_MISSILE)); return; }
        missilePicture(4 + SPR_FLAT);
        vicChip.setSpritePos(MISSILE, (int)(missileX16 >> 4), 51 + GROUND_Y + 1 - 21);
        spritesOn(1 << MISSILE, missileT < FLAT_FRAMES - FLAT_BLINK || (missileT & 4));
        return;
    }
    if (missileX16 <= 0) { missileHide(waitFor(W_MISSILE)); return; }
    missilePicture(missileState == E_WALK && missileDef ? ((missileDir > 0 ? 14 : 12) + ((missileT / MISSILE_WALK_FRAMES) & 1 ? SPR_MISSILE_DEF2 : SPR_MISSILE_DEF1))
              : missileState == E_WALK ? ((missileDir > 0 ? 8 : 0) + ((missileT / MISSILE_WALK_FRAMES) & 1 ? SPR_MISSILE_WALK2 : SPR_MISSILE_WALK1))
              : missileState == E_CHANGE ? SPR_MISSILE_CHANGE : SPR_MISSILE_BULLET);
    vicChip.setSpritePos(MISSILE, (int)(missileX16 >> 4), 51 + GROUND_Y + 1 - 21 - (missileH16 >> 4));   // ground or hop height
    spritesOn(1 << MISSILE, true);
}

// ---- rocket sound (user 2026-12-21): while the bullet flies, noise on SID voice 3 over SPI, from high
// to low pitch over its flight (by position: high where it starts, low at the left edge), a little
// flutter on top. Voice 3 is shared with the points / level reached SIDLoops: with the voice lock an
// effect there has priority, and the rocket writes all 7 voice registers every frame, so it comes
// back after the effect. When the bullet ends (explodes, flattened, gone, game over, win): gate off,
// the noise fades out with the release.
const uint8_t RKT_V = VO_GAIN - 1;                // SID voice index 2 (voice 3), registers 14-20
const uint8_t RKT_HI = 0x30, RKT_LO = 0x03;       // noise FREQ high byte at the start / at the end
const uint8_t RKT_AD = 0x00, RKT_SR = 0xA9;       // fast attack, sustain 10/15, release 9 (about 0.75 s)
static bool    rocket = false;
static int16_t rocketX0 = 1;                      // bullet X where the sound started

static void rocketWrite(uint8_t hi, uint8_t lo, uint8_t ctrl)
{
    uint8_t r[7] = { lo, hi, 0, 0, ctrl, RKT_AD, RKT_SR };   // FREQ lo / hi, PW, CONTROL, AD, SR
    sndChip.writeRegs(7 * RKT_V, r, 7);
}

// once per video frame, after the game step
static void rocketFrame()
{
    bool want = sndOk && !music && !gameOver && !levelWon && !titleScreen && !helpScreen
                && missileState == E_BULLET;
    int x = (int)(missileX16 >> 4);
    if (want) {
        if (!rocket) { rocket = true; rocketX0 = (int16_t)(x > 1 ? x : 1); }
        int xc = x < 0 ? 0 : (x > rocketX0 ? rocketX0 : x);
        uint8_t hi = (uint8_t)(RKT_LO + (int32_t)(RKT_HI - RKT_LO) * xc / rocketX0);
        rocketWrite(hi, (uint8_t)random(0, 256), sid::NOISE | sid::GATE);
    } else if (rocket) {
        rocket = false;
        if (sndOk && !music) sndChip.control(RKT_V, sid::NOISE);   // gate off: release
    }
}

// ==================================================================== plant

static void plantHide(uint16_t wait)
{
    spritesOn(1 << PLANT, false);
    plantState = P_WAIT; plantWait = wait; plantWarn = 0;
}

static uint16_t plantLungeTime() { return (uint16_t)random(PLANT_LUNGE_LO, PLANT_LUNGE_HI + 1); }

// may the plant stand at X nx: on screen, not past its entry X, every column on the same floor
static bool plantLungeOk(int nx)
{
    if (nx <= 0 || nx > PLANT_X0) return false;
    for (int c = nx; c < nx + 24; c++)
        if (blkTopAt(c, c + 1) != plantBase) return false;
    return true;
}

static void plantPicture(int8_t s)
{
    if (s != plantShown) { vicChip.loadSprite(PLANT, plant_data[s]); plantShown = s; }
}

// once per frame, after Missile
static void plantTick(uint8_t mm)
{
    if (plantState == P_WAIT) {
        if (plantWait && --plantWait) return;
        if (levelEnd || finishSeen) return;       // end of the sub-level or the finish: no new plant
        plantState = P_EAT; plantT = 0;
        plantLungeWait = plantLungeTime(); plantWarn = 0;
        plantX16 = (int32_t)PLANT_X0 << 4; plantBase = 0;
        if (blkOn && blkRight() > PLANT_X0 - 64) {    // blocks at the right edge: on top of the right end
            int r = blkRight();
            plantX16 = (int32_t)(r - BLK_W) << 4;
            plantBase = blkTopAt(r - BLK_W, r);
            if (plantBase >= BLK_MAX_H) {         // 3 blocks high: RAMio cannot reach it there,
                plantHide(waitFor(W_PLANT));      // the plant comes later
                return;
            }
        }
        Serial.println(plantBase ? F("a plant comes, on the blocks") : F("a plant comes"));
    }
    plantX16 -= 16 * groundD;                     // on the ground (or a block): moves with the scroll only
    if (plantX16 <= 0) { plantHide(waitFor(W_PLANT)); return; }
    int pc = (int)(plantX16 >> 4) + 12;           // middle of the plant
    plantT++;
    if (plantState == P_EAT) {
        // Missile against the plant (sprites 2 and 3, close together)
        bool missileAlive = missileState == E_WALK || missileState == E_CHANGE || missileState == E_BULLET;
        if (missileAlive && plantBase == 0 && (mm & 0x0C) == 0x0C && abs((int)(missileX16 >> 4) + 12 - pc) < 20) {
            if (missileState == E_BULLET) {          // bullet and plant gone, explosion on the plant's place
                missileState = E_BOOM; missileT = 0; boomOnMan = false; boomOnGround = true;
                missileX16 = plantX16;
                missilePicture(4 + SPR_BOOM1);
                vicChip.setSpritePos(MISSILE, (int)(missileX16 >> 4), 51 + GROUND_Y + 1 - 21);
                plantHide(waitFor(W_PLANT));
                Serial.println(F("the bullet hits the plant"));
                return;
            } else {                              // the turtle eats the plant: it vanishes, Missile walks on
                plantHide(waitFor(W_PLANT));
                Serial.println(F("Missile eats the plant"));
                return;
            }
        }
        // RAMio against the plant: touching or landing on it costs 20%, knocked back to his side
        int dMan = manX + 12 * sprK() - pc;
        if (plantState == P_EAT && !guard && (mm & 0x09) == 0x09 && abs(dMan) < 12 * sprK() + 12) {
            manHit(PLANT_COST, dMan < 0 ? -1 : 1);
            if (health == 0) { endGame(); return; }
        }
        // lunge toward RAMio: bite picture first, then one jump of a sprite width
        if (plantWarn) {
            if (!--plantWarn) {
                int nx = (int)(plantX16 >> 4) + plantLungeDir * PLANT_LUNGE_PX;
                if (plantLungeOk(nx)) {
                    plantX16 += (int32_t)plantLungeDir * PLANT_LUNGE_PX * 16;
                    Serial.println(plantLungeDir < 0 ? F("the plant lunges left") : F("the plant lunges right"));
                }
                plantT = 0; plantLungeWait = plantLungeTime();
            }
        } else if (!--plantLungeWait) {
            int8_t dir = dMan < 0 ? -1 : 1;
            if (plantLungeOk((int)(plantX16 >> 4) + dir * PLANT_LUNGE_PX)) { plantLungeDir = dir; plantWarn = PLANT_WARN_FRAMES; }
            else plantLungeWait = plantLungeTime();   // no room (block edge or screen edge): next time
        }
    }
    if (plantState == P_TRASHED) {
        if (plantT >= TRASH_FRAMES) { plantHide(waitFor(W_PLANT)); return; }
        plantPicture(SPR_PLANT_TRASHED);
    } else if (plantWarn) {
        plantPicture(plantLungeDir < 0 ? SPR_PLANT_BITE_LEFT : SPR_PLANT_BITE_RIGHT);
    } else {
        plantPicture((plantT / PLANT_EAT_FRAMES) & 1 ? SPR_PLANT2 : SPR_PLANT1);
    }
    vicChip.setSpritePos(PLANT, (int)(plantX16 >> 4), 51 + GROUND_Y + 1 - 21 - plantBase);   // ground or block
    spritesOn(1 << PLANT, plantState == P_EAT || plantT < TRASH_FRAMES - TRASH_BLINK || (plantT & 4));
}

// overlay screens (start screen and game over): a graphic (title.h / gameover.h, CLUT0 colours,
// 0 = transparent) goes into the stopped background bitmap, centred, its lowest line OVL_BOTTOM,
// 16 lines above the 2x RAMio (sprite expansion) in the middle of the screen on the ground. Each
// bitmap line is built from the level's picture (lvBm in the MKR flash) with the graphic's pixels
// on top, at the bitmap columns the screen shows now (OFFSETX: screen column 0 = bitmap column
// OFFSETX, wraps at 320), and written in one go. restart() loads the world again (graphic gone,
// expansion off). PRESS A KEY: white on black in text row 22 (lines 176-183), in the ground.
const int OVL_BOTTOM = GROUND_Y + 1 - 42 - 1 - 16;   // graphic's lowest line: 16 above the 2x RAMio
const uint8_t OVL_TEXT_ROW = 22;
const uint8_t PRESS_COLOUR = (TEXT_BLACK << 4) | WHITE;   // white text on black cells
static void drawOverlay(const uint8_t *bm, int w, int h, int bpr, int bottom, bool black = false)
{
    uint16_t off = vicChip.offsetX();
    int top = bottom - h + 1;                     // bottom: the graphic's lowest line (OVL_BOTTOM)
    int x0 = (320 - w) / 2;
    static uint8_t row[160];
    for (int y = 0; y < h; y++) {
        int sy = top + y;
        if (sy < 0) continue;
        if (black) memset(row, 0, 160);           // start-up screen: on black (value 0)
        else memcpy(row, lvBm[level] + sy * 160, 160);   // the background of the current level
        const uint8_t *p = bm + y * bpr;
        for (int x = 0; x < w; x++) {
            uint8_t v = (x & 1) ? (p[x >> 1] & 0x0F) : (p[x >> 1] >> 4);
            if (!v) continue;                     // transparent: the background stays
            int bx = (x0 + x + off) % 320;
            uint8_t &b = row[bx >> 1];
            b = (bx & 1) ? (uint8_t)((b & 0xF0) | v) : (uint8_t)((b & 0x0F) | (v << 4));
        }
        vicChip.writeMem(BITMAP + sy * 160, row, 160);
    }
}

// ---- large RAMio pictures (big_ramio.h, mkr1000/scripts/mkspr_big.py, user 2026-12-22): one picture is a
// block of 6 sprites in slots 0-5, placed seamlessly (JUMP1 / JUMP2: 2 wide x 3 high = 48 x 63,
// SIT: 3 wide x 2 high = 72 x 42), colours in CLUT3 (big_clut, one table for all three). They are
// used on the start-up screen (JUMP1), the game over screen (SIT) and the LEVEL 1 screen (JUMP2), as
// the only sprites on the screen. Every way out of these screens goes through loadWorld, which sets
// the CLUTs and the sprite slots back for the game.
static int8_t bigShown = -1;                      // picture in slots 0-5 (-1: none)
static int bigW(uint8_t p) { return 24 * big_cols[p]; }
static int bigH(uint8_t p) { return 21 * (6 / big_cols[p]); }
static int bigX(uint8_t p) { return 24 + (320 - bigW(p)) / 2; }            // centred in the window
static int bigY(uint8_t p, int feet) { return 51 + feet + 1 - bigH(p); }  // lowest line on picture line feet

static void bigBegin(uint8_t p)
{
    spritesOn(0xFF, false);                       // nothing else on the screen
    vicChip.setSpriteExpand(0, 0);
    vicChip.setSpriteRelative(0x00);
    vicChip.loadPalette(3, big_clut);
    for (uint8_t i = 0; i < 6; i++) {
        vicChip.setSpriteClut(i, 3);
        vicChip.loadSprite(i, big_data[p][i]);
    }
    bigShown = p;
    shown = -1;                                   // slot 0 no longer holds a small RAMio picture
}

// x, y: screen position (sprite coordinates) of the top left corner of the block
static void bigPos(int x, int y)
{
    uint8_t c = big_cols[bigShown];
    for (uint8_t i = 0; i < 6; i++) vicChip.setSpritePos(i, x + 24 * (i % c), y + 21 * (i / c));
    spritesOn(0x3F, true);
}

// game over screen (user 2026-12-22): the GAME OVER graphic GO_RAISE lines higher than before, the
// large sitting RAMio (SIT) below it on the ground, shaking a little: 1 pixel wide, switching every
// GO_SHAKE_FRAMES frames.
const int GO_RAISE = 12;
static uint16_t overT = 0;                        // frames since game over
static const int GO_SIT_DOWN = 6;                 // sitting block slightly into the ground band
static const uint8_t GO_SHAKE_FRAMES = 2;
static void overTick()
{
    overT++;
    bigPos(bigX(BIG_SIT) + (overT / GO_SHAKE_FRAMES) % 2, bigY(BIG_SIT, GROUND_Y) + GO_SIT_DOWN);
}

static void endGame()
{
    gameOver = true; overMs = millis();
    sfx(SND_END_OF_HEALTH, VO_HURT);              // then the game over sound (soundFrame)
    gameOverDue = sndOk; gameOverWait = 2;
    for (Bird &b : birds) birdHide(b, waitTab[b.waitKind].lo);
    missileHide(waitTab[W_MISSILE].lo);                 // also an explosion: slot 2 is needed for the picture
    boomOnMan = false; boomOnGround = false;
    plantHide(waitTab[W_PLANT].lo);
    blockHide(waitTab[W_BLOCKS].lo);
    vicChip.setAutoScrollX(0);                    // the picture stops (scrollSpeed kept for the next game)
    drawOverlay(go_bm, GO_W, GO_H, GO_BPR, OVL_BOTTOM - GO_RAISE);   // GAME OVER, in the bitmap
    hideMan = 0;
    vicChip.waitVBlank();
    bigBegin(BIG_SIT);                            // the large sitting RAMio
    overT = 0; overTick();
    vicChip.printAt((COLS - 11) / 2, OVL_TEXT_ROW, "PRESS A KEY", PRESS_COLOUR);
    Serial.println(F("GAME OVER - press a key for the start screen, h for the help page"));
}

// start screen animation: the 2x RAMio stands on the ground (standing pose) and now and then makes
// a small jump (jump pose, facing left or right at random), staying below the graphic (16 lines
// gap): start speed 42/16 line per frame, gravity 4/16: about 14 lines high, 21 frames in the air.
const int TITLE_JUMP_V0 = 42, TITLE_GRAVITY = 4;
static int     tY16 = 0, tV = 0;                  // height above the ground (1/16 line), speed
static uint16_t tWait = 0;                        // frames standing before the next jump
static bool    tRight = true;                     // facing right

static void titlePose(int8_t s)
{
    if (s != shown) { vicChip.loadSprite(0, spr_data[s]); shown = s; }
    vicChip.setSpritePos(0, GO_MAN_X, GO_MAN_Y - (tY16 >> 4));
}

// once per frame while the start screen is shown
static void titleTick()
{
    if (tY16 == 0 && tV == 0) {                   // on the ground
        if (tWait && --tWait) { titlePose(tRight ? SPR_STAND_R : SPR_STAND_L); return; }
        tRight = random(0, 2);                    // a jump, facing left or right
        tV = TITLE_JUMP_V0;
    }
    tY16 += tV; tV -= TITLE_GRAVITY;
    if (tY16 <= 0) {                              // lands
        tY16 = 0; tV = 0; tWait = (uint16_t)random(30, 91);
        titlePose(tRight ? SPR_STAND_R : SPR_STAND_L);
        return;
    }
    titlePose(tRight ? SPR_JUMP_R : SPR_JUMP_L);
}

// start screen: the standard background (not scrolling) with the SUPER RAM-IO graphic, RAMio at 2x
// below it (standing, now and then a small jump: titleTick), PRESS A KEY. A key (not an arrow)
// starts the game.
static void showTitle()
{
    level = 0; levelEnd = false;                  // the start screen shows L 1-a
    loadWorld();                                  // background, CLUTs, text cleared, sprites off
    vicChip.setAutoScrollX(0);                    // standing still
    titleScreen = true; gameOver = false; overMs = millis(); helpScreen = false; splashScreen = false;
    levelWon = false; winShown = false; lcFrames = 0; finishDue = false; finishSeen = false;
    shown = -1; hideMan = 0;
    missileState = E_WAIT; plantState = P_WAIT; blkOn = false; finishOn = false;
    for (Bird &b : birds) b.state = B_WAIT;
    drawOverlay(title_bm, TITLE_W, TITLE_H, TITLE_BPR, OVL_BOTTOM);
    tY16 = 0; tV = 0; tWait = 60; tRight = true;  // standing; the first jump after 1 s
    titlePose(SPR_STAND_R);
    vicChip.setSpriteExpand(0x01, 0x01);          // RAMio at 2x
    spritesOn(0x01, true);
    vicChip.printAt((COLS - 11) / 2, OVL_TEXT_ROW, "PRESS A KEY", PRESS_COLOUR);
    sfxStop(); musicOn(true);                     // start mode: the super ramio tune
    Serial.println(F("start screen - press a key to play, h for the help page"));
}

// start-up screen (user 2026-12-22), once after power-up: the game tune starts first; black, the SUPER
// RAM-IO graphic at the top, the large jumping RAMio (JUMP1) below it, moving from below the logo's
// left edge to below its right edge in SPLASH_MS (user 2026-12-22: 5 s, by the clock, not by frames),
// "RAMio Game for Arduino MKR" in light grey in the bottom row. After SPLASH_MS, or at any key, the
// start screen.
const uint32_t SPLASH_MS = 5000;
const uint32_t GAMEOVER_IDLE_MS = 120000UL;       // game-over screen without a key: after 2 min the start-up screen
const int SPLASH_LOGO_TOP = 10;                   // graphic: lines 10-85
const int SPLASH_FEET = 160;                      // the large RAMio: lines 98-160 (user: 20 px higher)
const uint8_t SPLASH_TEXT = (TEXT_BLACK << 4) | LIGHT_GREY;
const int SPLASH_X0 = 24 + (320 - TITLE_W) / 2;   // block's left edge = logo's left edge
const int SPLASH_DX = TITLE_W - 48;               // until block's right edge = logo's right edge

static void splashTick()
{
    uint32_t t = millis() - overMs;
    if (t > SPLASH_MS) t = SPLASH_MS;
    bigPos(SPLASH_X0 + (int)(t * SPLASH_DX / SPLASH_MS), bigY(BIG_JUMP1, SPLASH_FEET));
}

static void showSplash()
{
    sfxStop(); musicOn(true);                     // the game tune first (it goes on on the start screen)
    level = 0; levelEnd = false;
    loadWorld();                                  // registers, CLUTs, font, text cleared, sprites off
    vicChip.setAutoScrollX(0);
    vicChip.setDisplay(false);
    uint32_t pal[16];
    memcpy(pal, world_clut, sizeof(pal));
    pal[0] = 0x000000;                            // picture value 0: black
    vicChip.loadPalette(0, pal);
    for (uint16_t a = 0; a < 32000; a += 1000) {  // the bitmap black (value 0), the tune goes on
        vicChip.fillMem(BITMAP + a, 0x00, 1000);
        musicPoll();
    }
    drawOverlay(title_bm, TITLE_W, TITLE_H, TITLE_BPR, SPLASH_LOGO_TOP + TITLE_H - 1, true);
    vicChip.printAt((COLS - 26) / 2, ROWS - 1, "RAMio Game for Arduino MKR", SPLASH_TEXT);
    splashScreen = true; titleScreen = false; helpScreen = false; gameOver = false;
    overMs = millis();
    bigBegin(BIG_JUMP1);
    splashTick();
    vicChip.setDisplay(true);
    Serial.println(F("start-up screen - a key (or 5 s) for the start screen"));
}

// once per frame: 5% less per 0.2 s while he sits at the left edge
static void healthTick()
{
    if (gameOver) return;
    if (!atEdge) { sitFrames = 0; return; }
    if (++sitFrames < HEALTH_FRAMES) return;
    sitFrames = 0;
    health -= HEALTH_STEP;
    if (health < 0) health = 0;
    drawHealth();
    if (health == 0) endGame();
}

// room for a new block structure at the right edge: no Missile or plant on the ground there
static bool blockRoom()
{
    if (missileState != E_WAIT && (missileX16 >> 4) > BLK_X0 - 30) return false;
    if (plantState != P_WAIT && plantBase == 0 && (plantX16 >> 4) > BLK_X0 - 30) return false;
    return true;
}

// end of a sub-level: the next background (display off while it loads, 2-3 frames), the plant and
// Missile / Crawler removed, the Flyers fly on, RAMio 40 pixels from the left edge on the ground,
// new waits for blocks / enemies / plant. Health, score and the FLY bar carry over.
static void nextLevel()
{
    level++;
    levelEnd = false;
    vicChip.setDisplay(false);
    vicChip.loadPalette(0, lvClut[level]);        // the level's colours; the blocks follow
    uint32_t ms = loadLevelBitmap();
    vicChip.setDisplay(true);
    missileHide(1); boomOnMan = false; boomOnGround = false;   // a new enemy comes at once
    plantHide(waitFor(W_PLANT));
    blockHide(waitFor(W_BLOCKS));
    manX = minX() + 40;
    jumping = false; flying = false; jumpY = 0; jumpV = 0; knock = 0;
    drawLevel();
    score += LEVEL_POINTS; drawScore(); sfx(SND_POINTS, VO_GAIN);   // a new sub-level: 100 points
    lcFrames = 0; finishDue = false; finishSeen = false;   // the sub-level timer starts again
    Serial.print(F("level L 1-")); Serial.print((char)('a' + level));
    Serial.print(F(", background loaded in ")); Serial.print(ms); Serial.println(F(" ms"));
}

// RAMio stands on top of the finish: level 1 won. The scroll stops, the birds, Missile / Crawler
// and the plant vanish, the boxes stay; winTick takes over from manTick.
static void levelWin()
{
    levelWon = true; winShown = false; winT = 0;
    sfx(SND_LEVEL_REACHED, VO_GAIN);
    for (Bird &b : birds) birdHide(b, waitTab[b.waitKind].lo);
    missileHide(waitTab[W_MISSILE].lo); boomOnMan = false; boomOnGround = false;
    plantHide(waitTab[W_PLANT].lo);
    vicChip.setAutoScrollX(0);                    // the picture stops (scrollSpeed kept)
    hideMan = 0; stun = 0; knock = 0; flying = false; jumping = false;
    tY16 = 0; tV = 0; tWait = 1; tRight = manRight;
    Serial.print(F("LEVEL 1 won! score ")); Serial.println(score);
}

// once per frame after the win: RAMio jumps up and down on the boxes (jump pose in the air, facing
// left and right in turn, standing pose for a moment between the jumps); after WIN_JUMP_FRAMES the
// LEVEL 1 graphic and PRESS A KEY appear, and he keeps jumping until a key is pressed.
// Then (user 2026-12-22) the small RAMio and the boxes go: the LEVEL 1 graphic LV1_RAISE lines higher
// than before, and below it the large jumping RAMio (JUMP2) on the ground, making small jumps
// (about 10 lines) until a key is pressed.
const int LV1_RAISE = 12;
const int BIG_HOP_V0 = 36;                        // about 10 lines high (gravity 4/16)
static void winTick()
{
    winT++;
    if (winShown) {                               // the LEVEL 1 screen: the large RAMio hops
        if (tY16 == 0 && tV == 0 && !(tWait && --tWait)) tV = BIG_HOP_V0;
        if (tV || tY16) {
            tY16 += tV; tV -= TITLE_GRAVITY;
            if (tY16 <= 0) { tY16 = 0; tV = 0; tWait = 12; }   // lands, a short wait
        }
        bigPos(bigX(BIG_JUMP2), bigY(BIG_JUMP2, GROUND_Y) - (tY16 >> 4));
        return;
    }
    if (tY16 == 0 && tV == 0 && !(tWait && --tWait)) {   // on the boxes, the short wait is over: jump
        tRight = !tRight; tV = WIN_JUMP_V0;
    }
    if (tV || tY16) {
        tY16 += tV; tV -= TITLE_GRAVITY;
        if (tY16 <= 0) { tY16 = 0; tV = 0; tWait = 8; }   // lands on the boxes
    }
    int8_t s = tY16 > 0 ? (tRight ? SPR_JUMP_R : SPR_JUMP_L) : (tRight ? SPR_STAND_R : SPR_STAND_L);
    if (s != shown) { vicChip.loadSprite(0, spr_data[s]); shown = s; }
    vicChip.setSpritePos(0, manX, manY() - 2 * BLK_H - (tY16 >> 4));   // feet on the upper box
    spritesOn(0x01, true);
    if (winT >= WIN_JUMP_FRAMES) {
        blockHide(waitTab[W_BLOCKS].lo);          // the boxes go
        drawOverlay(lv1_bm, LV1_W, LV1_H, LV1_BPR, LV1_TOP - LV1_RAISE + LV1_H - 1);   // LEVEL 1
        vicChip.waitVBlank();
        bigBegin(BIG_JUMP2);                      // the small RAMio goes, the large one comes
        tY16 = 0; tV = 0; tWait = 20;
        bigPos(bigX(BIG_JUMP2), bigY(BIG_JUMP2, GROUND_Y));
        vicChip.printAt((COLS - 11) / 2, OVL_TEXT_ROW, "PRESS A KEY", PRESS_COLOUR);
        winShown = true; overMs = millis();
        Serial.println(F("LEVEL 1 - press a key to play on (the score is kept)"));
    }
}

// one video frame: the position the keys made, the jump arc
static void manTick()
{
    manBotPrev = manBot();                        // for landing on an enemy (landsOn)
    // move with the ground: the picture moved by the change of OFFSETX (wraps at 320)
    uint16_t off = vicChip.offsetX();
    int d = (int)off - (int)prevOff;
    if (d > 160) d -= 320;
    if (d < -160) d += 320;
    prevOff = off;
    manX -= d;                                    // offset counts up: the picture moves left
    groundD = d;                                  // for Missile on the ground
    if (!gameOver && scrollSpeed && lcFrames < 0xFFFFFF) {   // time played on this sub-level
        if (++lcFrames == LEVEL_MIN_FRAMES && level + 1 < LEVELS)
            Serial.println(F("30 s on this sub-level: the right edge now leads to the next one"));
    }
    if (level == LEVELS - 1 && !finishDue && !gameOver && lcFrames >= FINISH_FRAMES) {
        finishDue = true;                         // 30 s on L 1-c: the next structure is the finish
        if (!blkOn && blkWait > 60) blkWait = 60; // and it comes soon
        Serial.println(F("L 1-c played for 30 s: the finish comes next"));
    }
    if (!gameOver) blockTick(d, blockRoom() && !levelEnd);   // the blocks move with the ground too;
                                                  // none new at the end of the sub-level
    if (levelEnd && !blkOn && !gameOver) nextLevel();   // all blocks gone: the next background
    // at the left edge he stays; pushed there by the scroll (not jumping) he sits down
    bool pushed = (manX <= minX()) && d > 0;
    if (manX < minX()) manX = minX();
    if (manX > maxX()) manX = maxX();
    // after a hit: he sits (keys ignored), knocked back by the turtle, protected for a while
    int prevX = manX;
    if (knock) {
        knock--;
        manX += knockDir * KNOCK_V * sprK();
        if (manX < minX()) manX = minX();
        if (manX > maxX()) manX = maxX();
    }
    blockPushMan(prevX);                          // not into a block (also when squeezed at the edge)
    int fl = floorY();                            // ground, or the top of the block under him
    if (jumping) {
        jumpY += jumpV;
        jumpV -= flying ? FLY_GRAVITY : GRAVITY;
        if (jumpY > MAX_JUMP / sprK()) { jumpY = MAX_JUMP / sprK(); if (jumpV > 0) jumpV = 0; }   // stays on the screen
        if (flying && !flyPhase && ++flyCnt >= FLY_FRAMES) flyPhase = true;   // take-off, then fly 2
        if (jumpY <= fl && jumpV <= 0) {          // lands
            jumpY = fl; jumping = false; flying = false;
            if (!gameOver) sfx(SND_LANDING, VO_MOVE);
        }
    } else if (jumpY > fl) {
        jumping = true; flying = false; jumpV = 0;   // walked off a block: he falls
    } else {
        jumpY = fl;
    }
    if (finishOn && !gameOver && !jumping && jumpY == toJumpY(2 * BLK_H) && blkTopAt(manL(), manR()) == 2 * BLK_H) {
        levelWin();                               // he stands on top of the finish
        return;
    }
    if (stun) stun--;
    if (guard) guard--;
    if (hideMan) hideMan--;
    static bool sat = false;                      // d is 0 on frames without a scroll step (speed 3):
    if (d > 0) sat = pushed;                      // he keeps sitting until he is no longer pushed
    else if (d < 0 || manX > minX()) sat = false;
    atEdge = sat && !jumping;
    if (gameOver) atEdge = true;                  // he stays seated
    healthTick();
    if (!gameOver) flyChargeTick();
    if (idle < IDLE_FRAMES) idle++;
    bool walkPose = idle < IDLE_FRAMES;           // keys are coming in
    if (!walkPose) { keyCnt = 0; phase = 0; }
    showMan(walkPose);
    uint8_t mm = vicChip.readReg(R_MXMM);         // sprite-sprite collisions (cleared by the read)
    if (!gameOver) for (Bird &b : birds) birdTick(b, mm);
    if (!gameOver || missileState == E_BOOM) missileTick(mm);
    if (!gameOver) plantTick(mm);
}

// [ or ]: moves him at once, also in the air; the opposite key turns him; blocked at the edges
static void walkKey(bool right)
{
    if (stun) return;                             // sitting after a hit
    manRight = right;
    int prevX = manX;
    manX += right ? KEY_STEP : -KEY_STEP;
    if (manX < minX()) manX = minX();
    if (manX > maxX()) manX = maxX();
    if (blockPushMan(prevX) && !gameOver) {       // he stops at a block: small hit (not every repeat)
        if (frameNo - bumpFrame > BUMP_GAP_FRAMES) sfx(SND_SMALL_HIT, VO_MOVE);
        bumpFrame = frameNo;
    }
    if (!levelEnd && !gameOver && level + 1 < LEVELS && lcFrames >= LEVEL_MIN_FRAMES && manX >= maxX()) {
        levelEnd = true;                          // the right edge: the end of this sub-level
        Serial.println(F("right edge: no new obstacles or enemies, the next background follows"));
    }
    if (++keyCnt >= PHASE_KEYS) { keyCnt = 0; phase = (uint8_t)((phase + 1) % 3); }
    idle = 0;
}

// space: jump; a second space in the air makes him fly (once per jump)
static void jumpKey()
{
    if (stun) return;                             // sitting after a hit
    if (jumping) {
        if (flying) return;
        if (flyCharge < FLY_BLOCKS) return;       // the bar is not full yet: no double jump
        flyCharge = 0; flyChargeFrames = 0; drawFlyBar(false);
        flying = true; flyCnt = 0; flyPhase = false;
        jumpV = (jumpV > 0 ? jumpV : 0) + FLY_V0; // extra push upwards from where he is
        sfx(SND_JUMP, VO_MOVE);                   // the high jump: the jump sound again
        return;
    }
    jumping = true; flying = false;
    jumpV = JUMP_V0;                              // from where he stands (ground or a block)
    sfx(SND_JUMP, VO_MOVE);
}

// ==================================================================== serial commands

static void help()
{
    // keys only (user, 2026-12-20: no full explanation; the figures are on the help page)
    Serial.println(F("\nkeys: arrows = walk, space = jump (again in the air = fly), p = pause, r = restart"));
    Serial.println(F("      h = help page (start screen / game over), h in a game = this list"));
}

static void restart()
{
    level = 0; levelEnd = false;                  // a new game starts at L 1-a
    musicOn(false); sfxStop();                    // game mode: effects only
    loadWorld();
    // start standing near the left edge, on the ground
    manX = minX() + 40; manRight = true; shown = -1;   // 40 pixels from the left edge, as in every level
    jumping = false; flying = false; atEdge = false;
    jumpY = 0; keyCnt = 0; idle = IDLE_FRAMES; phase = 0;
    health = 100; sitFrames = 0; gameOver = false; titleScreen = false;
    levelWon = false; winShown = false; lcFrames = 0; finishDue = false; finishSeen = false;
    drawHealth();
    score = 0; drawScore();
    flyCharge = FLY_BLOCKS; flyChargeFrames = 0; drawFlyBar(true);   // double jump ready
    drawLevel();
    for (Bird &b : birds) { b.shown = -1; b.state = B_WAIT; b.wait = waitFor(b.waitKind); }
    missileShown = -1; missileState = E_WAIT;
    stun = 0; knock = 0; guard = 0; hideMan = 0; boomOnMan = false;
    plantShown = -1; plantState = P_WAIT;
    plantWait = waitFor(W_PLANT);
    missileWait = waitFor(W_MISSILE);
    blockHide(waitFor(W_BLOCKS));                 // loadWorld turned the sprites off
    prevOff = vicChip.offsetX();
    vicChip.waitVBlank();
    showMan(false);
    gameKeys(true);
}

// after LEVEL 1: L 1-a again, as a new game (health 100%, FLY bar full), but the score is kept
static void playOn()
{
    uint32_t keep = score;
    restart();
    score = keep; drawScore();
    Serial.print(F("level 1 again, score kept: ")); Serial.println(score);
}

static void command(char c)
{
    c = (char)tolower(c);
    switch (c) {                                  // other keys are ignored
    case 'h': case '?': help(); break;
    case 'r': restart(); Serial.println(F("restarted")); break;
    case 'p':
        if (scrollSpeed) { pausedSpeed = scrollSpeed; scrollSpeed = 0; Serial.println(F("scroll paused")); }
        else { scrollSpeed = pausedSpeed ? pausedSpeed : 3; Serial.println(F("scroll continues")); }
        applyScroll();
        break;
    default:
        break;
    }
}

// ==================================================================== help page
// Opened with h or ? on the start screen or the game-over screen only (not during a game). The L 1-c
// picture (the stars, standing still), a header row (text row 0), then one entry per figure, 3 text
// rows each (rows 1-21): name, the sprite (animated on the spot), score, health. PRESS A KEY in the
// bottom row (24); the header and entry lines are black across the full width, each figure is
// centred on its text line (user 2026-12-21; the picture is now L 1-a, as the start screen); a key (not an arrow) returns to the start screen, which sets the normal sprite set-up
// again; with no key it returns there after 30 s, and the start screen opens it after 30 s with no
// key (the game-over screen does not: only h). Sprite slots 0-6 hold one figure each (blocks off), each with its game CLUT. Values come
// from the game constants, so the page follows them.
// condensed table in one black block (user 2026-12-21): text columns 3-36 and rows 2-22, so 3
// columns and 2 rows of the picture stay free at each side; 1 column between the table columns
const uint8_t HELP_BLK_COL = 3, HELP_BLK_ROW0 = 2, HELP_BLK_ROW1 = 22;   // columns 3-36: 3 free each side
const uint8_t HELP_NAME_COL = 4, HELP_SPR_COL = 17, HELP_SCORE_COL = 24, HELP_HEALTH_COL = 30;
const int     HELP_SPR_X = 24 + 8 * HELP_SPR_COL + 12;   // sprite X: centred under "SPRITE"
const uint8_t HELP_HEAD_ROW = HELP_BLK_ROW0;       // header; entry i: text row HELP_HEAD_ROW + 2 + 3 i
const uint8_t HELP_TEXT = (TEXT_BLACK << 4) | WHITE;
static const char HELP_BLANK[] = "                                  ";   // 34 spaces: one block line
const uint8_t HELP_HEAD = (TEXT_BLACK << 4) | LIGHT_GREY;   // CLUT1 entry 15: light grey
const uint8_t HELP_LOSS = (TEXT_BLACK << 4) | ORANGE;       // CLUT1 entry 8: red FF1F1F
const uint8_t HELP_GAIN = (TEXT_BLACK << 4) | PURPLE;       // CLUT1 entry 4: green 1FFF1F
const int     HELP_HOP_V0 = 28, HELP_GRAVITY = 4; // small hop on the spot: about 6 lines
enum { H_MAN, H_BIRD, H_BLACK, H_PLANT, H_MISSILE, H_BULLET, H_CRAWLER, H_N };
static const uint8_t helpClut[H_N] = { 2, 3, 3, 1, 3, 3, 1 };
static int8_t   helpShown[H_N];                   // picture code in each slot (-1: none)
static uint16_t helpT = 0;                        // frames since the page opened
static uint16_t helpEv[H_N];                      // frames until the next special move
static uint16_t helpEvT[H_N];                     // frames left of the special move (0: none)
static int      helpY16[H_N], helpV[H_N];         // hop: height (1/16 line) and speed
static int8_t   helpBite = -1;                    // plant: bite direction of the next special move
const uint8_t   HELP_BULLET_PAUSE = 45;           // bullet: frames off the screen before it comes again
const uint16_t  HELP_BULLET_WALK = 4 * MISSILE_WALK_FRAMES;   // bullet: 4 walking pictures first (0.8 s)
const uint8_t   HELP_BULLET_STAND = 12;           // bullet: 0.2 s standing as a bullet before it flies
const uint8_t   HELP_FLY_FRAMES = 30;             // RAMio: 0.5 s fly pose at the top of his hop
static bool     helpFlew = false;                 // RAMio: this hop had its fly pose
static uint16_t helpBulletT = 0, helpBulletWait = 0;
static int32_t  helpBulletX16 = 0;

// sprite top: the figure's drawn part centred on its text row (user 2026-12-21); helpTopY is set
// by showHelp from each figure's first picture (sprite Y 51 = picture line 0, text row r = lines
// 8r .. 8r + 7)
static int helpTopY[H_N];
static int helpTop(uint8_t i) { return helpTopY[i]; }

// first and last sprite line with a pixel (24 x 21, 4 bits per pixel: 12 bytes per line)
static void sprRows(const uint8_t *d, int &t, int &b)
{
    t = 0; b = 20;
    while (t < 20) { bool any = false; for (uint8_t k = 0; k < 12; k++) any |= d[t * 12 + k] != 0; if (any) break; t++; }
    while (b > t)  { bool any = false; for (uint8_t k = 0; k < 12; k++) any |= d[b * 12 + k] != 0; if (any) break; b--; }
}

// the drawn lines of all the figure's pictures (t .. b) centred on its text line, then kept inside
// the black block (user 2026-12-21): up / down = how far it moves up (hop, bob) or down (bob)
static void helpCentre(uint8_t i, const uint8_t *const *pics, uint8_t n, int up, int down)
{
    int t = 20, b = 0;
    for (uint8_t k = 0; k < n; k++) {
        int pt, pb;
        sprRows(pics[k], pt, pb);
        if (pt < t) t = pt;
        if (pb > b) b = pb;
    }
    int top = 8 * (HELP_HEAD_ROW + 2 + 3 * i) + 4 - (t + b + 1) / 2;   // picture line of sprite line 0
    const int y0 = 8 * HELP_BLK_ROW0, y1 = 8 * HELP_BLK_ROW1 + 7;     // the block's first / last line
    if (top + b + down > y1) top = y1 - down - b;
    if (top + t - up < y0)   top = y0 + up - t;
    helpTopY[i] = 51 + top - 3;                   // all 3 lines higher (user 2026-12-21)
}

static void helpPic(uint8_t i, int8_t code, const uint8_t *data)
{
    if (helpShown[i] != code) { vicChip.loadSprite(i, data); helpShown[i] = code; }
}

static void helpRow(uint8_t i, const char *name, const char *pts, const char *hp, uint8_t hpColour)
{
    uint8_t row = (uint8_t)(HELP_HEAD_ROW + 2 + 3 * i);   // the middle of the entry's 3 rows
    vicChip.printAt(HELP_NAME_COL, row, name, HELP_TEXT);
    // a lone "-" one column further right (user 2026-12-21)
    vicChip.printAt(HELP_SCORE_COL + (strcmp(pts, "-") == 0), row, pts, HELP_TEXT);
    vicChip.printAt(HELP_HEALTH_COL + (strcmp(hp, "-") == 0), row, hp, hpColour);
}

// a hop on the spot (RAMio, Crawler): true while in the air
static bool helpHop(uint8_t i)
{
    if (helpY16[i] == 0 && helpV[i] == 0) return false;
    helpY16[i] += helpV[i]; helpV[i] -= HELP_GRAVITY;
    if (helpY16[i] <= 0) { helpY16[i] = 0; helpV[i] = 0; return false; }
    return true;
}

// once per frame while the help page is shown
static void helpTick()
{
    helpT++;
    for (uint8_t i = 0; i < H_N; i++) {
        if (helpEvT[i]) helpEvT[i]--;
        else if (helpEv[i] && !--helpEv[i]) {     // the next special move
            switch (i) {
            case H_MAN:    helpV[i] = HELP_HOP_V0; helpFlew = false; break;
            case H_PLANT:  helpEvT[i] = 2 * PLANT_WARN_FRAMES; helpBite = (int8_t)-helpBite; break;
            case H_MISSILE:   helpEvT[i] = (uint16_t)random(60, 121); break;   // defense 1..2 s
            case H_CRAWLER: helpEvT[i] = CRAWLER_CROUCH_FRAMES; break;
            default: break;
            }
            // the next move 2..4 s after this one; Missile more often: 0.5..1 s of walking between
            helpEv[i] = (uint16_t)(i == H_MISSILE ? random(30, 61) : random(120, 241)) + helpEvT[i];
        }
    }
    int dy[H_N] = { 0 };
    // RAMio: walks on the spot (walk 1-3, facing right), now and then a small hop; at its top he
    // holds the fly pose for 0.5 s (fly 1, then fly 2, as in the game), then comes down
    if (helpEvT[H_MAN]) {                         // at the top: flying, the height is kept
        int8_t s = helpEvT[H_MAN] > HELP_FLY_FRAMES - FLY_FRAMES ? SPR_FLY1_R : SPR_FLY2_R;
        helpPic(H_MAN, s, spr_data[s]);
    } else {
        bool up = helpV[H_MAN] > 0;
        if (helpHop(H_MAN)) {
            if (up && helpV[H_MAN] <= 0 && !helpFlew) { helpEvT[H_MAN] = HELP_FLY_FRAMES; helpFlew = true; }
            helpPic(H_MAN, SPR_JUMP_R, spr_data[SPR_JUMP_R]);
        } else {
            int8_t s = (int8_t)(SPR_WALK1_R + (helpT / 8) % 3); helpPic(H_MAN, s, spr_data[s]);
        }
    }
    dy[H_MAN] = helpY16[H_MAN] >> 4;
    // Flyers: wing pictures and a small bob (the black one twice as fast)
    int8_t w = (int8_t)((helpT / BIRD_WING_FRAMES) & 1);
    helpPic(H_BIRD, w, bird_data[w]);
    dy[H_BIRD] = -bob[(helpT / 2) & 31] / 2;
    w = (int8_t)((helpT / (BIRD_WING_FRAMES / 2)) & 1);
    helpPic(H_BLACK, w, blackbird_data[w]);
    dy[H_BLACK] = -bob[helpT & 31] / 2;
    // plant: snaps; now and then the bite to the left or the right
    int8_t p = helpEvT[H_PLANT] ? (helpBite < 0 ? SPR_PLANT_BITE_LEFT : SPR_PLANT_BITE_RIGHT)
             : ((helpT / PLANT_EAT_FRAMES) & 1 ? SPR_PLANT2 : SPR_PLANT1);
    helpPic(H_PLANT, p, plant_data[p]);
    // Missile: walks (to the left); now and then the defense (spiky shell)
    int8_t b = (int8_t)((helpT / MISSILE_WALK_FRAMES) & 1);
    if (helpEvT[H_MISSILE]) helpPic(H_MISSILE, (int8_t)(12 + b), missile_def_data[b]);
    else                 helpPic(H_MISSILE, b, missile_data[b]);
    // bullet: Missile walks a few steps on its place, changes, waits 0.2 s as a bullet, then
    // flies out to the left at its game speed; a short pause off the screen, and again
    const uint16_t BW = HELP_BULLET_WALK, BC = BW + MISSILE_CHANGE_FRAMES, BS = BC + HELP_BULLET_STAND;
    helpBulletT++;
    int bx = HELP_SPR_X;
    if (helpBulletT <= BS) {
        int8_t s = helpBulletT <= BW ? (int8_t)((helpBulletT / MISSILE_WALK_FRAMES) & 1 ? SPR_MISSILE_WALK2 : SPR_MISSILE_WALK1)
                 : helpBulletT <= BC ? SPR_MISSILE_CHANGE : SPR_MISSILE_BULLET;
        helpPic(H_BULLET, s, missile_data[s]);
        helpBulletX16 = (int32_t)HELP_SPR_X << 4;
        spritesOn(1 << H_BULLET, true);
    } else if (helpBulletX16 > 0) {
        helpPic(H_BULLET, SPR_MISSILE_BULLET, missile_data[SPR_MISSILE_BULLET]);
        helpBulletX16 -= BULLET_VX;
        if (helpBulletX16 <= 0) { spritesOn(1 << H_BULLET, false); helpBulletT = BS + 1; }
        bx = helpBulletX16 > 0 ? (int)(helpBulletX16 >> 4) : 0;   // sprite X cannot go below 0
    } else if (++helpBulletWait >= HELP_BULLET_PAUSE) {   // gone: after the pause on its place again
        helpBulletWait = 0; helpBulletT = 0;
    }
    // Crawler: crawls; now and then it crouches and hops (crawl 2 in the air)
    if (helpEvT[H_CRAWLER] == 1) helpV[H_CRAWLER] = HELP_HOP_V0;   // end of the crouch: off it goes
    int8_t g = helpHop(H_CRAWLER) ? SPR_CRAWLER2 : helpEvT[H_CRAWLER] ? SPR_CRAWLER_CROUCH
             : ((helpT / CRAWLER_CRAWL_FRAMES) & 1 ? SPR_CRAWLER2 : SPR_CRAWLER1);
    helpPic(H_CRAWLER, g, crawler_data[g]);
    dy[H_CRAWLER] = helpY16[H_CRAWLER] >> 4;
    for (uint8_t i = 0; i < H_N; i++) vicChip.setSpritePos(i, i == H_BULLET ? bx : HELP_SPR_X, helpTop(i) - dy[i]);
}

static void showHelp()
{
    level = 0;                                    // the L 1-a picture, as the start screen (user 2026-12-21)
    loadWorld();                                  // CLUTs, text cleared, sprites off, no magnification
    vicChip.setAutoScrollX(0);                    // standing still
    helpScreen = true; titleScreen = false; overMs = millis();
    sfxStop(); musicOn(true);                     // start mode: the tune goes on (or starts after a game over)
    shown = -1;                                   // slot 0 no longer holds the game's RAMio picture
    for (uint8_t i = 0; i < H_N; i++) {
        vicChip.setSpriteClut(i, helpClut[i]);
        helpShown[i] = -1; helpY16[i] = 0; helpV[i] = 0; helpEvT[i] = 0;
        helpEv[i] = (uint16_t)random(60, 241);
    }
    helpT = 0; helpBulletT = 0; helpBulletWait = 0;
    // each figure centred on its text line by all its pictures (no jitter between pictures),
    // inside the black block also while it hops (about 6 lines up) or bobs (3 lines)
    {
        const uint8_t *man[] = { spr_data[SPR_WALK1_R], spr_data[SPR_WALK1_R + 1], spr_data[SPR_WALK1_R + 2],
                                 spr_data[SPR_JUMP_R], spr_data[SPR_FLY1_R], spr_data[SPR_FLY2_R] };
        const uint8_t *bird[] = { bird_data[0], bird_data[1] };
        const uint8_t *black[] = { blackbird_data[0], blackbird_data[1] };
        const uint8_t *plant[] = { plant_data[SPR_PLANT1], plant_data[SPR_PLANT2],
                                   plant_data[SPR_PLANT_BITE_LEFT], plant_data[SPR_PLANT_BITE_RIGHT] };
        const uint8_t *missile[] = { missile_data[0], missile_data[1], missile_def_data[0], missile_def_data[1] };
        const uint8_t *bullet[] = { missile_data[SPR_MISSILE_WALK1], missile_data[SPR_MISSILE_WALK2],
                                    missile_data[SPR_MISSILE_CHANGE], missile_data[SPR_MISSILE_BULLET] };
        const uint8_t *crawler[] = { crawler_data[SPR_CRAWLER1], crawler_data[SPR_CRAWLER2],
                                    crawler_data[SPR_CRAWLER_CROUCH] };
        helpCentre(H_MAN, man, 6, 7, 0);
        helpCentre(H_BIRD, bird, 2, 3, 3);
        helpCentre(H_BLACK, black, 2, 3, 3);
        helpCentre(H_PLANT, plant, 4, 0, 0);
        helpCentre(H_MISSILE, missile, 4, 0, 0);
        helpCentre(H_BULLET, bullet, 4, 0, 0);
        helpCentre(H_CRAWLER, crawler, 3, 7, 0);
    }
    for (uint8_t r = HELP_BLK_ROW0; r <= HELP_BLK_ROW1; r++)
        vicChip.printAt(HELP_BLK_COL, r, HELP_BLANK, HELP_TEXT);   // one black block (readable)
    vicChip.printAt(HELP_SCORE_COL, HELP_HEAD_ROW, "SCORE", HELP_HEAD);
    vicChip.printAt(HELP_HEALTH_COL, HELP_HEAD_ROW, "HEALTH", HELP_HEAD);
    char a[12], h[12];
    snprintf(h, sizeof(h), "%d%%", HEALTH_MAX);
    helpRow(H_MAN, "RAMIO", "-", h, HELP_GAIN);
    snprintf(a, sizeof(a), "%u", birds[0].points);
    helpRow(H_BIRD, "FLYER", a, "-", HELP_TEXT);
    snprintf(a, sizeof(a), "%u", birds[1].points); snprintf(h, sizeof(h), "+%d%%", birds[1].bonus);
    helpRow(H_BLACK, "BLACK FLYER", a, h, HELP_GAIN);
    snprintf(h, sizeof(h), "-%d%%", PLANT_COST);
    helpRow(H_PLANT, "SNAPPING PLANT", "-", h, HELP_LOSS);
    snprintf(a, sizeof(a), "%u", STOMP_TURTLE); snprintf(h, sizeof(h), "-%d%%", TURTLE_COST);
    helpRow(H_MISSILE, "MISSILE", a, h, HELP_LOSS);
    snprintf(a, sizeof(a), "%u", STOMP_BULLET); snprintf(h, sizeof(h), "-%d%%", BULLET_COST);
    helpRow(H_BULLET, "BULLET", a, h, HELP_LOSS);
    snprintf(a, sizeof(a), "%u", CRAWLER_POINTS); snprintf(h, sizeof(h), "-%d%%", CRAWLER_COST);
    helpRow(H_CRAWLER, "CRAWLER", a, h, HELP_LOSS);
    vicChip.printAt((COLS - 11) / 2, ROWS - 1, "PRESS A KEY", PRESS_COLOUR);   // bottom row
    vicChip.waitVBlank();
    helpTick();
    spritesOn((uint8_t)((1 << H_N) - 1), true);
    Serial.println(F("help page - press a key for the start screen"));
}

// ==================================================================== setup / loop

void setup()
{
    Serial.begin(115200);
    uint32_t t0 = millis();
    while (!Serial && millis() - t0 < 4000) {}

    Serial.println(F("\nRAMio Game"));
    randomSeed(micros() ^ ((uint32_t)analogRead(A1) << 16));   // bird times and heights
    while (!vicChip.begin()) {
        Serial.println(F("VIC not found (ID XO4C), retry in 1 s"));
        delay(1000);
    }
    if ((vicChip.caps() & (CAPS_SCROLL | CAPS_CLUT4 | CAPS_TEXTFIX)) != (CAPS_SCROLL | CAPS_CLUT4 | CAPS_TEXTFIX))
        Serial.println(F("warning: this VIC has no scrolling, 4 CLUTs or fixed text (needs VIC 0x26)"));
    soundBegin();                                 // the SIDLoops into the loop RAM
    showSplash();                                 // the start-up screen first, then the start screen
    help();
}

void loop()
{
    musicPoll();                                  // the super ramio tune in start mode
    while (Serial.available()) {
        char ch = (char)Serial.read();
        if (splashScreen) {                       // start-up screen: any key -> start screen
            if (ch >= ' ' || ch == '\r') showTitle();
            continue;
        }
        if (helpScreen) {                         // help page: a key (not an arrow) -> start screen
            if (ch != '[' && ch != ']' && ch >= ' ' && ch < 0x7F && millis() - overMs > 1000) showTitle();
            continue;
        }
        if ((gameOver || titleScreen) && !levelWon && (ch == 'h' || ch == 'H' || ch == '?')) {
            if (millis() - overMs > 1000) showHelp();   // the help page: only outside a game
            continue;
        }
        if (gameOver || titleScreen || levelWon) {
            // game over -> start screen -> new game, LEVEL 1 -> play on: arrows ([ ]) and CR / LF
            // ignored, and keys of the first second (a key still held from the game); after the win
            // only once the LEVEL 1 graphic is shown
            if (levelWon && !winShown) continue;
            if (ch != '[' && ch != ']' && ch >= ' ' && ch < 0x7F && millis() - overMs > 1000) {
                if (gameOver) showTitle();
                else if (levelWon) playOn();
                else { restart(); Serial.println(F("new game")); }
            }
            continue;
        }
        // every key acts at once, no Enter needed (CR / LF are ignored)
        if (ch == '[')      walkKey(false);
        else if (ch == ']') walkKey(true);
        else if (ch == ' ') jumpKey();
        else if (ch > ' ' && ch < 0x7F) command(ch);
    }
    // one step of RAMio per video frame
    static uint8_t fPrev = 0;
    uint8_t f = vicChip.frame();
    if (f != fPrev) {
        fPrev = f;
        soundFrame();
        // no key for 30 s: start screen -> help page -> start screen (not from the game-over screen)
        if (splashScreen && millis() - overMs >= SPLASH_MS) showTitle();   // start-up screen: 5 s
        else if (helpScreen && millis() - overMs >= SCREEN_SWAP_MS) showTitle();
        else if (titleScreen && !helpScreen && millis() - overMs >= SCREEN_SWAP_MS) showHelp();
        else if (gameOver && !titleScreen && !helpScreen && millis() - overMs >= GAMEOVER_IDLE_MS)
            showSplash();                         // game over, no key for 2 min: start-up screen, then start screen
        if (splashScreen) splashTick();
        else if (helpScreen) helpTick();
        else if (titleScreen) titleTick();
        else if (levelWon) winTick();
        else if (gameOver) overTick();            // the large sitting RAMio shakes
        else manTick();
        rocketFrame();                            // the bullet's rocket sound (SPI)
    }
}
