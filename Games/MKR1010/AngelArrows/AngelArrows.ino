/*********************************************
 * 2026 - by Jay Fox
 * Created with Claude MCP for Lattice XO4 and Arduino MKR
 * resources : https://github.com/javos65/XO4_Companion_Archive
 ********************************************/

// AngelArrows.ino - MKR WiFi 1010 + XO4 Companion (design V2C 0x2C): "Angel Arrows", a Christmas game.
// An angel flies over a snowy world and shoots love arrows at the grumps (grumpy snowmen, storm
// clouds, frost imps). Every grump that is hit turns happy and floats away as a heart (catch it for
// a bonus). Fill the PEACE meter to bring peace on earth and reach the next level.
//
//   Title     own picture, "Jingle Bells" (own 3-voice arrangement) streamed to the SID, hearts and snow
//   Level 1   SNOWY VILLAGE  - grumpy snowmen (throw snowballs), storm clouds (drop lightning)
//   Level 2   THE NORTH POLE - aurora, faster grumps, frost imps that chase you and throw ice
//   Then      MERRY CHRISTMAS (win) / GAME OVER, back to the title
//
// All graphics, the font, the arrangement and the sound effects are made for this game:
//   mkr1010/scripts/mk_angel_gfx.py -> aa_gfx.h, aa_bg.h, aa_banner.h
//   mkr1010/scripts/mk_angel_snd.py -> aa_sound.h
//
// XO4 use: bitmap 320 x 200 x 4 bit with hardware scroll (seamless level pictures), 8 sprites with a
// CLUT each (CLUT1 angel / arrows / hearts, CLUT2 grumps, CLUT3 happy ones), text overlay with cell
// background (HUD and the falling snow, text fixed against the scroll), palette fades and colour
// cycling (tree lights, aurora), SIDLoops for the effects, the tune as a register stream, Haas effect.
//
// Gamepad ZM-T6 through Bluepad32 on the NINA module (library ZMT6_Blue32): left stick or D-pad = fly,
// B / A / R1 = love arrow (hold = auto fire), Y = pause, START or B = start.
// Serial (115200, terminal key mode): w a s d or [ ] = fly, space = arrow, p = pause, Enter = start.
#include <XO4Vic.h>
#include <XO4Sid.h>
#include <ZMT6Gamepad.h>
#include "aa_gfx.h"
#include "aa_bg.h"
#include "aa_banner.h"
#include "aa_sound.h"
#include "aa_types.h"

using namespace vic;

XO4Vic vicChip(4, 5);                             // CS D4, Ready D5, 12 MHz
XO4Sid sndChip(4);
ZMT6Gamepad pad;
static bool padOk = false;

// ---- CLUT1 entries used by the text layer
const uint8_t C_WHITE = 1, C_GOLD = 2, C_PINK = 6, C_RED = 7, C_ICE = 9, C_BLUE = 10, C_INK = 11,
              C_GREEN = 13, C_GREY = 14;
const uint8_t BOX = C_INK << 4;                   // cell background "ink" (black boxes); 0 = transparent

// ---- sprite slots
const uint8_t S_ANGEL = 0, S_ARROW0 = 1, S_ENEMY0 = 3, S_SHOT = 7, NENEMY = 4, NARROW = 2;
const int SX0 = 24, SY0 = 51;                     // VIC sprite position of screen pixel (0, 0)

// ==================================================================== sound
static bool sndOk = false;
const uint8_t VO_ME = 1, VO_JOY = 2, VO_BAD = 3;  // SID voice per sound group (slot = voice - 1)

static void sfx(uint8_t entry, uint8_t voice)
{
    if (sndOk) sndChip.playLoop(voice - 1, entry, voice);
}

static void sfxStop()
{
    if (sndOk) { sndChip.stopLoop(0xFF); sndChip.clearEnded(0xFF); }
}

static bool music = false;
static uint32_t mPos, mWait, mPeriodUs, mNextUs;

static void musicTick()
{
    if (mWait) { mWait--; return; }
    for (;;) {
        if (mPos >= sizeof AA_TUNE) mPos = 0;
        uint8_t b = AA_TUNE[mPos++];
        if (b <= 0x18) sndChip.write(b, AA_TUNE[mPos++]);
        else if (b >= 0x80) { mWait = b & 0x7F; return; }
        else if (b == 0x7E) mPos = 0;
        else { music = false; return; }
    }
}

static void musicOn(bool on)
{
    if (!sndOk || on == music) return;
    music = on;
    if (on) {
        sfxStop();
        mPos = 0; mWait = 0;
        mPeriodUs = 100000000UL / AA_HZ_X100;
        mNextUs = micros();
    } else {
        sndChip.reset();
        sndChip.volume(0x0F);                     // the effects carry no volume writes
    }
}

static void musicPoll()
{
    if (!music || (int32_t)(micros() - mNextUs) < 0) return;
    mNextUs += mPeriodUs;
    if ((int32_t)(micros() - mNextUs) > (int32_t)(4 * mPeriodUs)) mNextUs = micros();
    musicTick();
}

static void soundBegin()
{
    sndChip.begin();
    uint8_t v = sndChip.version();
    if (v < 0x2B) { Serial.print(F("design 0x")); Serial.print(v, HEX); Serial.println(F(": no sidplayer, no sound")); return; }
    if (v >= sid::HAAS_VERSION) sndChip.haas(true, sid::HAAS_DEFAULT, false);   // wider HDMI sound
    sndChip.stopLoop(0xFF);
    sndChip.reset();
    sndChip.setTick((uint16_t)(100000000UL / AA_HZ_X100));
    sndChip.lockVoices(true);
    sndChip.volume(0x0F);
    sndOk = sndChip.loadLoops(AA_SFX_IMAGE, sizeof AA_SFX_IMAGE);
    Serial.print(F("SIDLoops: ")); Serial.print(sizeof AA_SFX_IMAGE);
    Serial.println(sndOk ? F(" bytes, verify ok") : F(" bytes, VERIFY FAILED - no sound"));
}

