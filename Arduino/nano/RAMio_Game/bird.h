/*********************************************
 * 2026 - by Jay Fox
 * Created with Claude MCP for Lattice XO4 and Arduino MKR
 * resources : https://github.com/javos65/XO4_Companion_Archive
 ********************************************/

/* bird.h - data of one Flyer in RAMio_Game (the table birds[] is in the sketch). In a header
 * because the Arduino builder puts its function prototypes before the first function of the
 * sketch, where a type declared in the sketch is not known yet. */
#ifndef BIRD_H_
#define BIRD_H_
#include <stdint.h>

enum BirdState : uint8_t { B_WAIT, B_FLY, B_FEATHERS };

struct Bird {
    uint8_t   slot;                               // sprite slot from the pool, NO_SLOT while it waits
    uint8_t   waitKind;                           // entry of waitTab
    int       vx;                                 // 1/16 pixel per frame to the left
    uint16_t  points;
    int16_t   bonus;                              // % health when caught
    const uint8_t (*pics)[252];                   // pose 1, pose 2, feathers
    BirdState state;
    uint16_t  wait;
    int32_t   x16;                                // X in 1/16 pixel
    int       top, y;                             // picture line of the sprite top; shown Y
    uint16_t  t;                                  // frames since it appeared
    int16_t   featherY16;
    int8_t    shown;                              // picture in the slot (-1: none)
    uint8_t   minLevel;                           // comes from this sub-level on (0 = L 1-a)
};

#endif
