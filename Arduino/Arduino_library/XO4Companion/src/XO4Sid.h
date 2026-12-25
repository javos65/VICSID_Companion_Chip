/*********************************************
 * 2026 - by Jay Fox
 * Created with Claude MCP for Lattice XO4 and Arduino MKR
 * resources : https://github.com/javos65/XO4_Companion_Archive
 ********************************************/

// XO4Sid.h - XO4Companion library: Arduino driver for the SID 6581 sound block in the MachXO4
// Companion chip (SID from design 0x29, SIDLoops from 0x2B, Haas effect from V2C 0x2C). Works on any
// Arduino with a hardware SPI port. Sound only: the one VIC register it writes is $D03B AUDCTL
// (HDMI audio Haas effect), nothing else of the VIC or its memories.
//
// Wiring: the board's default SPI (SCK, COPI, CIPO) and the same chip select as XO4Vic (default
// D4 -> J23-13). 3.3 V logic only. Audio: XO4 PMOD_4 (ball E16, PMOD top row "PIN 3") to a speaker amp.
//
// SPI mode 0, MSB first (default clock: XO4_SPI_HZ below). The SID is SPI target 1:
//   0x12 WR8   A8, D0, D1 ...         SID register A8, auto increment
//   0x13 RD8   A8, dummy, D0 ...
//   0x1A WR16  AH, AL, D0, D1 ...     bus address AH:AL, auto increment (loop RAM)
//   0x1B RD16  AH, AL, dummy, D0 ...
// The design version is read once through target 0 (0x03 RD8 of system register 0x84, read only).
// Registers as on the 6581; only address bits [4:0] are decoded.
//
// SIDLoops (design 0x2B and later, sidplayer IP between mkr_spi and the SID):
//   $D020 STATUS (R playing / W 1 = stop), $D021 END (W 1 = clear), $D022 IEN, $D023 CTRL,
//   $D024/25 TICK (us), $D026 player version, $D028+slot START ([3:0] entry, [5:4] voice).
//   Loop RAM $0000-$0FFF, empty after configuration: load a set with loadLoops().
//
// Haas effect on the HDMI audio (design 0x2C and later, VIC register $D03B AUDCTL over target 0,
// 0x02 WR8): one ear gets the sound a little later, which spreads the mono SID sound in space.
//   bit 7 on, bit 6 delayed ear (0 = right, 1 = left), bits 5:0 delay in steps of 8 samples
//   (1/6 ms, 0 to 63 = 0 to 10.5 ms). Reset 0x00 = off. The PWM (PMOD) output is not affected.
//   AUDCTL is write-only (reads 0xFF): the driver keeps a copy of the last value it wrote. After a
//   board reset the chip is off again, so call haas...() again (sketches set everything themselves).
#pragma once
#include <Arduino.h>
#include <SPI.h>

// Default SPI clock (any constructor can pass its own): 12 MHz on SAMD boards (MKR family),
// 8 MHz on all other cores (the fastest rate of the nRF52840; safe on every SPI port).
// A sketch can set its own default with #define XO4_SPI_HZ before the #include.
#ifndef XO4_SPI_HZ
#if defined(ARDUINO_ARCH_SAMD)
#define XO4_SPI_HZ 12000000UL
#else
#define XO4_SPI_HZ 8000000UL
#endif
#endif

namespace sid {
// Driver version = the XO4 design version it is made for ("V2C" = 0x2C). Compare with version().
const uint8_t DRIVER_VERSION = 0x2C;
const uint8_t OP_WR8 = 0x12, OP_RD8 = 0x13, OP_WR16 = 0x1A, OP_RD16 = 0x1B;
// sidplayer registers (A8 of WR8/RD8)
const uint8_t P_STATUS = 0x20, P_END = 0x21, P_IEN = 0x22, P_CTRL = 0x23,
              P_TICK = 0x24, P_VERSION = 0x26, P_START = 0x28, NSLOTS = 8;
const uint8_t CTRL_ON = 0x01, CTRL_LOCK = 0x02, CTRL_NOGLOBALS = 0x04;
const uint16_t LOOP_RAM = 4096;
// Haas effect: VIC register $D03B over target 0
const uint8_t OP_VIC_WR8 = 0x02, R_AUDCTL = 0x3B, HAAS_ON = 0x80, HAAS_LEFT = 0x40, HAAS_MAX = 63,
              HAAS_DEFAULT = 6;          // 6 steps = 1.0 ms, right ear delayed
const uint8_t HAAS_VERSION = 0x2C;      // first design version with $D03B
// voice n (0..2) registers: base 7 * n + offset
const uint8_t V_FREQLO = 0, V_FREQHI = 1, V_PWLO = 2, V_PWHI = 3, V_CTRL = 4, V_AD = 5, V_SR = 6;
const uint8_t R_FCLO = 0x15, R_FCHI = 0x16, R_RESFILT = 0x17, R_MODEVOL = 0x18,
              R_POTX = 0x19, R_POTY = 0x1A, R_OSC3 = 0x1B, R_ENV3 = 0x1C, NREGS = 0x19;
// CONTROL bits
const uint8_t GATE = 0x01, SYNC = 0x02, RING = 0x04, TEST = 0x08,
              TRIANGLE = 0x10, SAWTOOTH = 0x20, PULSE = 0x40, NOISE = 0x80;
// MODE/VOL bits ([3:0] = volume)
const uint8_t LP = 0x10, BP = 0x20, HP = 0x40, OFF3 = 0x80;
// FREQ register value for a frequency in Hz (PAL SID clock 985248 Hz)
inline uint16_t freq(float hz) { float f = hz * 16777216.0f / 985248.0f + 0.5f; return f > 65535.0f ? 65535 : (uint16_t)f; }
}