// ==================================================================== VIC helpers
static uint8_t sprMask = 0, sprMaskShown = 0xFF;
static uint8_t curImg[8], curFlip[8], curClut[8];
static uint8_t clutA = 0x55, clutB = 0x55;        // copies of SPRCLUTA / SPRCLUTB
static uint8_t sprBuf[252];
static const uint8_t *curBm = BG_TITLE;          // the picture in the VIC (for banner restore)
static const uint32_t *curPal = BG_TITLE_CLUT;
static uint32_t sx = 0;                           // scroll position, 1/256 pixel

static void sprClut(uint8_t n, uint8_t c)
{
    if (curClut[n] == c) return;
    curClut[n] = c;
    uint8_t &r = n < 4 ? clutA : clutB, sh = 2 * (n & 3);
    r = (uint8_t)((r & ~(3 << sh)) | ((c & 3) << sh));
    vicChip.writeReg(n < 4 ? R_SPRCLUTA : R_SPRCLUTB, r);
}

static void setImg(uint8_t n, uint8_t img, bool flip)
{
    if (curImg[n] != img || curFlip[n] != flip) {
        if (flip) {
            const uint8_t *s = IMG_DATA[img];
            for (uint8_t r = 0; r < 21; r++)
                for (uint8_t i = 0; i < 12; i++) {
                    uint8_t b = s[r * 12 + 11 - i];
                    sprBuf[r * 12 + i] = (uint8_t)((b >> 4) | (b << 4));
                }
            vicChip.loadSprite(n, sprBuf);
        } else {
            vicChip.loadSprite(n, IMG_DATA[img]);
        }
        curImg[n] = img; curFlip[n] = flip;
    }
    sprClut(n, IMG_CLUT[img]);
}

static void sprShow(uint8_t n, int x, int y, bool on)
{
    if (on && (x < -23 || x > 323 || y < -20 || y > 205)) on = false;
    if (on) { vicChip.setSpritePos(n, SX0 + x, SY0 + y); sprMask |= (1 << n); }
    else sprMask &= ~(1 << n);
}

static void sprFlush()
{
    if (sprMask != sprMaskShown) { vicChip.enableSprites(sprMask); sprMaskShown = sprMask; }
}

static void allSpritesOff() { sprMask = 0; sprFlush(); }



static Box boxOf(uint8_t img, bool flip, int x, int y, int shrink = 0)
{
    const uint8_t *b = IMG_BOX[img];
    int x0 = flip ? 23 - b[2] : b[0], x1 = flip ? 23 - b[0] : b[2];
    Box r = { (int16_t)(x + x0 + shrink), (int16_t)(y + b[1] + shrink), (int16_t)(x + x1 - shrink), (int16_t)(y + b[3] - shrink) };
    return r;
}

static bool overlap(const Box &a, const Box &b)
{
    return a.x0 <= b.x1 && b.x0 <= a.x1 && a.y0 <= b.y1 && b.y0 <= a.y1;
}

// palette with brightness lvl / 16, optionally blended to grey-blue (dim > 0: game over)
static void palLevel(uint8_t table, const uint32_t *src, uint8_t lvl, uint8_t dim = 0)
{
    uint32_t p[16];
    for (uint8_t i = 0; i < 16; i++) {
        int r = (src[i] >> 16) & 255, g = (src[i] >> 8) & 255, b = src[i] & 255;
        if (dim) {
            int y = (r * 3 + g * 6 + b) / 10;
            int tr = y * 5 / 10, tg = y * 6 / 10, tb = y * 9 / 10 + 20;
            r += (tr - r) * dim / 16; g += (tg - g) * dim / 16; b += (tb - b) * dim / 16;
            if (b > 255) b = 255;
        }
        r = r * lvl / 16; g = g * lvl / 16; b = b * lvl / 16;
        p[i] = ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
    }
    vicChip.loadPalette(table, p);
}

static void frameWait()
{
    vicChip.waitVBlank(30);
    musicPoll();
}

static void fadeIn(const uint32_t *pal)
{
    for (uint8_t l = 1; l <= 16; l++) { frameWait(); palLevel(0, pal, l); frameWait(); }
}

static void fadeOut(const uint32_t *pal)
{
    for (int8_t l = 15; l >= 0; l--) { frameWait(); palLevel(0, pal, (uint8_t)l); frameWait(); }
}

// picture into the VIC while CLUT0 is black, then fade in
static void loadScreen(const uint8_t *bm, const uint32_t *pal)
{
    palLevel(0, pal, 0);
    sx = 0;
    vicChip.setOffset(0, 0);
    for (uint16_t a = 0; a < 32000; a += 1000) {
        vicChip.writeMem(BITMAP + a, bm + a, 1000);
        musicPoll();
    }
    curBm = bm; curPal = pal;
    fadeIn(pal);
}

// banner over the picture at row y (merged with the picture as it is shown now, scroll included)
static uint8_t rowBuf[160];
static int bnY = 0, bnH = 0;                      // rows covered by banners / angels (for bannerHide)

