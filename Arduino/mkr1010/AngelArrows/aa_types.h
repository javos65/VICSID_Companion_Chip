/*********************************************
 * 2026 - by Jay Fox
 * Created with Claude MCP for Lattice XO4 and Arduino MKR
 * resources : https://github.com/javos65/XO4_Companion_Archive
 ********************************************/

// aa_types.h - Angel Arrows types (in a header, so the Arduino prototypes see them)
#pragma once
#include <stdint.h>

struct Box { int16_t x0, y0, x1, y1; };

struct Flake { uint8_t x, y, per, t, ch, col; };

struct Input { int16_t dx, dy; bool fire, fireHeld, start, pause; };

enum GState : uint8_t { GS_TITLE, GS_INTRO, GS_PLAY, GS_CLEAR, GS_OVER, GS_WIN };
enum EType : uint8_t { ET_SNOWMAN, ET_CLOUD, ET_IMP };
enum EState : uint8_t { ES_OFF, ES_GRUMPY, ES_HAPPY, ES_HEART };

struct LevelCfg {
    const uint8_t *bm; const uint32_t *pal; uint16_t scroll; uint8_t target; uint8_t types[4];
    uint8_t speed; int16_t groundY; const char *name; uint8_t banner;
};

struct Arrow { bool on, left; int32_t x, y, vx; };

struct Enemy {
    uint8_t type, state, img; bool flip;
    int32_t x, y, vx, vy; int16_t baseY;
    uint16_t t, wait, shotT;
};

struct Shot { bool on; uint8_t img; int32_t x, y, vx, vy, g; };