class XO4Sid {
public:
    XO4Sid(uint8_t csPin = 4, uint32_t spiHz = XO4_SPI_HZ);

    void     begin();                                       // SPI + chip select
    uint8_t  version();                                     // design version (0x29 or later has the SID)
    void     write(uint8_t reg, uint8_t v);                 // SID register $00-$18
    uint8_t  read(uint8_t reg);                             // $1B OSC3, $1C ENV3 (others read $FF)
    void     writeRegs(uint8_t reg, const uint8_t *buf, size_t n);   // burst, auto increment
    void     reset();                                       // all registers 0: silence
    void     voice(uint8_t v, uint16_t freq, uint16_t pw, uint8_t ad, uint8_t sr);  // v = 0..2, no CONTROL write
    void     control(uint8_t v, uint8_t ctrl) { write(7 * v + sid::V_CTRL, ctrl); }
    void     volume(uint8_t mode_vol)           { write(sid::R_MODEVOL, mode_vol); }
    void     cutoff(uint16_t fc)                { uint8_t b[2] = { (uint8_t)(fc & 7), (uint8_t)(fc >> 3) }; writeRegs(sid::R_FCLO, b, 2); }

    // SIDLoops (sidplayer, design 0x2B and later)
    bool     loadLoops(const uint8_t *img, size_t n);       // stop all slots, write the set at $0000, verify
    void     playLoop(uint8_t slot, uint8_t entry, uint8_t voice = 0);  // voice 0 = as stored, 1-3 = force
    void     stopLoop(uint8_t mask = 0xFF)      { write(sid::P_STATUS, mask); }
    uint8_t  loopsPlaying()                     { return read(sid::P_STATUS); }
    uint8_t  loopsEnded()                       { return read(sid::P_END); }
    void     clearEnded(uint8_t mask = 0xFF)    { write(sid::P_END, mask); }
    void     playerCtrl(uint8_t ctrl)           { write(sid::P_CTRL, ctrl); }   // CTRL_ON | CTRL_LOCK ...
    void     lockVoices(bool on)                { playerCtrl(sid::CTRL_ON | (on ? sid::CTRL_LOCK : 0)); }
    void     setTick(uint16_t us)               { uint8_t b[2] = { (uint8_t)us, (uint8_t)(us >> 8) }; writeRegs(sid::P_TICK, b, 2); }
    uint8_t  playerVersion()                    { return read(sid::P_VERSION); }  // 0x10
    void     writeMem(uint16_t addr, const uint8_t *buf, size_t n);  // 0x1A burst
    void     readMem(uint16_t addr, uint8_t *buf, size_t n);         // 0x1B burst

    // Haas effect on the HDMI audio (design 0x2C and later); each call writes $D03B at once
    bool     hasHaas()                          { return version() >= sid::HAAS_VERSION; }
    void     haas(bool on, uint8_t steps, bool leftDelayed);  // all three at once
    void     haasOn(bool on)                    { haas(on, _hSteps, _hLeft); }
    void     haasDelay(uint8_t steps)           { haas(_hOn, steps, _hLeft); }   // 0..63, 1/6 ms each
    void     haasDelayMs(float ms)              { haasDelay(ms <= 0.0f ? 0 : ms >= 10.5f ? sid::HAAS_MAX : (uint8_t)(ms * 6.0f + 0.5f)); }
    void     haasEar(bool leftDelayed)          { haas(_hOn, _hSteps, leftDelayed); }
    bool     haasIsOn() const                   { return _hOn; }
    uint8_t  haasSteps() const                  { return _hSteps; }
    bool     haasLeft() const                   { return _hLeft; }
    uint8_t  haasReg() const                    { return (_hOn ? sid::HAAS_ON : 0) | (_hLeft ? sid::HAAS_LEFT : 0) | _hSteps; }

private:
    void     begin_(uint8_t op);
    void     end_();
    uint8_t  _cs;
    bool     _hOn = false, _hLeft = false;
    uint8_t  _hSteps = sid::HAAS_DEFAULT;
    SPISettings _set;
};