// image over the picture, centred, top row y; pixel value 0 = transparent (banners never use 0)
static void overlayShow(const Banner &b, int y)
{
    uint16_t off = (uint16_t)((sx >> 8) % 320), bx0 = (uint16_t)((320 - b.w) / 2);
    for (uint16_t r = 0; r < b.h; r++) {
        memcpy(rowBuf, curBm + (y + r) * 160, 160);
        const uint8_t *src = b.data + r * (b.w / 2);
        for (uint16_t c = 0; c < b.w; c++) {
            uint8_t v = (c & 1) ? (src[c >> 1] & 15) : (src[c >> 1] >> 4);
            if (!v) continue;
            uint16_t px = (uint16_t)((bx0 + c + off) % 320);
            uint8_t &d = rowBuf[px >> 1];
            d = (px & 1) ? (uint8_t)((d & 0xF0) | v) : (uint8_t)((d & 0x0F) | (v << 4));
        }
        vicChip.writeMem(BITMAP + (y + r) * 160, rowBuf, 160);
        musicPoll();
    }
    if (!bnH) { bnY = y; bnH = b.h; }
    else {
        int y1 = max(bnY + bnH, y + (int)b.h);
        bnY = min(bnY, y); bnH = y1 - bnY;
    }
}

static void bannerShow(uint8_t id, int y) { overlayShow(BANNERS[id], y); }

static void bannerHide()
{
    if (!bnH) return;
    vicChip.writeMem(BITMAP + bnY * 160, curBm + bnY * 160, bnH * 160);
    bnH = 0;
}

// ---- text
static void textCentre(uint8_t row, const char *s, uint8_t colour)
{
    uint8_t n = (uint8_t)strlen(s);
    vicChip.printAt((uint8_t)((40 - n) / 2), row, s, colour);
}

static void textRowClear(uint8_t row) { vicChip.fillRect(0, row, 40, 1, ' ', 0); }

// ==================================================================== snow (text layer)
const uint8_t NFLAKE = 30;

static Flake fl[NFLAKE];
static uint32_t protRows = 1;                     // rows the snow never uses

static void flakeNew(Flake &f, bool top)
{
    f.x = (uint8_t)random(40);
    f.y = top ? 1 : (uint8_t)random(1, 25);
    uint8_t k = (uint8_t)random(10);
    f.ch = k < 3 ? 0x03 : k < 7 ? 0x04 : 0x05;
    f.per = f.ch == 0x03 ? (uint8_t)random(9, 14) : f.ch == 0x04 ? (uint8_t)random(6, 10) : (uint8_t)random(4, 7);
    f.t = (uint8_t)random(1, f.per + 1);
    f.col = random(3) ? C_WHITE : C_ICE;
}

static void snowInit()
{
    for (uint8_t i = 0; i < NFLAKE; i++) flakeNew(fl[i], false);
}

static void snowStep()
{
    for (uint8_t i = 0; i < NFLAKE; i++) {
        Flake &f = fl[i];
        if (--f.t) continue;
        f.t = f.per;
        if (vicChip.charAt(f.x, f.y) == f.ch && !(protRows & (1UL << f.y))) vicChip.putChar(f.x, f.y, ' ', 0);
        f.y++;
        if (random(5) == 0) f.x = (uint8_t)((f.x + 39 + random(3)) % 40);
        while (f.y < 25 && (protRows & (1UL << f.y))) f.y++;
        if (f.y >= 25) { flakeNew(f, true); while (f.y < 25 && (protRows & (1UL << f.y))) f.y++; if (f.y >= 25) continue; }
        if (vicChip.charAt(f.x, f.y) == ' ') vicChip.putChar(f.x, f.y, f.ch, f.col);
    }
}

// ==================================================================== input

static Input in;
static int8_t kx = 0, ky = 0;                     // serial keys: direction, held for kt frames
static uint8_t kt = 0;
static bool kFire = false, kStart = false, kPause = false;

static void serialKeys()
{
    while (Serial.available()) {
        char c = (char)Serial.read();
        switch (c) {
        case 'a': case 'A': case '[': kx = -1; ky = 0; kt = 10; break;
        case 'd': case 'D': case ']': kx = 1; ky = 0; kt = 10; break;
        case 'w': case 'W': ky = -1; kx = 0; kt = 10; break;
        case 's': case 'S': ky = 1; kx = 0; kt = 10; break;
        case ' ': kFire = true; break;
        case 'p': case 'P': kPause = true; break;
        case '\r': case '\n': kStart = true; break;
        case '?': Serial.println(F("keys: w a s d / [ ] fly, space arrow, p pause, Enter start")); break;
        default: break;
        }
    }
}

static void readInput()
{
    pad.poll();
    serialKeys();
    in.dx = in.dy = 0;
    in.fire = kFire; in.fireHeld = false; in.start = kStart || kFire; in.pause = kPause;
    kFire = kStart = kPause = false;
    if (kt) { kt--; in.dx = kx * 110; in.dy = ky * 110; }
    if (padOk && pad.connected()) {
        const zmt6::State &s = pad.state();
        int dx = (int)s.lx - 128, dy = (int)s.ly - 128;
        if (abs(dx) > 22) in.dx = (int16_t)dx;
        if (abs(dy) > 22) in.dy = (int16_t)dy;
        if (pad.pressed(zmt6::LEFT)) in.dx = -110;
        if (pad.pressed(zmt6::RIGHT)) in.dx = 110;
        if (pad.pressed(zmt6::UP)) in.dy = -110;
        if (pad.pressed(zmt6::DOWN)) in.dy = 110;
        in.fireHeld = pad.pressed(zmt6::B) || pad.pressed(zmt6::A) || pad.pressed(zmt6::R1);
        if (pad.update()) {
            if (pad.justPressed(zmt6::B) || pad.justPressed(zmt6::A) || pad.justPressed(zmt6::R1)) in.fire = true;
            if (pad.justPressed(zmt6::START) || pad.justPressed(zmt6::B) || pad.justPressed(zmt6::A)) in.start = true;
            if (pad.justPressed(zmt6::Y)) in.pause = true;
        }
    }
}

// ==================================================================== game state

