/*********************************************
 * 2026 - by Jay Fox
 * Created with Claude MCP for Lattice XO4 and Arduino MKR
 * resources : https://github.com/javos65/XO4_Companion_Archive
 ********************************************/

/* actors.h - Nano RAMio_Game (user 2026-12-23): the characters that take a sprite from the shared
 * pool. Only RAMio has a fixed sprite (slot 0); slots 1-7 are a pool: a character takes a free slot
 * when it comes (and sets the slot's CLUT and picture then), and gives it back when it is gone.
 * In a header because the Arduino builder puts its function prototypes before the first function
 * of the sketch, where a type declared in the sketch is not known yet (as bird.h). */
#ifndef ACTORS_H_
#define ACTORS_H_
#include <stdint.h>

const uint8_t NO_SLOT = 0xFF;                     // no sprite taken

enum MissileState : uint8_t { E_WAIT, E_WALK, E_CHANGE, E_BULLET, E_GONE, E_BOOM, E_FLAT, E_CRAWLER };
enum CrawlerState : uint8_t { G_WALK, G_STOP, G_CROUCH, G_AIR, G_FLAT };
enum PlantState : uint8_t { P_WAIT, P_EAT, P_TRASHED };

// a Missile or a Crawler (chosen at random each time one comes)
struct Enemy {
    uint8_t     slot;                             // sprite slot, NO_SLOT while it waits
    uint8_t     minLevel;                         // comes from this sub-level on (0 = L 1-a)
    MissileState   state;
    uint16_t    wait;
    int8_t      dir;                              // turtle walking: -1 to the left, +1 to the right
    int32_t     x16;
    int         changeX;                          // X where it turns into a bullet
    uint16_t    t;
    int8_t      shown;                            // picture in its slot (-1: none)
    uint8_t     hop;                              // this bullet's hop height (pixels)
    int16_t     h16;                              // height above the ground (1/16 px)
    bool        def;                              // defense: spiky shell
    uint16_t    defT;                             // frames left: until the defense, or of the defense
    bool        boomOnMan;                        // the explosion follows RAMio
    bool        boomOnGround;                     // the explosion stays on the ground, moves with it
    uint8_t     turnGuard;                        // frames without a new turn / bounce at the other enemy
    CrawlerState g;
    int8_t      gDir;                             // crawling: -1 to the left, +1 to the right
    uint16_t    gLeft;                            // frames left in this walk / stop
    int         gY16, gVy, gVx;                   // feet above the ground (1/16 line), speeds
    bool        gForward;                         // the coming jump goes forward
    uint8_t     gBounce;                          // after a bounce with RAMio: no new one for a moment
};

struct Plant {
    uint8_t     slot;                             // sprite slot, NO_SLOT while it waits
    uint8_t     minLevel;                         // comes from this sub-level on
    PlantState  state;
    uint16_t    wait;
    int         base;                             // lines above the ground: 0, or on top of a block column
    int32_t     x16;
    uint16_t    t;
    int8_t      shown;                            // picture in its slot (-1: none)
    uint16_t    lungeWait;
    uint8_t     warn;                             // frames left of the bite picture (0: none)
    int8_t      lungeDir;
};

#endif