static GState gs = GS_TITLE;
static uint32_t frameNo = 0, stateT = 0;
static uint32_t score = 0, hiScore = 0;
static uint8_t lives = 3, level = 0, peace = 0;
static bool paused = false;





static const LevelCfg LV[2] = {
    { BG_L1, BG_L1_CLUT, 96, 12, { ET_SNOWMAN, ET_CLOUD, ET_SNOWMAN, ET_CLOUD }, 100, 158, "THE SNOWY VILLAGE", BN_LEVEL1 },
    { BG_L2, BG_L2_CLUT, 190, 16, { ET_SNOWMAN, ET_IMP, ET_CLOUD, ET_IMP }, 135, 160, "THE NORTH POLE", BN_LEVEL2 },
};

// ---- the angel
static int32_t ax, ay, avx, avy;                  // 1/256 pixel
static bool aLeft = false;
static uint16_t invul = 0;
static uint8_t cool = 0;
static const uint8_t WING[4] = { IMG_ANGEL_UP, IMG_ANGEL_MID, IMG_ANGEL_DOWN, IMG_ANGEL_MID };


static Arrow ar[NARROW];


static Enemy en[NENEMY];


static Shot shot;

static const LevelCfg &cfg() { return LV[level]; }
static int px(int32_t v) { return (int)(v >> 8); }

// ==================================================================== HUD (text row 0)
static void hudLives()
{
    for (uint8_t i = 0; i < 3; i++)
        vicChip.putChar(1 + i, 0, i < lives ? 0x01 : 0x02, BOX | (i < lives ? C_RED : C_GREY));
}

static void hudScore()
{
    char b[8];
    snprintf(b, sizeof b, "%06lu", (unsigned long)score);
    vicChip.printAt(11, 0, b, BOX | C_WHITE);
}

static void hudPeace()
{
    uint8_t n = (uint8_t)((uint16_t)peace * 10 / cfg().target);
    for (uint8_t i = 0; i < 10; i++)
        vicChip.putChar(25 + i, 0, i < n ? 0x06 : 0x07, BOX | (i < n ? C_GREEN : C_GREY));
}

static void hudDraw()
{
    vicChip.fillRect(0, 0, 40, 1, ' ', BOX | C_WHITE);
    hudLives();
    vicChip.printAt(6, 0, "LOVE", BOX | C_GOLD);
    hudScore();
    vicChip.printAt(19, 0, "PEACE", BOX | C_PINK);
    hudPeace();
    char b[4] = { 'L', (char)('1' + level), 0, 0 };
    vicChip.printAt(37, 0, b, BOX | C_ICE);
}

static void addScore(uint16_t n) { score += n; hudScore(); }

// ==================================================================== enemies
static uint8_t baseImg(uint8_t type)  { return type == ET_SNOWMAN ? IMG_SNOWMAN1 : type == ET_CLOUD ? IMG_CLOUD1 : IMG_IMP1; }
static uint8_t happyImg(uint8_t type) { return type == ET_SNOWMAN ? IMG_SNOWMAN_HAPPY : type == ET_CLOUD ? IMG_CLOUD_HAPPY : IMG_IMP_HAPPY; }

static uint16_t shotDelay(uint8_t type)
{
    uint16_t lo = type == ET_SNOWMAN ? 150 : type == ET_CLOUD ? 110 : 130, hi = lo + 120;
    return (uint16_t)(random(lo, hi) * 100 / cfg().speed);
}

static void spawn(Enemy &e)
{
    int32_t sp = cfg().speed;
    e.state = ES_GRUMPY; e.t = 0;
    e.img = baseImg(e.type);
    e.shotT = shotDelay(e.type) / 2 + 40;
    switch (e.type) {
    case ET_SNOWMAN:
        e.x = 326L << 8; e.y = (int32_t)cfg().groundY << 8;
        e.vx = -(int32_t)cfg().scroll - random(40, 110) * sp / 100;
        e.flip = true;                            // walks to the left: faces left
        break;
    case ET_CLOUD:
        e.baseY = (int16_t)random(22, 72);
        if (random(2)) { e.x = 326L << 8; e.vx = -random(90, 170) * sp / 100; e.flip = false; }
        else           { e.x = -26L << 8; e.vx = random(90, 170) * sp / 100; e.flip = true; }
        e.y = (int32_t)e.baseY << 8;
        break;
    default:                                      // imp: from the right edge, somewhere in the sky
        e.x = 326L << 8; e.y = (int32_t)random(20, 120) << 8;
        e.vx = -200; e.vy = 0; e.flip = false;
        break;
    }
}

static void enemiesReset()
{
    for (uint8_t i = 0; i < NENEMY; i++) {
        en[i].type = cfg().types[i];
        en[i].state = ES_OFF;
        en[i].wait = (uint16_t)(40 + 70 * i + random(30));
    }
    shot.on = false;
    for (uint8_t i = 0; i < NARROW; i++) ar[i].on = false;
}

static void fireShot(Enemy &e)
{
    if (shot.on || gs != GS_PLAY) return;
    float ex = px(e.x) + 12, ey = px(e.y) + 10, tx = px(ax) + 12, ty = px(ay) + 10;
    float dx = tx - ex, dy = ty - ey;
    if (e.type == ET_SNOWMAN) {
        if (fabsf(dx) > 230 || ty > ey) return;
        float t = fabsf(dx) / 2.3f;
        if (t < 26) t = 26;
        if (t > 75) t = 75;
        float g = 0.11f;
        shot.img = IMG_SNOWBALL; shot.g = (int32_t)(g * 256);
        shot.vx = (int32_t)(dx / t * 256);
        shot.vy = (int32_t)((dy - 0.5f * g * t * t) / t * 256);
        shot.x = (int32_t)(ex - 12) << 8; shot.y = (int32_t)(ey - 16) << 8;
        sfx(SFX_THROW, VO_BAD);
    } else if (e.type == ET_CLOUD) {
        if (fabsf(dx) > 34 || ty < ey) return;
        shot.img = IMG_BOLT; shot.g = 0; shot.vx = 0; shot.vy = 3 * 256 + cfg().speed * 2;
        shot.x = e.x; shot.y = e.y + (8L << 8);
        sfx(SFX_ZAP, VO_BAD);
    } else {
        float d = sqrtf(dx * dx + dy * dy);
        if (d < 30 || d > 220) return;
        float v = 2.2f * cfg().speed / 100.0f;
        shot.img = IMG_ICE; shot.g = 0;
        shot.vx = (int32_t)(dx / d * v * 256); shot.vy = (int32_t)(dy / d * v * 256);
        shot.x = e.x; shot.y = e.y;
        sfx(SFX_THROW, VO_BAD);
    }
    shot.on = true;
}

static void convert(Enemy &e)
{
    e.state = ES_HAPPY; e.t = 0;
    e.img = happyImg(e.type);
    sfx(SFX_CONVERT, VO_JOY);
    addScore(e.type == ET_SNOWMAN ? 100 : e.type == ET_CLOUD ? 150 : 200);
    if (peace < cfg().target) { peace++; hudPeace(); }
}

static void hurt()
{
    if (invul || gs != GS_PLAY) return;
    if (lives) lives--;
    hudLives();
    invul = 130;
    shot.on = false;
    sfx(SFX_HURT, VO_BAD);
}

static void enemyStep(Enemy &e)
{
    int32_t sc = gs == GS_PLAY ? cfg().scroll : 0;   // the picture only scrolls in play
    switch (e.state) {
    case ES_OFF:
        if (gs == GS_PLAY && e.wait && --e.wait == 0) spawn(e);
        return;
    case ES_GRUMPY: {
        e.t++;
        if (e.t % 14 == 0) e.img = (e.img == baseImg(e.type)) ? (uint8_t)(baseImg(e.type) + 1) : baseImg(e.type);
        if (e.type == ET_SNOWMAN) {
            e.x += e.vx;
        } else if (e.type == ET_CLOUD) {
            e.x += e.vx;
            e.y = ((int32_t)e.baseY << 8) + (int32_t)(1536.0f * sinf(e.t * 0.05f));
        } else {
            int32_t tx = ax, ty = ay, acc = 6 * cfg().speed / 100;
            e.vx += tx > e.x ? acc : -acc;
            e.vy += ty > e.y ? acc : -acc;
            int32_t lim = 300 * cfg().speed / 100;
            if (e.vx > lim) e.vx = lim;
            if (e.vx < -lim) e.vx = -lim;
            if (e.vy > lim) e.vy = lim;
            if (e.vy < -lim) e.vy = -lim;
            e.x += e.vx - sc / 2;
            e.y += e.vy + (int32_t)(256.0f * sinf(e.t * 0.2f));
            e.flip = e.vx > 0;
            if (e.y < (14L << 8)) e.y = 14L << 8;
            if (e.y > (150L << 8)) e.y = 150L << 8;
        }
        if (e.shotT && --e.shotT == 0) { fireShot(e); e.shotT = shotDelay(e.type); }
        int x = px(e.x);
        if (x < -30 || x > 334) { e.state = ES_OFF; e.wait = (uint16_t)random(20, 70); }
        break;
    }
    case ES_HAPPY:
        e.t++;
        if (e.type == ET_SNOWMAN) e.x -= sc;
        else e.y -= 64;
        if (e.t > 34) {
            e.state = ES_HEART; e.t = 0; e.img = IMG_HEART1; e.flip = false;
            e.vx = -sc / 2; e.vy = -150;
            sfx(SFX_CHIME, VO_JOY);
        }
        break;
    case ES_HEART:
        e.t++;
        if (e.t % 8 == 0) e.img = e.img == IMG_HEART1 ? IMG_HEART2 : IMG_HEART1;
        e.x += e.vx + (int32_t)(160.0f * sinf(e.t * 0.12f));
        e.y += e.vy;
        if (e.t > 150 || px(e.y) < -22) { e.state = ES_OFF; e.wait = (uint16_t)random(30, 110); }
        break;
    }
}

// ==================================================================== play
static void angelReset()
{
    ax = 40L << 8; ay = 80L << 8; avx = avy = 0; aLeft = false; invul = 0; cool = 0;
}

static void angelStep()
{
    int32_t tvx = (int32_t)in.dx * 3 * 256 / 110, tvy = (int32_t)in.dy * 3 * 256 / 110;
    avx += (tvx - avx) / 4;
    avy += (tvy - avy) / 4;
    ax += avx; ay += avy;
    if (ax < 0) ax = 0;
    if (ax > (296L << 8)) ax = 296L << 8;
    if (ay < (10L << 8)) ay = 10L << 8;
    if (ay > (172L << 8)) ay = 172L << 8;
    if (in.dx < -20) aLeft = true;
    if (in.dx > 20) aLeft = false;
    if (invul) invul--;
    if (cool) cool--;
    if ((in.fire || (in.fireHeld && cool == 0)) && cool <= 4) {
        for (uint8_t i = 0; i < NARROW; i++)
            if (!ar[i].on) {
                ar[i].on = true; ar[i].left = aLeft;
                ar[i].x = ax + (aLeft ? -(10L << 8) : (10L << 8));
                ar[i].y = ay;
                ar[i].vx = aLeft ? -1700 : 1700;
                cool = 16;
                sfx(SFX_SHOOT, VO_ME);
                break;
            }
    }
}

static void arrowsStep()
{
    for (uint8_t i = 0; i < NARROW; i++) {
        Arrow &a = ar[i];
        if (!a.on) continue;
        a.x += a.vx;
        if (px(a.x) < -26 || px(a.x) > 326) { a.on = false; continue; }
        Box ab = boxOf(IMG_ARROW, a.left, px(a.x), px(a.y));
        for (uint8_t k = 0; k < NENEMY; k++) {
            Enemy &e = en[k];
            if (e.state != ES_GRUMPY) continue;
            if (overlap(ab, boxOf(e.img, e.flip, px(e.x), px(e.y), 1))) { convert(e); a.on = false; break; }
        }
    }
}

static void shotStep()
{
    if (!shot.on) return;
    shot.vy += shot.g;
    shot.x += shot.vx;
    shot.y += shot.vy;
    int x = px(shot.x), y = px(shot.y);
    if (x < -26 || x > 326 || y > 205 || y < -30) { shot.on = false; return; }
    if (overlap(boxOf(shot.img, false, x, y), boxOf(WING[1], aLeft, px(ax), px(ay), 4))) hurt();
}

static void collideAngel()
{
    Box me = boxOf(IMG_ANGEL_MID, aLeft, px(ax), px(ay), 4);
    for (uint8_t k = 0; k < NENEMY; k++) {
        Enemy &e = en[k];
        if (e.state == ES_GRUMPY && overlap(me, boxOf(e.img, e.flip, px(e.x), px(e.y), 3))) hurt();
        else if (e.state == ES_HEART && e.t > 10 && overlap(me, boxOf(e.img, false, px(e.x), px(e.y), 2))) {
            addScore(50);
            sfx(SFX_PICKUP, VO_JOY);
            e.state = ES_OFF; e.wait = (uint16_t)random(30, 90);
        }
    }
}

static void drawPlaySprites(bool showAngel)
{
    bool blink = invul && ((invul >> 2) & 1);
    setImg(S_ANGEL, WING[(frameNo / 5) & 3], aLeft);
    sprShow(S_ANGEL, px(ax), px(ay) + ((frameNo / 10) & 1), showAngel && !blink);
    for (uint8_t i = 0; i < NARROW; i++) {
        if (ar[i].on) setImg(S_ARROW0 + i, IMG_ARROW, ar[i].left);
        sprShow(S_ARROW0 + i, px(ar[i].x), px(ar[i].y), ar[i].on);
    }
    for (uint8_t k = 0; k < NENEMY; k++) {
        Enemy &e = en[k];
        bool on = e.state != ES_OFF;
        if (on) setImg(S_ENEMY0 + k, e.img, e.flip);
        if (e.state == ES_HEART && e.t > 120 && (e.t & 4)) on = false;   // blinks before it goes
        sprShow(S_ENEMY0 + k, px(e.x), px(e.y), on);
    }
    if (shot.on) setImg(S_SHOT, shot.img, shot.vx < 0);
    sprShow(S_SHOT, px(shot.x), px(shot.y), shot.on);
    sprFlush();
}

// colour cycling: tree lights (level 1), aurora shimmer (level 2)
static void paletteCycle()
{
    if (level == 0) {
        if (frameNo % 24 == 0) vicChip.setPalette(0, 10, (frameNo / 24) & 1 ? 0xFFD040 : 0xE02838);
    } else if (frameNo % 3 == 0) {
        float s = 0.5f + 0.5f * sinf(frameNo * 0.045f);
        uint8_t g = (uint8_t)(150 + 70 * s), r = (uint8_t)(20 + 40 * s);
        vicChip.setPalette(0, 3, ((uint32_t)r << 16) | ((uint32_t)g << 8) | 0x90);
        vicChip.setPalette(0, 4, ((uint32_t)(120 + 60 * s) << 16) | 0xFF00 | 0xD0);
    }
}

// ==================================================================== screens
static void showPadState()
{
    const char *s = !padOk ? "NO BLUEPAD32 FIRMWARE   " : pad.connected() ? "GAMEPAD CONNECTED       " : "GAMEPAD: X+HOME TO PAIR ";
    vicChip.printAt(15, 24, s, BOX | (pad.connected() ? C_GREEN : C_GREY));
}

// Gamepad watch, every frame. Outside play a new search starts every 10 s while no pad is connected
// (the library's search ends after its window). A pad that connects or drops during a level pauses the game.
static void padService()
{
    static bool wasConn = false;
    static uint32_t lastTry = 0;
    if (!padOk) return;
    bool conn = pad.connected();
    if (gs != GS_PLAY && !conn && pad.status() == zmt6::IDLE && millis() - lastTry >= 10000) {
        lastTry = millis();
        pad.search(10000);
    }
    if (conn != wasConn) {
        wasConn = conn;
        if (gs == GS_PLAY) {                      // also when already paused: the message follows the pad
            paused = true;
            vicChip.fillRect(14, 12, 12, 1, ' ', BOX); textCentre(12, "* PAUSED *", BOX | C_GOLD);
            vicChip.fillRect(10, 13, 20, 1, ' ', BOX);
            textCentre(13, conn ? "GAMEPAD READY - Y" : "GAMEPAD LOST", BOX | (conn ? C_GREEN : C_GREY));
        }
        if (gs != GS_PLAY) showPadState();
    }
}

static uint8_t tHeartX[6];
static int16_t tHeartY[6];

static void enterTitle()
{
    gs = GS_TITLE; stateT = 0; paused = false;
    allSpritesOff();
    sfxStop();
    vicChip.clear(C_WHITE, 0);
    protRows = (1UL << 21) | (1UL << 22) | (1UL << 23) | (1UL << 24);
    snowInit();
    loadScreen(BG_TITLE, BG_TITLE_CLUT);
    vicChip.fillRect(0, 23, 40, 2, ' ', BOX | C_WHITE);
    vicChip.printAt(1, 23, "STICK FLY  B ARROW  Y PAUSE", BOX | C_GREY);
    char b[24];
    snprintf(b, sizeof b, "HI %06lu", (unsigned long)hiScore);
    vicChip.printAt(30, 23, b, BOX | C_GOLD);
    vicChip.printAt(1, 24, "MKR 1010+XO4", BOX | C_ICE);
    showPadState();
    for (uint8_t i = 0; i < 6; i++) { tHeartX[i] = (uint8_t)random(90, 140); tHeartY[i] = (int16_t)(130 + i * 34); }
    musicOn(true);
}

static void titleFrame()
{
    stateT++;
    // "PRESS B TO START" blinks
    if (stateT % 30 == 0) {
        if ((stateT / 30) & 1) textRowClear(21);
        else textCentre(21, " PRESS B TO START ", BOX | C_GOLD);
    }
    if (stateT % 60 == 0) showPadState();
    // hearts rise from the angel's bow
    for (uint8_t i = 0; i < 6; i++) {
        tHeartY[i] -= 1;
        if (tHeartY[i] < -22) { tHeartY[i] = (int16_t)random(120, 140); tHeartX[i] = (uint8_t)random(90, 130); }
        int x = tHeartX[i] + (int)(10.0f * sinf((stateT + i * 40) * 0.05f)) + (130 - tHeartY[i]) / 2;
        setImg(1 + i, (i & 1) ? IMG_HEART1 : IMG_HEART2, false);   // fixed images: no sprite reloads
        sprShow(1 + i, x, tHeartY[i], tHeartY[i] < 128 && tHeartY[i] > 24);
    }
    sprFlush();
    snowStep();
    if (stateT % 20 == 0) vicChip.setPalette(0, 12, (stateT / 20) & 1 ? 0xFFD040 : 0xD8203A);   // tree lights
}

static void enterLevel()
{
    gs = GS_INTRO; stateT = 0; paused = false;
    allSpritesOff();
    sfxStop();
    vicChip.clear(C_WHITE, 0);
    protRows = 1 | (1UL << 24);                   // row 24: gamepad state during the intro
    snowInit();
    peace = 0;
    loadScreen(cfg().bm, cfg().pal);
    hudDraw();
    bannerShow(cfg().banner, 60);
    vicChip.fillRect(4, 13, 32, 1, ' ', BOX | C_WHITE);
    textCentre(13, cfg().name, BOX | C_GOLD);
    vicChip.fillRect(2, 15, 36, 1, ' ', BOX | C_WHITE);
    textCentre(15, "SHOOT LOVE ARROWS AT THE GRUMPS", BOX | C_WHITE);
    vicChip.fillRect(4, 16, 32, 1, ' ', BOX | C_WHITE);
    textCentre(16, "AND CATCH THE HEARTS!", BOX | C_PINK);
    showPadState();
    angelReset();
    enemiesReset();
    sfx(SFX_START, VO_JOY);
}

static void introFrame()
{
    stateT++;
    in.fire = in.fireHeld = false;                // no arrows during the intro
    angelStep();
    drawPlaySprites(true);
    snowStep();
    paletteCycle();
    for (uint8_t i = 0; i < NARROW; i++) ar[i].on = false;
    if (stateT > 170 || (stateT > 40 && in.start)) {
        bannerHide();
        for (uint8_t r = 13; r <= 16; r++) textRowClear(r);
        textRowClear(24); protRows = 1;
        gs = GS_PLAY; stateT = 0;
    }
}

static void enterClear()
{
    gs = GS_CLEAR; stateT = 0;
    shot.on = false;
    for (uint8_t k = 0; k < NENEMY; k++)
        if (en[k].state == ES_GRUMPY) { en[k].state = ES_HAPPY; en[k].t = 0; en[k].img = happyImg(en[k].type); }
        else if (en[k].state == ES_OFF) en[k].wait = 0;
    sfxStop();
    sfx(SFX_LEVEL_CLEAR, VO_ME);
    addScore((uint16_t)lives * 500);
    bannerShow(BN_PEACE, 60);
    vicChip.fillRect(6, 13, 28, 1, ' ', BOX | C_WHITE);
    char b[32];
    snprintf(b, sizeof b, "LOVE BONUS %u", (unsigned)lives * 500);
    textCentre(13, b, BOX | C_GOLD);
}

static void enterWin()
{
    gs = GS_WIN; stateT = 0;
    bannerHide();
    for (uint8_t r = 13; r <= 16; r++) textRowClear(r);
    sfxStop();
    sfx(SFX_WIN, VO_ME);
    if (score > hiScore) hiScore = score;
    overlayShow(EM_JOY_L2, 9);                    // high-res angel above the banner
    bannerShow(BN_MERRY, 66);
    vicChip.fillRect(3, 13, 34, 4, ' ', BOX | C_WHITE);
    textCentre(13, "THE WORLD IS FULL OF LOVE", BOX | C_PINK);
    char b[32];
    snprintf(b, sizeof b, "SCORE %06lu", (unsigned long)score);
    textCentre(15, b, BOX | C_GOLD);
    protRows |= 1UL << 24;
    showPadState();
}

static void enterOver()
{
    gs = GS_OVER; stateT = 0;
    sfxStop();
    sfx(SFX_GAME_OVER, VO_ME);
    if (score > hiScore) hiScore = score;
    for (uint8_t d = 1; d <= 12; d++) { frameWait(); palLevel(0, curPal, 16, d); }
    overlayShow(level ? EM_SAD_L2 : EM_SAD_L1, 9);   // high-res sad angel above the banner
    bannerShow(BN_GAMEOVER, 66);
    vicChip.fillRect(8, 13, 24, 1, ' ', BOX | C_WHITE);
    char b[32];
    snprintf(b, sizeof b, "SCORE %06lu", (unsigned long)score);
    textCentre(13, b, BOX | C_GOLD);
    protRows |= 1UL << 24;
    showPadState();
}

static void playFrame()
{
    if (in.pause) {
        paused = !paused;
        if (paused) { vicChip.fillRect(14, 12, 12, 1, ' ', BOX); textCentre(12, "* PAUSED *", BOX | C_GOLD); }
        else { textRowClear(12); textRowClear(13); }
    }
    if (paused) return;
    stateT++;
    sx = (sx + cfg().scroll) % (320UL << 8);
    vicChip.setOffset((uint16_t)(sx >> 8), 0);
    angelStep();
    arrowsStep();
    for (uint8_t k = 0; k < NENEMY; k++) enemyStep(en[k]);
    shotStep();
    collideAngel();
    drawPlaySprites(true);
    snowStep();
    paletteCycle();
    if (lives == 0) { enterOver(); return; }
    if (peace >= cfg().target) enterClear();
}

static void clearFrame()
{
    stateT++;
    in.fire = in.fireHeld = false;
    angelStep();
    for (uint8_t i = 0; i < NARROW; i++) ar[i].on = false;
    for (uint8_t k = 0; k < NENEMY; k++) enemyStep(en[k]);
    collideAngel();                               // the hearts can still be caught
    drawPlaySprites(true);
    snowStep();
    paletteCycle();
    if (stateT == 280) {
        if (level + 1 < 2) { level++; enterLevel(); }
        else enterWin();
    }
}

static void endFrame()                            // game over / win: wait, then a key back to the title
{
    stateT++;
    if (gs == GS_WIN) {
        for (uint8_t k = 0; k < NENEMY; k++) {    // hearts keep rising
            Enemy &e = en[k];
            if (e.state == ES_OFF) { e.state = ES_HEART; e.t = 0; e.img = IMG_HEART1; e.x = (int32_t)random(20, 280) << 8; e.y = 200L << 8; e.vx = 0; e.vy = -200; }
            enemyStep(e);
            if (e.t > 100) e.state = ES_OFF;
        }
        drawPlaySprites(true);
        paletteCycle();
    } else {
        allSpritesOff();
    }
    snowStep();
    if (stateT == 150) {
        vicChip.fillRect(10, 18, 20, 1, ' ', BOX);
        textCentre(18, "PRESS B", BOX | C_WHITE);
    }
    if (stateT > 150 && in.start) {
        bannerHide();
        fadeOut(curPal);
        enterTitle();
    }
}

// ==================================================================== setup / loop
static void vicInit()
{
    static const uint8_t z[19] = { 0 };
    vicChip.writeMem(REGS + 0x00, z, 0x13);       // every writable VIC register gets the game's value
    vicChip.writeMem(REGS + 0x15, z, 0x09);
    vicChip.writeMem(REGS + 0x20, z, 0x10);
    vicChip.writeMem(REGS + 0x31, z, 0x0A);
    vicChip.resetSprites();
    vicChip.setMode(XO4Vic::BITMAP);
    vicChip.writeReg(R_CR3, 0x00);
    palLevel(0, BG_TITLE_CLUT, 0);
    vicChip.loadPalette(1, CLUT1_RGB);
    vicChip.loadPalette(2, CLUT2_RGB);
    vicChip.loadPalette(3, CLUT3_RGB);
    vicChip.writeReg(R_CLUTSEL, (uint8_t)((1 << L_TEXT) | (1 << L_BORDER)));   // picture CLUT0, text / border CLUT1
    vicChip.writeReg(R_SPRCLUTA, clutA);
    vicChip.writeReg(R_SPRCLUTB, clutB);
    for (uint8_t i = 0; i < 8; i++) { curImg[i] = 0xFF; curClut[i] = 1; }
    vicChip.setSpriteRelative(0x00);
    vicChip.setSpriteExpand(0, 0);
    vicChip.setBorder(C_INK);
    vicChip.setBackground(0);
    vicChip.loadFont(AA_FONT);
    vicChip.clear(C_WHITE, 0);
    vicChip.writeReg(R_CR3, CR3_OVERLAY | CR3_CELLBG | CR3_TEXTFIX);
    vicChip.fillMem(BITMAP, 0x00, 32000);
}

void setup()
{
    Serial.begin(115200);
    uint32_t t0 = millis();
    while (!Serial && millis() - t0 < 2500) {}
    Serial.println(F("\nAngel Arrows - a Christmas game for the MKR WiFi 1010 + XO4 Companion V2C"));
    randomSeed(micros() ^ ((uint32_t)analogRead(A1) << 12));
    while (!vicChip.begin()) { Serial.println(F("VIC not found (ID XO4C), retry in 1 s")); delay(1000); }
    Serial.print(F("XO4 design 0x")); Serial.println(vicChip.version(), HEX);
    vicInit();
    soundBegin();
    pad.setLog(&Serial);
    padOk = pad.begin(true);
    if (!padOk) Serial.println(F("no Bluepad32 firmware on the NINA module: serial keys only"));
    Serial.println(F("keys: w a s d / [ ] fly, space arrow, p pause, Enter start"));
    enterTitle();
}

void loop()
{
    readInput();
    padService();
    frameWait();
    frameNo++;
    switch (gs) {
    case GS_TITLE:
        titleFrame();
        if (in.start && stateT > 20) {
            musicOn(false);
            fadeOut(curPal);
            score = 0; lives = 3; level = 0;
            enterLevel();
        }
        break;
    case GS_INTRO: introFrame(); break;
    case GS_PLAY:  playFrame(); break;
    case GS_CLEAR: clearFrame(); break;
    default:       endFrame(); break;
    }
}
